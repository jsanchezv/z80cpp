// Prueba autónoma de servicio de NMI/INT alrededor de una cadena de prefijos
// DD/FD encadenados (estilo nonmi).
//
// nonmi.tap (un test para el ZX Spectrum +2A/+3) salta a una región de RAM
// rellena de 0xFD y ejecuta una cadena larga de prefijos FD encadenados
// (FD FD FD ...). En el núcleo z80cpp, decodeDDFD re-arma prefixOpcode=0xFD
// ante cada prefijo anidado, de modo que el bucle while(true) de execute()
// seguiría re-obteniendo prefijos 0xFD indefinidamente.
//
// El muestreo de NMI/INT se hace al FINAL de execute() (tras el bucle de
// prefijos). Esta prueba verifica que, tras una cadena de prefijos FD
// encadenados, el núcleo alcanza ese punto de muestreo y sirve la NMI
// (PC -> 0x0066) y la INT (PC -> 0x0038), es decir, que no se queda
// encadenando prefijos para siempre sin atender las interrupciones.
//
// Para que la prueba termine, la interfaz de bus acota la cadena: tras un
// presupuesto de obtenciones de opcode, inyecta un NOP (0x00) que termina la
// cadena de prefijos y permite que execute() regrese a su punto de muestreo.

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include "z80_test_support.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

using z80_test_support::expectEqual;
using z80_test_support::TestResults;

// Interfaz de bus que modela la RAM del +2A/+3 (rellena de 0xFD al encendido)
// y acota la cadena de prefijos FD encadenados.
class NonmiChainSim : public Z80BusInterface<NonmiChainSim> {
  public:
    Z80<NonmiChainSim> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint64_t tstates{0};
    uint64_t fetchCount{0};
    uint64_t fetchBudget{0};
    bool injectTerminator{false};
    bool intActive{false};

    NonmiChainSim() : cpu(*this) {
        // El +2A/+3 deja la RAM con el patrón 0xFD al encendido.
        ram.fill(0xFD);
        cpu.reset();
    }

    // Obtención de opcode: cuenta las obtenciones y, al superar el
    // presupuesto, inyecta un NOP para terminar la cadena de prefijos.
    uint8_t fetchOpcodeImpl(uint16_t address) {
        tstates += 4;
        fetchCount++;
        if (injectTerminator && fetchCount > fetchBudget) {
            return 0x00; // NOP: termina la cadena de prefijos encadenados
        }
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

    [[nodiscard]] bool isActiveINTImpl() const {
        return intActive;
    }

#ifdef WITH_BREAKPOINT_SUPPORT
    uint8_t breakpointImpl(uint16_t, uint8_t opcode) {
        return opcode;
    }
#endif
};

// Reanuda la instrucción prefijada hasta completar la cadena; cada llamada a
// execute() procesa como máximo un bloque de prefijos y conserva el resto.
void executeUntilPrefixCompletes(NonmiChainSim& sim) {
    constexpr uint64_t maxPrefixExecutions = (4096 / 16) + 2;
    for (uint64_t execution = 0; execution < maxPrefixExecutions; ++execution) {
        sim.cpu.execute();
        if (!sim.cpu.isPrefixPending()) {
            return;
        }
    }
}

// Cadena de prefijos FD encadenados + NMI. La CPU salta a una región 0xFD y
// ejecuta una cadena larga de prefijos FD. Tras la cadena, el núcleo debe
// alcanzar el punto de muestreo de NMI al final de execute() y servirla
// (PC -> 0x0066). Verifica que la NMI no queda starvada por la cadena.
void testNMIServicedAfterChainedFDRun(TestResults& results) {
    std::cout << "Testing: NMI is serviced after a chained FD prefix run" << std::endl;

    NonmiChainSim sim;
    // La CPU salta directamente a la región 0xFD (como hace nonmi).
    sim.cpu.setRegPC(0x5B00);
    // Activa la NMI antes de ejecutar: debe servirse tras la cadena.
    sim.cpu.triggerNMI();

    // Acota la cadena de prefijos: tras 4096 obtenciones, inyecta un NOP.
    sim.injectTerminator = true;
    sim.fetchBudget = 4096;

    // Las llamadas sucesivas reanudan cada bloque hasta llegar al NOP que
    // termina la instrucción y permite muestrear NMI.
    executeUntilPrefixCompletes(sim);

    // La NMI debe haberse servido: el PC apunta a la rutina de NMI (0x0066).
    expectEqual(results, sim.cpu.getRegPC(), 0x0066, "PC (NMI vector)");
    // La línea NMI debe haberse consumido.
    expectEqual(results, sim.cpu.isNMI() ? 1 : 0, 0, "NMI line consumed");
    // La cadena de prefijos debe haberse procesado realmente.
    expectEqual(results, sim.fetchCount > sim.fetchBudget ? 1 : 0, 1, "prefix chain was processed");
    std::cout << std::endl;
}

// Cadena de prefijos FD encadenados + INT. La CPU salta a una región 0xFD y
// ejecuta una cadena larga de prefijos FD. Con INT activa, tras la cadena el
// núcleo debe alcanzar el punto de muestreo de INT al final de execute() y
// servirla (PC -> 0x0038 en IM0). Verifica que la INT no queda starvada.
void testINTServicedAfterChainedFDRun(TestResults& results) {
    std::cout << "Testing: INT is serviced after a chained FD prefix run" << std::endl;

    NonmiChainSim sim;
    // La CPU salta directamente a la región 0xFD (como hace nonmi).
    sim.cpu.setRegPC(0x5B00);
    // Habilita interrupciones y activa la línea INT.
    sim.cpu.setIFF1(true);
    sim.intActive = true;

    // Acota la cadena de prefijos: tras 4096 obtenciones, inyecta un NOP.
    sim.injectTerminator = true;
    sim.fetchBudget = 4096;

    // Las llamadas sucesivas reanudan cada bloque hasta llegar al NOP que
    // termina la instrucción y permite muestrear INT.
    executeUntilPrefixCompletes(sim);

    // La INT debe haberse servido: el PC apunta a la rutina de INT (0x0038).
    expectEqual(results, sim.cpu.getRegPC(), 0x0038, "PC (INT vector, IM0)");
    // La cadena de prefijos debe haberse procesado realmente.
    expectEqual(results, sim.fetchCount > sim.fetchBudget ? 1 : 0, 1, "prefix chain was processed");
    std::cout << std::endl;
}

} // namespace

int main() {
    TestResults results;
    std::cout << "========================================" << std::endl;
    std::cout << "Z80 Nonmi-Style Chained FD / NMI-INT Test Suite" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    try {
        testNMIServicedAfterChainedFDRun(results);
        testINTServicedAfterChainedFDRun(results);
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        return 1;
    }

    return z80_test_support::reportResults("Nonmi-style chained FD / NMI-INT tests", results);
}