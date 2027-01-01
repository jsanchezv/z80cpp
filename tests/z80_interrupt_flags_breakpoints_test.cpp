#include "z80_test_support.h"

namespace {

using z80_test_support::expect;
using z80_test_support::expectEqual;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

void testRetiRestoresIFF1(TestResults& results) {
    TestBus sim;
    sim.ram[0] = 0xED;
    sim.ram[1] = 0x4D;
    sim.ram[0x8000] = 0x34;
    sim.ram[0x8001] = 0x12;
    sim.cpu.setRegSP(0x8000);
    sim.cpu.setIFF1(false);
    sim.cpu.setIFF2(true);

    sim.cpu.execute();

    expect(results, sim.cpu.isIFF1(), "RETI restores IFF1 from an enabled IFF2");
    expectEqual(results, sim.cpu.getRegPC(), 0x1234, "RETI returns to the popped address");
}

void testAfSettersDoNotSetFlagQ(TestResults& results, uint8_t carryOpcode, const char* instruction) {
    {
        TestBus sim;
        sim.ram[0] = 0xF1; // POP AF.
        sim.ram[1] = carryOpcode;
        sim.ram[0x8000] = 0x28;
        sim.ram[0x8001] = 0x00;
        sim.cpu.setRegSP(0x8000);

        sim.cpu.execute();
        sim.cpu.execute();

        expect(results, sim.cpu.isBit3Flag() && sim.cpu.isBit5Flag(),
               std::string("POP AF leaves Q clear before ") + instruction);
    }

    {
        TestBus sim;
        sim.ram[0] = 0x08; // EX AF,AF'.
        sim.ram[1] = carryOpcode;
        sim.cpu.setRegAFx(0x0028);

        sim.cpu.execute();
        sim.cpu.execute();

        expect(results, sim.cpu.isBit3Flag() && sim.cpu.isBit5Flag(),
               std::string("EX AF,AF' leaves Q clear before ") + instruction);
    }
}

#ifdef WITH_BREAKPOINT_SUPPORT
void testPrefixedInstructionBreakpointAddress(TestResults& results) {
    TestBus sim;
    sim.ram[0] = 0xDD; // Prefix.
    sim.ram[1] = 0x00; // NOP, executed as an unprefixed opcode.
    sim.cpu.setBreakpointAddress(0, true);
    sim.cpu.setBreakpointAddress(2, true);

    sim.cpu.execute();
    sim.cpu.execute();

    expectEqual(results, sim.breakpointCalls, 1, "prefixed instruction checks only its starting breakpoint");
    expectEqual(results, sim.lastBreakpointAddress, 0, "breakpoint callback receives the prefix address");
}
#endif

} // namespace

int main() {
    TestResults results;
    try {
        testRetiRestoresIFF1(results);
        testAfSettersDoNotSetFlagQ(results, 0x37, "SCF");
        testAfSettersDoNotSetFlagQ(results, 0x3F, "CCF");
#ifdef WITH_BREAKPOINT_SUPPORT
        testPrefixedInstructionBreakpointAddress(results);
#endif
        return z80_test_support::reportResults("Interrupt, flags, and breakpoint behavior test", results);
    } catch (const std::exception& exception) {
        std::cerr << "Exception: " << exception.what() << std::endl;
        return 1;
    }
}
