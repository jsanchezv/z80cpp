#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include "z80_test_support.h"
#include <array>
#include <cstdint>

namespace {

using z80_test_support::expect;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

// Este bus ofrece un byte de reconocimiento distinto de FFh para verificar
// que IM 2 construye la dirección de la tabla con el valor presente en el bus.
class CustomVectorBus : public Z80BusInterface<CustomVectorBus> {
  public:
    Z80<CustomVectorBus> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint8_t vectorByte{0x42};
    bool intActive{true};

    CustomVectorBus() : cpu(*this) {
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

    [[nodiscard]] uint8_t interruptVectorImpl() const {
        return vectorByte;
    }
};

int testCustomInterruptVector() {
    CustomVectorBus sim;
    sim.ram[0x0100] = 0x00; // NOP
    sim.ram[0x2042] = 0x34;
    sim.ram[0x2043] = 0x12;
    sim.ram[0x20ff] = 0x78;
    sim.ram[0x2100] = 0x56;
    sim.cpu.setRegPC(0x0100);
    sim.cpu.setRegSP(0x9000);
    sim.cpu.setRegI(0x20);
    sim.cpu.setIM(Z80<CustomVectorBus>::IntMode::IM2);
    sim.cpu.setIFF1(true);
    sim.cpu.setIFF2(true);

    sim.cpu.execute();

    TestResults results;
    expect(results, sim.cpu.getRegPC() == 0x1234,
           "IM 2 uses the bus-provided interrupt vector byte instead of fixed FFh");
    return z80_test_support::reportResults("Custom IM 2 interrupt-vector test", results);
}

int testDefaultInterruptVector() {
    // TestBus omite interruptVectorImpl(): la interfaz debe mantener FFh por defecto.
    TestBus sim;
    sim.ram[0x0100] = 0x00; // NOP
    sim.ram[0x20ff] = 0x78;
    sim.ram[0x2100] = 0x56;
    sim.cpu.setRegPC(0x0100);
    sim.cpu.setRegSP(0x9000);
    sim.cpu.setRegI(0x20);
    sim.cpu.setIM(Z80<TestBus>::IntMode::IM2);
    sim.cpu.setIFF1(true);
    sim.cpu.setIFF2(true);
    sim.intActive = true;

    sim.cpu.execute();

    TestResults results;
    expect(results, sim.cpu.getRegPC() == 0x5678, "IM 2 defaults to interrupt vector byte FFh");
    return z80_test_support::reportResults("Default IM 2 interrupt-vector test", results);
}

} // namespace

int main() {
    try {
        int failures = testCustomInterruptVector();
        failures += testDefaultInterruptVector();
        return failures == 0 ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}