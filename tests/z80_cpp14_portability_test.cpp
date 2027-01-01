// Prueba de regresión de portabilidad (README: "Usage / Integration ->
// Portability"): las cabeceras públicas deben seguir siendo consumibles desde
// código C++14, el estándar que anuncia la interfaz exportada (cxx_std_14).
// Este ejecutable se compila con CXX_STANDARD 14 (ver tests/CMakeLists.txt),
// de modo que si se reintroducen características exclusivas de C++17 en
// include/ (variables inline, [[nodiscard]], [[maybe_unused]], if constexpr,
// std::string_view, ...) la compilación de esta prueba falla.
//
// No se incluye z80_test_support.h a propósito para mantener esta prueba
// centrada en la compilación directa de las cabeceras públicas.

#include "z80.h"
#include "z80_bus_interface.h"
#include "z80_types.h"

#include <array>
#include <cstdint>
#include <iostream>

namespace {

// Máquina mínima con contrato CRTP: métodos *Impl públicos y sin declaración
// friend. Si el núcleo llegara a exigir acceso friend o métodos privados al
// bus, esta clase dejaría de compilar.
class PortableMachine : public Z80BusInterface<PortableMachine> {
  public:
    Z80<PortableMachine> cpu;
    std::array<uint8_t, 0x10000> ram{};

    PortableMachine() : cpu(*this) {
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

    // Los stubs neutros se mantienen no estáticos por simetría con el resto
    // de callbacks *Impl de la máquina (decisión del proyecto).
    uint8_t inPortImpl(uint16_t /*port*/) { // NOLINT(readability-convert-member-functions-to-static)
        return 0xff;
    }

    void outPortImpl(uint16_t /*port*/, uint8_t /*value*/) {
    }

    void addressOnBusImpl(uint16_t /*address*/, int32_t /*wstates*/) {
    }

    void interruptHandlingTimeImpl(int32_t /*wstates*/) {
    }

    bool isActiveINTImpl() const { // NOLINT(readability-convert-member-functions-to-static)
        return false;
    }
};

// Utilidades de aserción locales para mantener independiente esta prueba de
// compatibilidad de los helpers del resto de tests. Se agrupan en una
// estructura (instantanciada como local en main) para no dejar variables
// globales mutables.
struct LocalResults {
    int checks{0};
    int failures{0};

    void expect(bool condition, const char* message) {
        ++checks;
        if (condition) {
            std::cout << "  PASS: " << message << std::endl;
        } else {
            ++failures;
            std::cout << "  FAIL: " << message << std::endl;
        }
    }
};

} // namespace

int main() {
    try {
        PortableMachine machine;

        // Programa de cuenta atrás:
        //   0x0000: 3E 05    LD A,05h
        //   0x0002: 3D       loop: DEC A
        //   0x0003: 20 FD    JR NZ,loop
        //   0x0005: 76       HALT
        machine.ram[0x0000] = 0x3e;
        machine.ram[0x0001] = 0x05;
        machine.ram[0x0002] = 0x3d;
        machine.ram[0x0003] = 0x20;
        machine.ram[0x0004] = 0xfd;
        machine.ram[0x0005] = 0x76;

        // 12 instrucciones: LD A + 5 x (DEC A + JR NZ) + HALT.
        for (int i = 0; i < 12; ++i) {
            machine.cpu.execute();
        }

        LocalResults results;
        results.expect(machine.cpu.getRegA() == 0x00, "countdown loop ends with A=0");
        results.expect(machine.cpu.isZeroFlag(), "DEC A sets the zero flag on the last iteration");
        results.expect(machine.cpu.isHalted(), "CPU is halted after HALT");

        std::cout << "C++14 portability test: " << results.checks - results.failures << "/" << results.checks
                  << " checks passed" << std::endl;
        return results.failures == 0 ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}