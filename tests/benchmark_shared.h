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
#include <limits>
#include <string>
#include <vector>

// Configuración del benchmark.
struct BenchmarkConfig {
    std::string name;
    std::string file;          // Para pruebas basadas en archivos, como ZEXALL.
    std::vector<uint8_t> code; // Para programas cargados en memoria.
    int64_t instructions = 0;
    double expected_min_mips = 0.0;   // MIPS mínimos aceptables.
    bool is_cpm_program = false;      // true para CP/M (como ZEXALL); false para Z80 sin sistema anfitrión.
    uint16_t load_address = 0;        // Dirección de carga de programas Z80 sin CP/M.
    uint64_t max_execution_calls = 0; // Límite de respaldo para ejecuciones que ceden en prefijos.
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
    uint64_t execution_calls{};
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

    uint64_t getTstates() const {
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
    result.instructions = 0;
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

    const uint64_t instructionLimit = config.instructions > 0 ? static_cast<uint64_t>(config.instructions) : 0;
    const uint64_t defaultExecutionCallLimit = instructionLimit > std::numeric_limits<uint64_t>::max() / 2
                                                   ? std::numeric_limits<uint64_t>::max()
                                                   : instructionLimit * 2;
    const uint64_t executionCallLimit =
        config.max_execution_calls == 0 ? defaultExecutionCallLimit : config.max_execution_calls;
    uint64_t instructionsExecuted = 0;
    uint64_t executionCalls = 0;

    // Ejecuta el benchmark.
    auto start = std::chrono::high_resolution_clock::now();

    while (instructionsExecuted < instructionLimit && executionCalls < executionCallLimit && !sim.getCpu().isHalted()) {
        sim.getCpu().execute();
        executionCalls++;
        if (!sim.getCpu().isPrefixPending()) {
            instructionsExecuted++;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();

    // Calcula las métricas.
    std::chrono::duration<double> elapsed = end - start;
    result.elapsed_seconds = elapsed.count();
    result.tstates = static_cast<int64_t>(sim.getTstates());
    result.instructions = static_cast<int64_t>(instructionsExecuted);
    result.execution_calls = executionCalls;

    if (result.elapsed_seconds > 0) {
        result.mips = (static_cast<double>(instructionsExecuted) / 1000000.0) / result.elapsed_seconds;
        result.mts_per_sec = (static_cast<double>(result.tstates) / 1000000.0) / result.elapsed_seconds;
        result.speedup = result.mts_per_sec / 3.5; // El ZX Spectrum funciona a 3,5 MHz.
        result.passed = result.mips >= config.expected_min_mips;
    }

    // Muestra los resultados.
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "  Time: " << std::fixed << std::setprecision(3) << result.elapsed_seconds << " sec" << std::endl;
    std::cout << "  T-States: " << result.tstates << " (" << result.mts_per_sec << " MT/s)" << std::endl;
    std::cout << "  Completed instructions: " << result.instructions << " (" << result.execution_calls
              << " execute calls)" << std::endl;
    std::cout << "  Speedup: " << result.speedup << "%" << std::endl;
    if (result.instructions > 0) {
        std::cout << "  MIPS: " << result.mips << std::endl;
    }
    std::cout << "  Result: " << (result.passed ? "Passed" : "Failed") << std::endl << std::endl;

    return result;
}

// --- Funciones auxiliares para generar programas de prueba ---

// Añade un byte al programa.
inline void push_byte(std::vector<uint8_t>& code, uint8_t byte) {
    code.push_back(byte);
}

// Añade varios bytes al programa.
inline void push_bytes(std::vector<uint8_t>& code, std::initializer_list<uint8_t> bytes) {
    code.insert(code.end(), bytes);
}

// Añade una palabra de 16 bits en orden little-endian.
inline void push_word(std::vector<uint8_t>& code, uint16_t word) {
    code.push_back(word & 0xFF);
    code.push_back((word >> 8) & 0xFF);
}

inline std::vector<uint8_t> generate_instruction_mix_test(int iterations = 10000) {
    std::vector<uint8_t> code;

    // Carga en BC el número de iteraciones.
    push_byte(code, 0x01); // LD BC,nn.
    push_word(code, static_cast<uint16_t>(iterations));

    size_t loop_start = code.size();

    push_byte(code, 0xC5); // Preserve BC, which is the loop counter.

    // Operaciones aritméticas.
    push_bytes(code, {0x3E, 0x42}); // LD A, 0x42.
    push_bytes(code, {0xC6, 0x10}); // ADD A, 0x10.
    push_bytes(code, {0xD6, 0x08}); // SUB 0x08.
    push_bytes(code, {0xE6, 0x0F}); // AND 0x0F.
    push_bytes(code, {0xF6, 0x20}); // OR 0x20.
    push_bytes(code, {0xEE, 0x55}); // XOR 0x55.

    // Operaciones con registros.
    push_byte(code, 0x47); // LD B, A.
    push_byte(code, 0x4F); // LD C, A.
    push_byte(code, 0x57); // LD D, A.
    push_byte(code, 0x5F); // LD E, A.
    push_byte(code, 0x67); // LD H, A.
    push_byte(code, 0x6F); // LD L, A.

    // Operaciones de 16 bits.
    push_bytes(code, {0x21, 0x00, 0x80}); // LD HL, 0x8000.
    push_byte(code, 0x23);                // INC HL.
    push_byte(code, 0x2B);                // DEC HL.
    push_byte(code, 0x09);                // ADD HL, BC.

    // Operaciones de memoria.
    push_byte(code, 0x77); // LD (HL), A.
    push_byte(code, 0x7E); // LD A, (HL).

    // Rotaciones.
    push_byte(code, 0x07); // RLCA.
    push_byte(code, 0x0F); // RRCA.
    push_byte(code, 0x17); // RLA.
    push_byte(code, 0x1F); // RRA.

    // Operaciones de pila.
    push_byte(code, 0xC5); // PUSH BC.
    push_byte(code, 0xD5); // PUSH DE.
    push_byte(code, 0xE5); // PUSH HL.
    push_byte(code, 0xE1); // POP HL.
    push_byte(code, 0xD1); // POP DE.
    push_byte(code, 0xC1); // POP BC.

    // Control del bucle.
    push_byte(code, 0xC1); // Restore the loop counter.
    push_byte(code, 0x0B); // DEC BC.
    push_byte(code, 0x78); // LD A, B.
    push_byte(code, 0xB1); // OR C.
    int offset = 256 - static_cast<int>(code.size() - loop_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, loop_start.

    // Detiene la CPU.
    push_byte(code, 0x76);

    return code;
}

inline std::vector<uint8_t> generate_memory_intensive_test(int size = 1000) {
    std::vector<uint8_t> code;

    // Inicializa HL con la dirección inicial del búfer.
    push_bytes(code, {0x21, 0x00, 0x80}); // LD HL, 0x8000.

    // Carga en BC el tamaño del búfer.
    push_byte(code, 0x01);
    push_word(code, static_cast<uint16_t>(size));

    // Bucle de llenado.
    size_t fill_start = code.size();
    push_bytes(code, {0x3E, 0x55}); // LD A, 0x55.
    push_byte(code, 0x77);          // LD (HL), A.
    push_byte(code, 0x23);          // INC HL.
    push_byte(code, 0x0B);          // DEC BC.
    push_byte(code, 0x78);          // LD A, B.
    push_byte(code, 0xB1);          // OR C.
    int offset = 256 - static_cast<int>(code.size() - fill_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, fill_start.

    // Restablece el puntero.
    push_bytes(code, {0x21, 0x00, 0x80}); // LD HL, 0x8000.
    push_byte(code, 0x01);
    push_word(code, static_cast<uint16_t>(size));

    // Bucle de lectura.
    size_t read_start = code.size();
    push_byte(code, 0x7E);          // LD A, (HL).
    push_bytes(code, {0xC6, 0x01}); // ADD A, 1.
    push_byte(code, 0x77);          // LD (HL), A.
    push_byte(code, 0x23);          // INC HL.
    push_byte(code, 0x0B);          // DEC BC.
    push_byte(code, 0x78);          // LD A, B.
    push_byte(code, 0xB1);          // OR C.
    offset = 256 - static_cast<int>(code.size() - read_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, read_start.

    // Detiene la CPU.
    push_byte(code, 0x76);

    return code;
}

inline std::vector<uint8_t> generate_arithmetic_test(int iterations = 50000) {
    std::vector<uint8_t> code;

    // Carga en BC el número de iteraciones.
    push_byte(code, 0x01);
    push_word(code, static_cast<uint16_t>(iterations));

    size_t loop_start = code.size();

    push_byte(code, 0xC5); // Preserve BC, which is the loop counter.

    // Secuencia de operaciones aritméticas.
    push_bytes(code, {0x3E, 0x01}); // LD A, 0x01.
    for (int i = 0; i < 10; ++i) {
        push_byte(code, 0xC6); // ADD A, n.
        push_byte(code, static_cast<uint8_t>(i + 1));
        push_byte(code, 0x47); // LD B, A.
        push_byte(code, 0x4F); // LD C, A.
        push_byte(code, 0x80); // ADD A, B.
        push_byte(code, 0x81); // ADD A, C.
    }

    // Control del bucle.
    push_byte(code, 0xC1); // Restore the loop counter.
    push_byte(code, 0x0B); // DEC BC.
    push_byte(code, 0x78); // LD A, B.
    push_byte(code, 0xB1); // OR C.
    int offset = 256 - static_cast<int>(code.size() - loop_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, loop_start.

    push_byte(code, 0x76); // HALT.

    return code;
}

inline std::vector<uint8_t> generate_jump_test(int iterations = 10000) {
    std::vector<uint8_t> code;

    // Carga en BC el número de iteraciones, limitado a 16 bits (máximo 65535).
    iterations = std::min(iterations, 65535);
    push_byte(code, 0x01);
    push_word(code, static_cast<uint16_t>(iterations));

    size_t loop_start = code.size();

    // Crea varios destinos de salto.
    push_bytes(code, {0x3E, 0x00}); // LD A, 0.

    // Saltos condicionales.
    push_bytes(code, {0xA7});       // AND A.
    push_bytes(code, {0x28, 0x02}); // JR Z, +2.
    push_bytes(code, {0x3E, 0xFF}); // LD A, 0xFF.

    push_bytes(code, {0x3E, 0x01}); // LD A, 0x01.
    push_bytes(code, {0xFE, 0x01}); // CP 1.
    push_bytes(code, {0x20, 0x02}); // JR NZ, +2.
    push_bytes(code, {0x3E, 0x02}); // LD A, 0x02.

    // Salto incondicional.
    push_bytes(code, {0x18, 0x02}); // JR +2.
    push_bytes(code, {0x00, 0x00}); // NOP NOP (se omiten).

    // Control del bucle.
    push_byte(code, 0x0B); // DEC BC.
    push_byte(code, 0x78); // LD A, B.
    push_byte(code, 0xB1); // OR C.
    int offset = 256 - static_cast<int>(code.size() - loop_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, loop_start.

    push_byte(code, 0x76); // HALT.

    return code;
}
