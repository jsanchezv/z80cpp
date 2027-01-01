// Pruebas del comportamiento no documentado del registro escondido WZ
// (MEMPTR) tras LD (nn),A, OUT (n),A y LD A,(nn).
// Comportamiento esperado (igual que en hardware real):
//   * LD (nn),A (0x32): WZ = (A << 8) | ((nn + 1) & 0xFF). El byte alto es
//     el acumulador y el bajo se incrementa en 8 bits sin arrastre hacia el
//     alto: un aumento de 16 bits de nn envenenaría el byte alto.
//   * OUT (n),A (0xD3): WZ = (A << 8) | ((n + 1) & 0xFF), con la misma
//     regla de envoltura de 8 bits y sin arrastre.
//   * LD A,(nn) (0x3A): el byte bajo de WZ queda en (nn + 1) & 0xFF.
// Esos bits se filtran a los bits 3 y 5 de F mediante BIT n,(HL), que toma
// los bits 3/5 de F del byte alto de MEMPTR.
// Las pruebas fallan si el núcleo suma nn + 1 en 16 bits (arrastre al byte
// alto), olvida el +1 o no copia A en el byte alto de WZ.

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include "z80_test_support.h"
#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

using z80_test_support::expect;
using z80_test_support::expectEqual;
using z80_test_support::TestResults;

// Bus con 64 KiB de RAM que registra la última salida realizada, para poder
// comprobar la dirección de puerto de 16 bits de OUT (n),A.
class MemptrQuirkSim : public Z80BusInterface<MemptrQuirkSim> {
  public:
    Z80<MemptrQuirkSim> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint32_t outPortCalls{0};
    uint16_t lastOutPort{0};
    uint8_t lastOutValue{0};

    MemptrQuirkSim() : cpu(*this) {
        cpu.reset();
    }

    uint8_t fetchOpcodeImpl(uint16_t address) {
        return ram[address];
    }

    uint8_t peek8Impl(uint16_t address) {
        return ram[address];
    }

    void poke8Impl(uint16_t address, uint8_t value) {
        ram[address] = value;
    }

    uint16_t peek16Impl(uint16_t address) {
        const auto nextAddress = static_cast<uint16_t>(address + 1);
        return static_cast<uint16_t>(ram[address] | (static_cast<uint16_t>(ram[nextAddress]) << 8));
    }

    void poke16Impl(uint16_t address, RegisterPair word) {
        ram[address] = word.byte8.lo;
        ram[static_cast<uint16_t>(address + 1)] = word.byte8.hi;
    }

    static uint8_t inPortImpl(uint16_t /*port*/) {
        return 0xff;
    }

    void outPortImpl(uint16_t port, uint8_t value) {
        ++outPortCalls;
        lastOutPort = port;
        lastOutValue = value;
    }

    static void addressOnBusImpl(uint16_t /*address*/, int32_t /*wstates*/) {
    }

    static void interruptHandlingTimeImpl(int32_t /*wstates*/) {
    }

    Z80_NODISCARD static bool isActiveINTImpl() {
        return false;
    }
};

// Formatea 'value' en hexadecimal con 'digits' dígitos y sufijo 'h'.
std::string toHex(uint32_t value, int digits) {
    std::ostringstream stream;
    stream << std::hex << std::uppercase << std::setw(digits) << std::setfill('0') << value << 'h';
    return stream.str();
}

// LD (nn),A debe dejar WZ = (A << 8) | ((nn + 1) & 0xFF): el byte alto es el
// acumulador y el bajo se envuelve en 8 bits sin arrastre. Se incluyen los
// casos nn = xx FFh, donde un incremento de 16 bits trasladaría un 1 al byte
// alto, y casos con A = 00h para comprobar que el byte alto es A y no nn+1.
void testLdNnAUpdatesMemPtr(TestResults& results) {
    struct Case {
        uint16_t nn;
        uint8_t regA;
        uint16_t expectedMemPtr;
    };

    const std::array<Case, 8> cases{
        {
            {0x1234, 0x5C, 0x5C35}, // 34h + 1 = 35h
            {0x12FF, 0x5C, 0x5C00}, // FFh + 1 se envuelve a 00h sin arrastre
            {0x00FF, 0x00, 0x0000}, // envoltura con A = 00h
            {0x00FF, 0xFF, 0xFF00},
            {0x0100, 0x28, 0x2801}, // 00h + 1 = 01h
            {0xABFF, 0x08, 0x0800}, // otra envoltura, con el bit 3 de A activo
            {0x1234, 0x00, 0x0035}, // el byte alto debe ser 00h, no 13h
            {0x1234, 0x10, 0x1035}, // A con el bit 4 activo (bits 3/5 a cero)
        },
    };

    std::cout << "Testing: LD (nn),A updates MEMPTR to (A << 8) | ((nn + 1) & 0xFF)" << std::endl;
    for (const auto& testCase : cases) {
        MemptrQuirkSim sim;
        sim.ram[0x0000] = 0x32;
        sim.ram[0x0001] = static_cast<uint8_t>(testCase.nn & 0xFF);
        sim.ram[0x0002] = static_cast<uint8_t>(testCase.nn >> 8);
        sim.ram[0x0003] = 0x76; // HALT: nunca se alcanza
        sim.cpu.setRegA(testCase.regA);

        sim.cpu.execute();

        const std::string description = "LD (" + toHex(testCase.nn, 4) + "),A with A=" + toHex(testCase.regA, 2);
        expectEqual(results, sim.cpu.getMemPtr(), testCase.expectedMemPtr, description + " -> MEMPTR");
        expectEqual(results, sim.ram[testCase.nn], testCase.regA, description + " -> memory write lands at nn");
    }
    std::cout << std::endl;
}

