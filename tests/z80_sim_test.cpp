#include "z80_sim_test.h"

#include <cassert>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <stdexcept>

Z80SimTest::Z80SimTest() : cpu(*this) {
}

Z80SimTest::~Z80SimTest() = default;

uint8_t Z80SimTest::fetchOpcodeImpl(uint16_t address) {
    // 3 ciclos para obtener el opcode de RAM y 1 ciclo de ejecución.
    tstates += 4;

#ifdef WITH_BREAKPOINT_SUPPORT
    return z80Ram.at(address);
#else
    uint8_t opcode = z80Ram.at(address);
    return (cpmMode && address == 0x0005 ? breakpoint(address, opcode) : opcode);
#endif
}

uint8_t Z80SimTest::peek8Impl(uint16_t address) {
    // 3 ciclos para leer un byte de RAM.
    tstates += 3;
    return z80Ram.at(address);
}

void Z80SimTest::poke8Impl(uint16_t address, uint8_t value) {
    // 3 ciclos para escribir un byte en RAM.
    tstates += 3;
    z80Ram.at(address) = value;
}

uint16_t Z80SimTest::peek16Impl(uint16_t address) {
    // El orden importa: primero se lee el byte bajo y luego el alto.
    uint8_t lsb = peek8Impl(address);
    uint8_t msb = peek8Impl(address + 1);
    return (msb << 8) | lsb;
}

void Z80SimTest::poke16Impl(uint16_t address, RegisterPair word) {
    // El orden importa: primero se escribe el byte bajo y luego el alto.
    poke8Impl(address, word.byte8.lo);
    poke8Impl(address + 1, word.byte8.hi);
}

uint8_t Z80SimTest::inPortImpl(uint16_t port) {
    // 4 ciclos para leer un byte del bus.
    tstates += 4;
    return z80Ports.at(port);
}

void Z80SimTest::outPortImpl(uint16_t port, uint8_t value) {
    // 4 ciclos para escribir un byte en el bus.
    tstates += 4;
    z80Ports.at(port) = value;
}

void Z80SimTest::addressOnBusImpl(uint16_t address, int32_t tstates) {
    // Añade los ciclos adicionales de algunas instrucciones.
    this->tstates += tstates;
}

void Z80SimTest::interruptHandlingTimeImpl(int32_t tstates) {
    this->tstates += tstates;
}

bool Z80SimTest::isActiveINTImpl() {
    // Este bus de prueba no solicita interrupciones INT.
    return false;
}

#ifdef WITH_EXEC_DONE
void Z80SimTest::execDoneImpl(void) {
}
#endif

#ifdef WITH_BREAKPOINT_SUPPORT
uint8_t Z80SimTest::breakpointImpl(uint16_t address, uint8_t opcode) {
    return breakpoint(address, opcode);
}
#endif

uint8_t Z80SimTest::breakpoint(uint16_t address, uint8_t opcode) {
    // Solo se procesan llamadas BDOS de CP/M cuando ese modo está activo.
    if (!cpmMode) {
        return opcode; // Los programas Z80 sin CP/M no usan puntos de interrupción.
    }

    switch (cpu.getRegC()) {
        case 0: // BDOS 0: reinicio del sistema.
        {
            std::cout << "Z80 reset after " << tstates << " t-states" << std::endl;
            finish = true;
            return opcode;
        }
        case 2: // BDOS 2: salida de un carácter por consola.
        {
            std::cout << static_cast<char>(cpu.getRegE());
            return opcode;
        }
        case 9: // BDOS 9: salida de una cadena terminada en "$".
        {
            handleStringOutput();
            return opcode;
        }
        default: {
            std::cout << "BDOS Call " << static_cast<unsigned int>(cpu.getRegC()) << std::endl;
            finish = true;
            std::cout << finish << std::endl;
        }
    }
    // Devuelve el opcode sin modificar antes de que llegue a decodeOpcode.
    return opcode;
}

