// Suite de benchmarks de rendimiento del Z80.
// Pruebas C++ integradas con CMake/CTest.

#include "benchmark_shared.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

// --- Funciones auxiliares para generar programas de prueba ---

// Añade un byte al programa.
void push_byte(std::vector<uint8_t>& code, uint8_t byte) {
    code.push_back(byte);
}

// Añade varios bytes al programa.
void push_bytes(std::vector<uint8_t>& code, std::initializer_list<uint8_t> bytes) {
    code.insert(code.end(), bytes);
}

// Añade una palabra de 16 bits en orden little-endian.
void push_word(std::vector<uint8_t>& code, uint16_t word) {
    code.push_back(word & 0xFF);
    code.push_back((word >> 8) & 0xFF);
}

std::vector<uint8_t> generate_instruction_mix_test(int iterations = 10000) {
    std::vector<uint8_t> code;

    // Carga en BC el número de iteraciones.
    push_byte(code, 0x01); // LD BC,nn.
    push_word(code, static_cast<uint16_t>(iterations));

    size_t loop_start = code.size();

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
    push_byte(code, 0x0B); // DEC BC.
    push_byte(code, 0x78); // LD A, B.
    push_byte(code, 0xB1); // OR C.
    int offset = 256 - static_cast<int>(code.size() - loop_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, loop_start.

    // Detiene la CPU.
    push_byte(code, 0x76);

    return code;
}

std::vector<uint8_t> generate_memory_intensive_test(int size = 1000) {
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

std::vector<uint8_t> generate_arithmetic_test(int iterations = 50000) {
    std::vector<uint8_t> code;

    // Carga en BC el número de iteraciones.
    push_byte(code, 0x01);
    push_word(code, static_cast<uint16_t>(iterations));

    size_t loop_start = code.size();

    // Secuencia de operaciones aritméticas.
    push_bytes(code, {0x3E, 0x01}); // LD A, 1.
    for (int i = 0; i < 10; ++i) {
        push_byte(code, 0xC6); // ADD A, n.
        push_byte(code, static_cast<uint8_t>(i + 1));
        push_byte(code, 0x47); // LD B, A.
        push_byte(code, 0x4F); // LD C, A.
        push_byte(code, 0x80); // ADD A, B.
        push_byte(code, 0x81); // ADD A, C.
    }

    // Control del bucle.
    push_byte(code, 0x0B); // DEC BC.
    push_byte(code, 0x78); // LD A, B.
    push_byte(code, 0xB1); // OR C.
    int offset = 256 - static_cast<int>(code.size() - loop_start + 2);
    push_bytes(code, {0x20, static_cast<uint8_t>(offset & 0xFF)}); // JR NZ, loop_start.

    push_byte(code, 0x76); // HALT.

    return code;
}

std::vector<uint8_t> generate_jump_test(int iterations = 10000) {
    std::vector<uint8_t> code;

    // Carga en BC el número de iteraciones, limitado a 16 bits (máximo 65535).
    iterations = std::min(iterations, 65535);
    push_byte(code, 0x01);
    push_word(code, static_cast<uint16_t>(iterations));

    size_t loop_start = code.size();

    // Crea varios destinos de salto.
    push_bytes(code, {0x3E, 0x00}); // LD A, 0.

    // Saltos condicionales.
    push_byte(code, 0xA7);          // AND A.
    push_bytes(code, {0x28, 0x02}); // JR Z, +2.
    push_bytes(code, {0x3E, 0xFF}); // LD A, 0xFF.

    push_bytes(code, {0x3E, 0x01}); // LD A, 1.
    push_bytes(code, {0xFE, 0x01}); // CP 1.
    push_bytes(code, {0x20, 0x02}); // JR NZ, +2.
    push_bytes(code, {0x3E, 0x02}); // LD A, 2.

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
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
