#pragma once

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

// Configuración del benchmark.
struct BenchmarkConfig {
    std::string name;
    std::string file;          // Para pruebas basadas en archivos, como ZEXALL.
    std::vector<uint8_t> code; // Para programas cargados en memoria.
    int64_t instructions = 0;
    double expected_min_mips = 0.0; // MIPS mínimos aceptables.
    bool is_cpm_program = false;    // true para CP/M (como ZEXALL); false para Z80 sin sistema anfitrión.
    uint16_t load_address = 0;      // Dirección de carga de programas Z80 sin CP/M.
};

// Resultado del benchmark.
struct BenchmarkResult {
    std::string name;
    double elapsed_seconds{};
    int64_t instructions{};
    int64_t tstates{};
    double mips{};
    double mts_per_sec{};
    double speedup{};
    bool passed{};
};

class BenchmarkSim : public Z80BusInterface<BenchmarkSim> {
  public:
    Z80<BenchmarkSim> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint64_t tstates{0};
    bool cpmMode{false};
    volatile bool finished{false};

    BenchmarkSim() : cpu(*this) {
    }

    // Implementación de la interfaz del bus.
    uint8_t fetchOpcodeImpl(uint16_t address) {
        tstates += 4;
        return ram[address];
    }

    uint8_t peek8Impl(uint16_t address) {
        tstates += 3;
        return ram[address];
    }

    void poke8Impl(uint16_t address, uint8_t value) {
        tstates += 3;
        ram[address] = value;
    }

    uint16_t peek16Impl(uint16_t address) {
        tstates += 6;
        return ram[address] | (ram[(address + 1) & 0xFFFF] << 8);
    }

    void poke16Impl(uint16_t address, RegisterPair word) {
        tstates += 6;
        ram[address] = word.byte8.lo;
        ram[(address + 1) & 0xFFFF] = word.byte8.hi;
    }

    uint8_t inPortImpl(uint16_t port) {
        tstates += 4;
        return 0xFF;
    }

    void outPortImpl(uint16_t port, uint8_t value) {
        tstates += 4;
    }

    void addressOnBusImpl(uint16_t address, int32_t wstates) {
        tstates += wstates;
    }

    void interruptHandlingTimeImpl(int32_t wstates) {
        tstates += wstates;
    }

    static bool isActiveINTImpl() {
        return false;
    }

#ifdef WITH_BREAKPOINT_SUPPORT
    uint8_t breakpointImpl(uint16_t address, uint8_t opcode) {
        return opcode; // Los benchmarks no procesan puntos de interrupción.
    }
#endif

    // Métodos auxiliares.
    std::array<uint8_t, 0x10000>& getRam() {
        return ram;
    }

    Z80<BenchmarkSim>& getCpu() {
        return cpu;
    }

    [[nodiscard]] uint64_t getTstates() const {
        return tstates;
    }

    void setCpmMode(bool mode) {
        cpmMode = mode;
    }
};

// Ejecuta un benchmark.
inline BenchmarkResult runBenchmark(const BenchmarkConfig& config) {
    BenchmarkResult result;
    result.name = config.name;
    result.instructions = config.instructions;
    result.passed = false;

    std::cout << "Testing: " << config.name << std::endl;

    // Crea el simulador.
    BenchmarkSim sim;
    sim.setCpmMode(config.is_cpm_program);

    if (!config.code.empty()) {
        // Carga el programa desde memoria.
        if (config.code.size() + config.load_address > 0x10000) {
            std::cerr << "  ERROR: Code too large for RAM" << std::endl;
            return result;
        }
        std::copy(config.code.begin(), config.code.end(), std::next(sim.getRam().begin(), config.load_address));
    } else if (!config.file.empty()) {
        // Carga el programa desde un archivo binario.
        std::ifstream file(config.file, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::cerr << "  ERROR: Cannot open file: " << config.file << std::endl;
            return result;
        }

        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        if (config.is_cpm_program) {
            // Programa CP/M (como ZEXALL): se carga en 0x100.
            size = std::min<std::streamsize>(size, 0x10000 - 0x100);
            file.read(reinterpret_cast<char*>(&sim.getRam()[0x100]), size);
            file.close();

            // Prepara el entorno CP/M.
            sim.getRam()[0] = 0xC3; // JP 0x100.
            sim.getRam()[1] = 0x00;
            sim.getRam()[2] = 0x01;
            sim.getRam()[5] = 0xC9; // RET en la dirección de llamada BDOS.
        } else {
            // Programa Z80 sin CP/M (prueba sintética): se carga en 0x0000.
            size = std::min<std::streamsize>(size, 0x10000);
            file.read(reinterpret_cast<char*>(sim.getRam().data()), size);
            file.close();
        }
    } else {
        std::cerr << "  ERROR: No code or file specified" << std::endl;
        return result;
    }

    // Reinicia la CPU.
    sim.getCpu().reset();

    // Si el programa Z80 tiene una dirección de carga personalizada, inicia PC allí.
    if (!config.is_cpm_program && config.load_address != 0) {
        sim.getCpu().setRegPC(config.load_address);
    }

    uint64_t instructionsExecuted = 0;

    // Ejecuta el benchmark.
    auto start = std::chrono::high_resolution_clock::now();

    while (instructionsExecuted < config.instructions && !sim.getCpu().isHalted()) {
        sim.getCpu().execute();
        instructionsExecuted++;
    }

    auto end = std::chrono::high_resolution_clock::now();

    // Calcula las métricas.
    std::chrono::duration<double> elapsed = end - start;
    result.elapsed_seconds = elapsed.count();
    result.tstates = static_cast<int64_t>(sim.getTstates());

    if (result.elapsed_seconds > 0) {
        result.mips = (static_cast<double>(config.instructions) / 1000000.0) / result.elapsed_seconds;
        result.mts_per_sec = (static_cast<double>(result.tstates) / 1000000.0) / result.elapsed_seconds;
        result.speedup = result.mts_per_sec / 3.5; // El ZX Spectrum funciona a 3,5 MHz.
        result.passed = result.mips >= config.expected_min_mips;
    }

    // Muestra los resultados.
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "  Time: " << std::fixed << std::setprecision(3) << result.elapsed_seconds << " sec" << std::endl;
    std::cout << "  T-States: " << result.tstates << " (" << result.mts_per_sec << " MT/s)" << std::endl;
    std::cout << "  Speedup: " << result.speedup << "%" << std::endl;
    if (result.instructions > 0) {
        std::cout << "  MIPS: " << result.mips << std::endl;
    }
    std::cout << "  Result: " << (result.passed ? "Passed" : "Failed") << std::endl << std::endl;

    return result;
}
