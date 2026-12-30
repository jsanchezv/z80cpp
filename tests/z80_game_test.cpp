// Suite de benchmarks de juegos Z80.
// Ejecuta como benchmarks juegos de Spectrum extraídos de archivos TAP.

#include "benchmark_shared.h"
#include "tap_loader.h"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Z80 Game Benchmark Test Suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // Busca todos los archivos TAP de la carpeta de ROM.
        std::vector<std::string> tap_files;
        const std::string roms_dir = "roms";

        if (fs::exists(roms_dir) && fs::is_directory(roms_dir)) {
            for (const auto& entry : fs::directory_iterator(roms_dir)) {
                if (entry.is_regular_file() && entry.path().extension() == ".tap") {
                    tap_files.push_back(entry.path().string());
                }
            }
            std::sort(tap_files.begin(), tap_files.end());
        } else {
            std::cerr << "Error: roms directory not found" << std::endl;
        }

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