// BIT n,(HL) toma los bits 3 y 5 de F del byte alto de MEMPTR. Después de
// LD (nn),A ese byte es el acumulador, de modo que el almacenamiento se
// filtra a F a través del registro escondido. La referencia se calcula del
// propio getMemPtr(), por lo que la prueba verifica ambas cosas: que el byte
// alto de MEMPTR es A y que F[3:5] sigue a MEMPTR.
void testLdNnAMemPtrLeaksIntoBitFlags(TestResults& results) {
    struct Case {
        uint16_t nn;
        uint8_t regA;
    };

    const std::array<Case, 5> cases{
        {
            {0x12FF, 0x5C}, // F[3]=1, F[5]=0; con el bug nn+1 de 16 bits sería 13h
            {0x0100, 0x28}, // F[3]=F[5]=1
            {0x00FF, 0x00}, // F[3]=F[5]=0
            {0x78FF, 0x30}, // F[5]=1, F[3]=0; con el bug sería 79h
            {0x1234, 0x20}, // F[5]=1, F[3]=0
        },
    };

    std::cout << "Testing: MEMPTR leaks into F bits 3/5 via BIT n,(HL) after LD (nn),A" << std::endl;
    for (const auto& testCase : cases) {
        MemptrQuirkSim sim;
        sim.ram[0x0000] = 0x32;
        sim.ram[0x0001] = static_cast<uint8_t>(testCase.nn & 0xFF);
        sim.ram[0x0002] = static_cast<uint8_t>(testCase.nn >> 8);
        sim.ram[0x0003] = 0xCB; // prefijo CB
        sim.ram[0x0004] = 0x5E; // BIT 3,(HL)
        sim.ram[0x0005] = 0x76; // HALT
        sim.cpu.setRegA(testCase.regA);
        sim.cpu.setRegHL(0x4000);
        sim.ram[0x4000] = 0x00; // valor cero: BIT debe activar el flag zero

        sim.cpu.execute(); // LD (nn),A
        sim.cpu.execute(); // BIT 3,(HL)

        const std::string description =
            "LD (" + toHex(testCase.nn, 4) + "),A with A=" + toHex(testCase.regA, 2) + " then BIT 3,(HL)";
        expectEqual(results, (sim.cpu.getMemPtr() >> 8) & 0xFF, testCase.regA,
                    description + " -> MEMPTR high byte = A");
        expectEqual(results, sim.cpu.getFlags() & 0x28, (sim.cpu.getMemPtr() >> 8) & 0x28,
                    description + " -> F bits 3/5 follow MEMPTR");
        expect(results, sim.cpu.isZeroFlag(), description + " -> zero flag sanity (BIT read memory at HL)");
    }
    std::cout << std::endl;
}

// OUT (n),A debe dejar WZ = (A << 8) | ((n + 1) & 0xFF) y emitir el puerto
// de 16 bits (A << 8) | n con el valor de A. Se incluye n = FFh, donde un
// incremento de 16 bits trasladaría un 1 al byte alto de A.
void testOutNnAUpdatesMemPtr(TestResults& results) {
    struct Case {
        uint8_t port;
        uint8_t regA;
        uint16_t expectedMemPtr;
        uint16_t expectedPortAddress;
    };

    const std::array<Case, 6> cases{
        {
            {0xFF, 0x5C, 0x5C00, 0x5CFF}, // FFh + 1 se envuelve a 00h sin arrastre
            {0xFF, 0x00, 0x0000, 0x00FF},
            {0x00, 0x28, 0x2801, 0x2800}, // 00h + 1 = 01h
            {0x34, 0xFF, 0xFF35, 0xFF34},
            {0x34, 0x10, 0x1035, 0x1034}, // detecta la ausencia del +1
            {0xFF, 0x28, 0x2800, 0x28FF},
        },
    };

    std::cout << "Testing: OUT (n),A updates MEMPTR to (A << 8) | ((n + 1) & 0xFF)" << std::endl;
    for (const auto& testCase : cases) {
        MemptrQuirkSim sim;
        sim.ram[0x0000] = 0xD3;
        sim.ram[0x0001] = testCase.port;
        sim.ram[0x0002] = 0x76; // HALT: nunca se alcanza
        sim.cpu.setRegA(testCase.regA);

        sim.cpu.execute();

        const std::string description = "OUT (" + toHex(testCase.port, 2) + "),A with A=" + toHex(testCase.regA, 2);
        expectEqual(results, sim.outPortCalls, 1u, description + " -> one port write");
        expectEqual(results, sim.lastOutPort, testCase.expectedPortAddress, description + " -> port address (A:n)");
        expectEqual(results, sim.lastOutValue, testCase.regA, description + " -> port value = A");
        expectEqual(results, sim.cpu.getMemPtr(), testCase.expectedMemPtr, description + " -> MEMPTR");
    }
    std::cout << std::endl;
}

