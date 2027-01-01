// Suite de benchmarks de rendimiento del Z80.
// Pruebas C++ integradas con CMake/CTest.

#include "benchmark_shared.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

int main(int argc, char* argv[]) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Z80 Performance Benchmark Test Suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // Define los benchmarks. Las rutas son relativas al directorio de compilación;
        // los mínimos de MIPS son umbrales tolerantes para reducir fallos intermitentes.
        // is_cpm_program es true para programas CP/M (ZEXALL) y false para código Z80 sin CP/M.
        std::vector<BenchmarkConfig> benchmarks = {
            {"ZEXALL", "zexall.bin", {}, 10000000, 100.0, true},
            {"Instruction Mix", "", generate_instruction_mix_test(10000), 5000000, 100.0, false},
            {"Memory Intensive", "", generate_memory_intensive_test(1000), 2000000, 80.0, false},
            {"Arithmetic Heavy", "", generate_arithmetic_test(50000), 5000000, 90.0, false},
            {"Branch Heavy", "", generate_jump_test(10000), 3000000, 90.0, false},
        };

        // Ejecuta los benchmarks.
        std::vector<BenchmarkResult> results;
        int passed = 0;
        int failed = 0;

        for (const auto& config : benchmarks) {
            BenchmarkResult result = runBenchmark(config);
            results.push_back(result);

            if (result.passed) {
                passed++;
            } else {
                failed++;
            }

            std::cout << std::endl;
        }

        // Muestra el resumen.
        std::cout << "========================================" << std::endl;
        std::cout << "Summary" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "Tests run: " << results.size() << std::endl;
        std::cout << "Passed: " << passed << std::endl;
        std::cout << "Failed: " << failed << std::endl;
        std::cout << std::endl;

        // Calcula el rendimiento medio.
        double total_mips = 0;
        int valid_results = 0;
        for (const auto& result : results) {
            if (result.passed) {
                total_mips += result.mips;
                valid_results++;
            }
        }

        if (valid_results > 0) {
            double avg_mips = total_mips / valid_results;
            std::cout << "Average Performance: " << std::fixed << std::setprecision(2) << avg_mips << " MIPS"
                      << std::endl;
        }

        return (failed == 0) ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << std::endl;
        return 1;
    }
}