void Z80SimTest::handleStringOutput() {
    uint16_t strAddr = cpu.getRegDE();
    std::string output;

    while (z80Ram.at(strAddr) != '$') {
        output += static_cast<char>(z80Ram.at(strAddr++));
    }

    auto current_time = std::chrono::high_resolution_clock::now();
    elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - opcode_start_time).count();
    /*
     * Busca "  OK\n" para añadir el tiempo de ejecución y "  ERROR" para marcar
     * como fallida cualquier comprobación que haya producido un error.
     */
    if (output.find("  OK\n") != std::string::npos) {
        std::ostringstream oss;
        oss << "Passed " << std::setw(6) << std::fixed << std::setprecision(3)
            << static_cast<float>(elapsed_ms) / 1000.0f << " sec" << std::endl;
        output.replace(output.find("OK\n"), 3, oss.str());
        total_ms += elapsed_ms;
        ++num_tests;
    } else if (output.find("  ERROR") != std::string::npos) {
        output.replace(output.find("ERROR"), 5, "Failed");
        ++failed;
    }
    std::cout << output << std::flush;
    opcode_start_time = current_time;
}

void Z80SimTest::runTest(std::ifstream& fileStream) {
    if (!fileStream.is_open()) {
        throw std::runtime_error("Unable to open required fixture: zexall.bin");
    }

    const std::streampos endPosition = fileStream.tellg();
    if (endPosition <= std::streampos(0)) {
        throw std::runtime_error("Required fixture zexall.bin is empty or unreadable");
    }
    const auto size = static_cast<std::streamsize>(endPosition);
    if (size > static_cast<std::streamsize>(z80Ram.size() - 0x100)) {
        throw std::runtime_error("Required fixture zexall.bin is too large for the CP/M memory image");
    }

    std::cout << "Test size: " << size << std::endl;
    fileStream.seekg(0, std::ios::beg);
    fileStream.read(reinterpret_cast<char*>(&z80Ram[0x100]), size);
    if (!fileStream) {
        throw std::runtime_error("Unable to read complete fixture zexall.bin");
    }
    fileStream.close();

#ifdef WITH_BREAKPOINT_SUPPORT
    cpu.clearBreakPoints();
    cpu.setBreakpointAddress(0x0005, true);
#endif

    cpu.reset();
    finish = false;

    z80Ram[0] = static_cast<uint8_t>(0xC3);
    z80Ram[1] = 0x00;
    z80Ram[2] = 0x01;                       // JP 0x100: área de programas CP/M.
    z80Ram[5] = static_cast<uint8_t>(0xC9); // RET desde la llamada BDOS.

    std::cout << "Running zexall..." << std::endl;
    std::cout.flush();
    start_time = opcode_start_time = std::chrono::high_resolution_clock::now();
    while (!finish) {
        cpu.execute();
    }
    auto end_time = std::chrono::high_resolution_clock::now();
    elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();

    std::cout << std::endl;
    std::cout << "Elapsed T-state count:  " << tstates << std::endl;
    std::cout << "Cumulative test time:  " << static_cast<float>(total_ms) / 1000.0f << " sec" << std::endl;
    if (num_tests == 0) {
        throw std::runtime_error("ZEXALL finished without producing any recognized test results");
    }
    std::cout << "Average time per test: " << static_cast<double>(total_ms) / static_cast<double>(num_tests) / 1000.0
              << " sec" << std::endl
              << std::endl;
    std::cout << "✓ Tests passed: " << num_tests - failed << std::endl;
    std::cout << "✗ Tests failed: " << failed << std::endl;
    std::cout << "Total elapsed time:     " << static_cast<float>(elapsed_ms) / 1000.0f << " sec" << std::endl;
    std::cout.flush();
    if (failed > 0) {
        throw std::runtime_error("Test failed");
    }
}

int main() {
    try {
        Z80SimTest sim;

        std::ifstream zexall("zexall.bin", std::ios::in | std::ios::binary | std::ios::ate);
        sim.runTest(zexall);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        return 1;
    }
}
