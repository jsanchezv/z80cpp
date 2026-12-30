#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include <array>
#include <cstdint>
#include <iostream>

namespace {

// El bus cuenta las notificaciones para distinguir el HALT inicial de los
// ciclos de espera posteriores que la ULA del ZX81 también debe contabilizar.
class HaltExecDoneBus : public Z80BusInterface<HaltExecDoneBus> {
  public:
    Z80<HaltExecDoneBus> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint32_t execDoneCalls{0};

    HaltExecDoneBus() : cpu(*this) {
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

    static bool isActiveINTImpl() {
        return false;
    }

    void execDoneImpl() {
        ++execDoneCalls;
    }
};

} // namespace

int main() {
    HaltExecDoneBus sim;
    sim.ram[0x0000] = 0x76; // HALT
    sim.cpu.setExecDone(true);

    sim.cpu.execute();
    const auto notificationsAfterHaltOpcode = sim.execDoneCalls;
    sim.cpu.execute();

    const bool notifiedForHaltCycle = sim.execDoneCalls == notificationsAfterHaltOpcode + 1;
    std::cout << (notifiedForHaltCycle ? "PASS" : "FAIL") << ": execDone is called for a HALT wait cycle" << std::endl;
    return notifiedForHaltCycle ? 0 : 1;
}