// Igual que con LD (nn),A, el MEMPTR dejado por OUT (n),A se filtra a los
// bits 3 y 5 de F a través de BIT n,(HL).
void testOutNnAMemPtrLeaksIntoBitFlags(TestResults& results) {
    struct Case {
        uint8_t port;
        uint8_t regA;
    };

    const std::array<Case, 3> cases{
        {
            {0xFF, 0x27}, // F[5]=1, F[3]=0; con arrastre de 16 bits sería 28h
            {0xFF, 0x1F}, // F[3]=F[5]=0; con arrastre de 16 bits sería 20h
            {0x34, 0x5C}, // F[3]=1, F[5]=0
        },
    };

    std::cout << "Testing: MEMPTR leaks into F bits 3/5 via BIT n,(HL) after OUT (n),A" << std::endl;
    for (const auto& testCase : cases) {
        MemptrQuirkSim sim;
        sim.ram[0x0000] = 0xD3;
        sim.ram[0x0001] = testCase.port;
        sim.ram[0x0002] = 0xCB; // prefijo CB
        sim.ram[0x0003] = 0x5E; // BIT 3,(HL)
        sim.ram[0x0004] = 0x76; // HALT
        sim.cpu.setRegA(testCase.regA);
        sim.cpu.setRegHL(0x4000);
        sim.ram[0x4000] = 0x00; // valor cero: BIT debe activar el flag zero

        sim.cpu.execute(); // OUT (n),A
        sim.cpu.execute(); // BIT 3,(HL)

        const std::string description =
            "OUT (" + toHex(testCase.port, 2) + "),A with A=" + toHex(testCase.regA, 2) + " then BIT 3,(HL)";
        expectEqual(results, (sim.cpu.getMemPtr() >> 8) & 0xFF, testCase.regA,
                    description + " -> MEMPTR high byte = A");
        expectEqual(results, sim.cpu.getFlags() & 0x28, (sim.cpu.getMemPtr() >> 8) & 0x28,
                    description + " -> F bits 3/5 follow MEMPTR");
        expect(results, sim.cpu.isZeroFlag(), description + " -> zero flag sanity (BIT read memory at HL)");
    }
    std::cout << std::endl;
}

// LD A,(nn) carga A desde nn y deja el byte bajo de WZ en (nn + 1) & 0xFF.
// Se comprueba la regla consistente del byte bajo sin exigir nada más del
// byte alto, que la descripción del fallo no especifica con claridad.
void testLdANnIncrementsMemPtrLowByte(TestResults& results) {
    struct Case {
        uint16_t nn;
        uint8_t value;
    };

    const std::array<Case, 5> cases{
        {
            {0x1234, 0xAB},
            {0x12FF, 0xCD}, // el byte bajo se envuelve a 00h
            {0x00FF, 0x00},
            {0x0100, 0x28},
            {0x3456, 0xFF},
        },
    };

    std::cout << "Testing: LD A,(nn) loads A and sets MEMPTR low byte to (nn + 1) & 0xFF" << std::endl;
    for (const auto& testCase : cases) {
        MemptrQuirkSim sim;
        sim.ram[0x0000] = 0x3A;
        sim.ram[0x0001] = static_cast<uint8_t>(testCase.nn & 0xFF);
        sim.ram[0x0002] = static_cast<uint8_t>(testCase.nn >> 8);
        sim.ram[0x0003] = 0x76; // HALT: nunca se alcanza
        sim.ram[testCase.nn] = testCase.value;

        sim.cpu.execute();

        const std::string description = "LD A,(" + toHex(testCase.nn, 4) + ") with memory=" + toHex(testCase.value, 2);
        expectEqual(results, sim.cpu.getRegA(), testCase.value, description + " -> A loaded from nn");
        expectEqual(results, sim.cpu.getMemPtr() & 0xFF, (testCase.nn + 1) & 0xFF,
                    description + " -> MEMPTR low byte = (nn + 1) & 0xFF");
    }
    std::cout << std::endl;
}

} // namespace

int main() {
    TestResults results;
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Z80 MEMPTR/WZ quirk test suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        testLdNnAUpdatesMemPtr(results);
        testLdNnAMemPtrLeaksIntoBitFlags(results);
        testOutNnAUpdatesMemPtr(results);
        testOutNnAMemPtrLeaksIntoBitFlags(results);
        testLdANnIncrementsMemPtrLowByte(results);

        return z80_test_support::reportResults("MEMPTR/WZ quirk tests", results);
    } catch (const std::exception& exception) {
        std::cerr << "Exception: " << exception.what() << std::endl;
        return 1;
    }
}