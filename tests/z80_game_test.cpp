// Suite de benchmarks de juegos Z80.
// Ejecuta como benchmarks juegos de Spectrum extraídos de archivos TAP.

#include "benchmark_shared.h"
#include "tap_loader.h"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Z80 Game Benchmark Test Suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // Los archivos TAP se pasan como argumentos para evitar dependencias de C++17 filesystem.
        std::vector<std::string> tap_files;
        for (int i = 1; i < argc; ++i) {
            // argv es un array C de char*: el índice es aritmética de punteros
            // inevitable aquí (no hay std::span en C++17).
            tap_files.emplace_back(argv[i]); // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        }
        std::sort(tap_files.begin(), tap_files.end());

        std::vector<BenchmarkResult> results;
        int passed = 0;
        int failed = 0;

        for (const auto& tap_file : tap_files) {
            BenchmarkConfig config;
            // Configura un mínimo de rendimiento tolerante para cinco millones de instrucciones.
            config.instructions = 5000000;
            config.expected_min_mips = 5.0;

            if (z80_tap::loadGameFromTap(tap_file, config)) {
                BenchmarkResult result = runBenchmark(config);
                results.push_back(result);

                if (result.passed) {
                    passed++;
                } else {
                    failed++;
                }
            } else {
                std::cerr << "Error: no executable code block found in " << tap_file << std::endl;
                failed++;
            }
            std::cout << std::endl;
        }

        // Muestra el resumen de ejecución.
        std::cout << "========================================" << std::endl;
        std::cout << "Summary" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "Tests run: " << results.size() << std::endl;
        std::cout << "Passed: " << passed << std::endl;
        std::cout << "Failed: " << failed << std::endl;
        std::cout << std::endl;

        // Calcula el rendimiento medio de las pruebas aprobadas.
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

        if (results.empty()) {
            std::cout << "No benchmarks were run (no valid TAP files found)." << std::endl;
            return 1;
        }

        return (failed == 0) ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
