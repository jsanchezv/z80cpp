#pragma once

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>

namespace z80_test_support {

// Señal de control lanzada por el bus de prueba cuando una ejecución supera el
// límite configurado de obtenciones; permite detectar el bloqueo sin colgar CTest.
struct PrefixFetchLimit : std::exception {};

// Bus mínimo compartido por estas pruebas: ofrece 64 KiB de RAM, acceso a
// opcode/datos y el estado de INT. Los demás callbacks se implementan como
// dispositivos neutros porque estos casos no necesitan E/S ni esperas.
class TestBus : public Z80BusInterface<TestBus> {
  public:
    Z80<TestBus> cpu;
    std::array<uint8_t, 0x10000> ram{};
    bool intActive{false};
    uint32_t opcodeFetches{0};
    uint32_t opcodeFetchLimit{0};

    TestBus() : cpu(*this) {
        cpu.reset();
    }

    // Cuenta las lecturas M1; el límite opcional convierte una cadena de
    // prefijos que no termina en una excepción controlada por la prueba.
    uint8_t fetchOpcodeImpl(uint16_t address) {
        ++opcodeFetches;
        // La excepción evita que una cadena ilimitada cuelgue la suite.
        if (opcodeFetchLimit != 0 && opcodeFetches == opcodeFetchLimit) {
            throw PrefixFetchLimit{};
        }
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

    static uint8_t inPortImpl([[maybe_unused]] uint16_t port) {
        return 0xff;
    }

    static void outPortImpl([[maybe_unused]] uint16_t port, [[maybe_unused]] uint8_t value) {
    }

    static void addressOnBusImpl([[maybe_unused]] uint16_t address, [[maybe_unused]] int32_t wstates) {
    }

    static void interruptHandlingTimeImpl([[maybe_unused]] int32_t wstates) {
    }

    [[nodiscard]] bool isActiveINTImpl() const {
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
inline int reportResults(std::string_view testName, const TestResults& results) {
    std::cout << testName << ": " << results.checks - results.failures << "/" << results.checks << " checks passed"
              << std::endl;
    return results.failures == 0 ? 0 : 1;
}

} // namespace z80_test_support