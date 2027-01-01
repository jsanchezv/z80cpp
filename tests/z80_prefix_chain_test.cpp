// Pruebas de prefijos DD/FD encadenados del Z80
// Verifica que el núcleo detecta y maneja secuencias de prefijos DD/FD
// encadenados ejecutadas desde un programa binario. Comportamiento esperado
// (igual que en hardware real):
//   * El último prefijo DD/FD de una cadena selecciona el registro índice
//     (IX/IY) usado por la instrucción que sigue a la cadena.
//   * Cada byte de prefijo adicional de una cadena se obtiene como un ciclo
//     M1 aparte: +4 estados T y un incremento del registro R por byte de prefijo.

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include "z80_test_support.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using z80_test_support::expectEqual;
using z80_test_support::TestResults;

// Interfaz de bus con los pesos de estados T estándar usados por el resto de
// las pruebas: fetchOpcode=4, peek8/poke8=3, peek16/poke16=6, in/out=4, más
// los ciclos extra variables reportados mediante
// addressOnBus/interruptHandlingTime.
class PrefixChainSim : public Z80BusInterface<PrefixChainSim> {
  public:
    Z80<PrefixChainSim> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint64_t tstates{0};

    PrefixChainSim() : cpu(*this) {
    }

    uint8_t fetchOpcodeImpl(uint16_t address) {
        tstates += 4;
        return ram[address];
    }

    uint8_t peek8Impl(uint16_t address) {
        tstates += 3;
        return ram[address];
    }

    void poke8Impl(uint16_t address, uint8_t value) {
        tstates += 3;
        ram[address] = value;
    }

    uint16_t peek16Impl(uint16_t address) {
        tstates += 6;
        return ram[address] | (ram[(address + 1) & 0xFFFF] << 8);
    }

    void poke16Impl(uint16_t address, RegisterPair word) {
        tstates += 6;
        ram[address] = word.byte8.lo;
        ram[(address + 1) & 0xFFFF] = word.byte8.hi;
    }

    uint8_t inPortImpl(uint16_t port) {
        tstates += 4;
        return 0xFF;
    }

    void outPortImpl(uint16_t port, uint8_t value) {
        tstates += 4;
    }

    void addressOnBusImpl(uint16_t address, int32_t wstates) {
        tstates += wstates;
    }

    void interruptHandlingTimeImpl(int32_t wstates) {
        tstates += wstates;
    }

    static bool isActiveINTImpl() {
        return false;
    }

#ifdef WITH_BREAKPOINT_SUPPORT
    uint8_t breakpointImpl(uint16_t /*address*/, uint8_t opcode) {
        return opcode;
    }
#endif
};

// Carga 'code' en la dirección 0, reinicia la CPU y ejecuta hasta que el
// programa llega a HALT. Devuelve los estados T consumidos por toda la ejecución.
uint64_t runUntilHalt(PrefixChainSim& sim, const std::vector<uint8_t>& code) {
    sim.ram.fill(0);
    std::copy(code.begin(), code.end(), sim.ram.begin());
    sim.cpu.reset();
    sim.tstates = 0;

    uint64_t guard = 0;
    while (!sim.cpu.isHalted()) {
        sim.cpu.execute();
        if (++guard > 10000) {
            throw std::runtime_error("program did not halt (prefix chain mishandled?)");
        }
    }
    return sim.tstates;
}

