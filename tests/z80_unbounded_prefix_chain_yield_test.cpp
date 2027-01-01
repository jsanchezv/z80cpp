#include "z80_test_support.h"
#include <exception>
#include <iostream>

namespace {

using z80_test_support::expect;
using z80_test_support::expectEqual;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

// Una RAM llena de DD no contiene el opcode final que completaría una
// instrucción indexada. Cada llamada a execute() debe consumir un solo byte de
// prefijo y guardar el estado necesario para reanudar la instrucción.
int testExecutionYieldsOnUnboundedPrefixChain() {
    TestBus sim;
    sim.ram.fill(0xdd);
    sim.cpu.setRegSP(0x9000);
    sim.cpu.setIM(Z80<TestBus>::IntMode::IM1);
    sim.cpu.setIFF1(true);
    sim.cpu.setIFF2(true);
    sim.intActive = true;
    sim.opcodeFetches = 0;

    TestResults results;
    sim.cpu.execute();
    expectEqual(results, sim.opcodeFetches, 1, "One opcode fetch occurs in the first execute call");
    expect(results, sim.cpu.isPrefixPending(), "The unfinished DD-prefixed instruction remains pending");
    expectEqual(results, sim.cpu.getRegPC(), 1, "PC advances past the fetched DD prefix");
    expect(results, sim.cpu.isIFF1() && sim.cpu.getRegSP() == 0x9000, "INT is deferred while the prefix is pending");

    // The next prefix replaces DD with FD, and each call must still consume
    // exactly one opcode byte without accepting the pending interrupt.
    sim.ram[1] = 0xfd;
    sim.cpu.execute();
    expectEqual(results, sim.opcodeFetches, 2, "One additional opcode fetch occurs in the second call");
    expect(results, sim.cpu.isPrefixPending(), "The latest FD prefix remains pending");
    expectEqual(results, sim.cpu.getRegPC(), 2, "PC advances past the fetched FD prefix");
    expect(results, sim.cpu.isIFF1() && sim.cpu.getRegSP() == 0x9000, "INT remains deferred after another prefix");

    // Complete the indexed instruction. The last prefix selects IY, and only
    // this completed call may accept INT.
    sim.ram[2] = 0x21;
    sim.ram[3] = 0x34;
    sim.ram[4] = 0x12;
    sim.cpu.execute();

    expectEqual(results, sim.opcodeFetches, 3, "One opcode fetch occurs while completing the instruction");
    expect(results, !sim.cpu.isPrefixPending(), "The prefix state clears when the instruction completes");
    expect(results, sim.cpu.getRegIY() == 0x1234, "The resumed instruction uses the last FD prefix");
    expect(results, sim.cpu.getRegPC() == 0x0038 && !sim.cpu.isIFF1(), "INT is accepted after instruction completion");
    const auto returnAddress = static_cast<uint16_t>(sim.ram[0x8ffe] | (sim.ram[0x8fff] << 8));
    expectEqual(results, returnAddress, 5, "INT stacks the PC after the completed instruction");
    return z80_test_support::reportResults("Unbounded DD prefix-chain yield test", results);
}

} // namespace

int main() {
    try {
        return testExecutionYieldsOnUnboundedPrefixChain();
    } catch (const std::exception& exception) {
        std::cerr << "Exception: " << exception.what() << std::endl;
        return 1;
    }
}