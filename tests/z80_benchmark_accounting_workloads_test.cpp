#include "benchmark_shared.h"
#include "z80_test_support.h"
#include <cmath>

namespace {

using z80_test_support::expect;
using z80_test_support::expectEqual;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

bool runProgramToHalt(TestBus& sim, const std::vector<uint8_t>& code, uint32_t callLimit) {
    std::copy(code.begin(), code.end(), sim.ram.begin());
    sim.cpu.reset();

    for (uint32_t calls = 0; calls < callLimit && !sim.cpu.isHalted(); ++calls) {
        sim.cpu.execute();
    }
    return sim.cpu.isHalted();
}

void testBenchmarkCountsCompletedInstructions(TestResults& results) {
    BenchmarkConfig config;
    config.name = "early HALT instruction accounting";
    config.code = {0x00, 0x76}; // NOP; HALT.
    config.instructions = 100;
    config.expected_min_mips = 0.0;
    config.max_execution_calls = 10;

    const BenchmarkResult result = runBenchmark(config);

    expectEqual(results, result.instructions, 2, "benchmark reports completed instructions before HALT");
    expectEqual(results, result.execution_calls, 2, "benchmark records actual execute calls");
    const double expectedMips = (2.0 / 1000000.0) / result.elapsed_seconds;
    expect(results, std::abs(result.mips - expectedMips) < 1e-12, "MIPS uses completed instructions");
}

void testBenchmarkBoundsPrefixYieldCalls(TestResults& results) {
    BenchmarkConfig config;
    config.name = "prefix yield call bound";
    config.code = {0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD};
    config.instructions = 2;
    config.expected_min_mips = 1.0;
    config.max_execution_calls = 3;

    const BenchmarkResult result = runBenchmark(config);

    expectEqual(results, result.execution_calls, 3, "prefix-yield calls stop at their independent call limit");
    expectEqual(results, result.instructions, 0, "prefix-yield calls do not count as completed instructions");
    expect(results, !result.passed, "incomplete prefix-only workload cannot pass the throughput threshold");
}

void testGeneratedWorkloadsPreserveTheirLoopCounter(TestResults& results) {
    struct WorkloadCase {
        std::vector<uint8_t> code;
        const char* name;
    };

    const std::array<WorkloadCase, 2> cases{
        {
            {generate_instruction_mix_test(3), "instruction mix"},
            {generate_arithmetic_test(3), "arithmetic heavy"},
        },
    };

    for (const auto& testCase : cases) {
        TestBus sim;
        const bool halted = runProgramToHalt(sim, testCase.code, 5000);
        expect(results, halted, std::string(testCase.name) + " reaches HALT after its requested iterations");
    }
}

} // namespace

int main() {
    TestResults results;
    try {
        testBenchmarkCountsCompletedInstructions(results);
        testBenchmarkBoundsPrefixYieldCalls(results);
        testGeneratedWorkloadsPreserveTheirLoopCounter(results);
        return z80_test_support::reportResults("Benchmark accounting and workload test", results);
    } catch (const std::exception& exception) {
        std::cerr << "Exception: " << exception.what() << std::endl;
        return 1;
    }
}