// LD IX/IY,nn detrás de una cadena de prefijos. Cada byte de prefijo adicional
// suma 4 estados T sobre los 14 documentados de LD IX,nn / LD IY,nn, y el
// último prefijo de la cadena decide el registro de destino.
void testRegisterSelection(TestResults& results) {
    struct RegisterSelectionCase {
        const char* name;
        std::vector<uint8_t> code;
        uint16_t ix;
        uint16_t iy;
        uint64_t tstates;
    };

    const std::vector<RegisterSelectionCase> tests{
        {"single DD prefix (baseline)", {0xDD, 0x21, 0x34, 0x12, 0x76}, 0x1234, 0xFFFF, 18},
        {"single FD prefix (baseline)", {0xFD, 0x21, 0x34, 0x12, 0x76}, 0xFFFF, 0x1234, 18},
        {"chained DD DD", {0xDD, 0xDD, 0x21, 0x34, 0x12, 0x76}, 0x1234, 0xFFFF, 22},
        {"chained FD FD", {0xFD, 0xFD, 0x21, 0x34, 0x12, 0x76}, 0xFFFF, 0x1234, 22},
        {"chained DD FD (last prefix wins -> IY)", {0xDD, 0xFD, 0x21, 0x34, 0x12, 0x76}, 0xFFFF, 0x1234, 22},
        {"chained FD DD (last prefix wins -> IX)", {0xFD, 0xDD, 0x21, 0x34, 0x12, 0x76}, 0x1234, 0xFFFF, 22},
        {
            "triple chain DD FD DD (last prefix wins -> IX)",
            {0xDD, 0xFD, 0xDD, 0x21, 0x34, 0x12, 0x76},
            0x1234,
            0xFFFF,
            26,
        },
    };

    for (const auto& test : tests) {
        std::cout << "Testing: " << test.name << std::endl;
        PrefixChainSim sim;
        uint64_t tstates = runUntilHalt(sim, test.code);

        expectEqual(results, sim.cpu.getRegIX(), test.ix, "IX");
        expectEqual(results, sim.cpu.getRegIY(), test.iy, "IY");
        expectEqual(results, tstates, test.tstates, "T-states");

        // El registro índice no seleccionado y HL deben conservar su valor de encendido
        expectEqual(results, sim.cpu.getRegH(), 0xFF, "H (untouched)");
        expectEqual(results, sim.cpu.getRegL(), 0xFF, "L (untouched)");
        std::cout << std::endl;
    }
}

// Cada byte de prefijo encadenado debe obtenerse como su propio ciclo M1: el
// registro R se incrementa una vez por prefijo (comportamiento real del Z80).
void testRefreshCounter(TestResults& results) {
    std::cout << "Testing: R register increments per chained prefix (DD DD 21 34 12)" << std::endl;
    PrefixChainSim sim;
    // DD DD 21 34 12 76 -> 4 obtenciones M1: DD, DD, 21, HALT
    uint64_t tstates = runUntilHalt(sim, {0xDD, 0xDD, 0x21, 0x34, 0x12, 0x76});
    (void)tstates;
    expectEqual(results, sim.cpu.getRegR(), 4, "R");
    std::cout << std::endl;
}

// Un prefijo encadenado también debe funcionar para accesos de memoria indexados:
//   DD 21 00 40      LD IX,4000h          (14)
//   DD DD 36 05 78   LD (IX+05h),78h      (19 + 4 = 23)
//   DD DD 56 05      LD D,(IX+05h)        (19 + 4 = 23)
//   76               HALT                 (4)
void testChainedPrefixMemoryAccess(TestResults& results) {
    std::cout << "Testing: chained prefix with indexed memory write/read" << std::endl;
    PrefixChainSim sim;
    uint64_t tstates = runUntilHalt(sim, {
                                             0xDD,
                                             0x21,
                                             0x00,
                                             0x40, // LD IX,4000h
                                             0xDD,
                                             0xDD,
                                             0x36,
                                             0x05,
                                             0x78, // DD DD: LD (IX+05h),78h
                                             0xDD,
                                             0xDD,
                                             0x56,
                                             0x05, // DD DD: LD D,(IX+05h)
                                             0x76,
                                         }); // Detiene la CPU.

    expectEqual(results, sim.cpu.getRegIX(), 0x4000, "IX");
    expectEqual(results, sim.ram[0x4005], 0x78, "RAM[4005h]");
    expectEqual(results, sim.ram[0x4004], 0x00, "RAM[4004h] (displacement honoured)");
    expectEqual(results, sim.cpu.getRegD(), 0x78, "D");
    expectEqual(results, tstates, 14 + 23 + 23 + 4, "T-states");
    std::cout << std::endl;
}

} // namespace

int main() {
    TestResults results;
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Z80 Chained DD/FD Prefix Test Suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        testRegisterSelection(results);
        testRefreshCounter(results);
        testChainedPrefixMemoryAccess(results);

        return z80_test_support::reportResults("Chained DD/FD prefix tests", results);
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        return 1;
    }
}