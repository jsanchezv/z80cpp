#pragma once

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <string>

namespace z80_test_support {

// Bus mínimo compartido por estas pruebas: ofrece 64 KiB de RAM, acceso a
// opcode/datos y el estado de INT. Los demás callbacks se implementan como
// dispositivos neutros porque estos casos no necesitan E/S ni esperas.
class TestBus : public Z80BusInterface<TestBus> {
  public:
    Z80<TestBus> cpu;
    std::array<uint8_t, 0x10000> ram{};
    bool intActive{false};
    uint32_t opcodeFetches{0};
#ifdef WITH_BREAKPOINT_SUPPORT
    uint32_t breakpointCalls{0};
    uint16_t lastBreakpointAddress{0};
#endif

    TestBus() : cpu(*this) {
        cpu.reset();
    }

    // Cuenta las lecturas M1 para verificar el límite por llamada a execute().
    uint8_t fetchOpcodeImpl(uint16_t address) {
        ++opcodeFetches;
        return ram[address];
    }

#ifdef WITH_BREAKPOINT_SUPPORT
    uint8_t breakpointImpl(uint16_t address, uint8_t opcode) {
        ++breakpointCalls;
        lastBreakpointAddress = address;
        return opcode;
    }
#endif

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

    static void outPortImpl(uint16_t /*port*/, uint8_t /*value*/) {
    }

    static void addressOnBusImpl(uint16_t /*address*/, int32_t /*wstates*/) {
    }

    static void interruptHandlingTimeImpl(int32_t /*wstates*/) {
    }

    bool isActiveINTImpl() const {
        return intActive;
    }
};

// Acumulador sencillo para que cada ejecutable pueda reportar todas sus
// comprobaciones y terminar con un código de salida compatible con CTest.
struct TestResults {
    int checks{0};
    int failures{0};
};

// Compara valores enteros e informa el valor observado y el esperado.
inline void expectEqual(TestResults& results, uint64_t actual, uint64_t expected, const std::string& message) {
    ++results.checks;
    if (actual == expected) {
        std::cout << "  PASS: " << message << " = " << actual << std::endl;
    } else {
        ++results.failures;
        std::cout << "  FAIL: " << message << " = " << actual << " (expected " << expected << ")" << std::endl;
    }
}

inline void expect(TestResults& results, bool condition, const std::string& message) {
    ++results.checks;
    if (condition) {
        std::cout << "  PASS: " << message << std::endl;
    } else {
        ++results.failures;
        std::cout << "  FAIL: " << message << std::endl;
    }
}

// Imprime el resumen del ejecutable y devuelve fallo si alguna aserción no se
// cumplió, de modo que CTest detecte el fallo mediante el código de salida.
inline int reportResults(const std::string& testName, const TestResults& results) {
    std::cout << testName << ": " << results.checks - results.failures << "/" << results.checks << " checks passed"
              << std::endl;
    return results.failures == 0 ? 0 : 1;
}

} // namespace z80_test_support