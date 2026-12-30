#include "z80_test_support.h"

namespace {

using z80_test_support::expect;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

// Comprueba que SCF conserva los bits no documentados 3 y 5 de F cuando la
// instrucción anterior no modificó los flags. El estado inicial A=00h y F=28h
// hace que ambos bits estén activos; NOP debe dejarlos intactos antes de SCF.
int testScfPreservesUndocumentedFlags() {
    TestBus sim;
    sim.ram[0x0000] = 0x00; // NOP no altera los flags.
    sim.ram[0x0001] = 0x37;
    sim.cpu.setRegA(0x00);
    sim.cpu.setFlags(0x28);

    // Ejecuta primero NOP para comprobar que el historial de modificación de
    // flags no se inventa, y después SCF, que debe preservar F[3] y F[5].
    sim.cpu.execute();
    sim.cpu.execute();

    TestResults results;
    expect(results, sim.cpu.isBit3Flag() && sim.cpu.isBit5Flag(), "SCF preserves F bits 3 and 5 after NOP");
    return z80_test_support::reportResults("SCF undocumented-flag preservation test", results);
}

// Comprueba el mismo comportamiento para CCF: sus cambios en carry no deben
// borrar los bits 3 y 5 que dejó una instrucción previa que no tocó F.
int testCcfPreservesUndocumentedFlags() {
    TestBus sim;
    sim.ram[0x0000] = 0x00; // NOP no altera los flags.
    sim.ram[0x0001] = 0x3f;
    sim.cpu.setRegA(0x00);
    sim.cpu.setFlags(0x28);

    // La primera ejecución deja el valor de F sin cambios; la segunda prueba
    // si CCF mantiene los dos bits no documentados que estaban activos.
    sim.cpu.execute();
    sim.cpu.execute();

    TestResults results;
    expect(results, sim.cpu.isBit3Flag() && sim.cpu.isBit5Flag(), "CCF preserves F bits 3 and 5 after NOP");
    return z80_test_support::reportResults("CCF undocumented-flag preservation test", results);
}

// Comprueba que una instrucción que sí escribe flags deja Q activo: INC B
// genera bits 3 y 5 distintos de A, y SCF/CCF deben calcularlos desde A.
int testCarryInstructionUsesPriorFlagWrite(uint8_t opcode, const char* instruction) {
    TestBus sim;
    sim.ram[0x0000] = 0x04; // INC B -> B=28h y F[5:3]=101b.
    sim.ram[0x0001] = opcode;
    sim.cpu.setRegA(0x00);
    sim.cpu.setRegB(0x27);

    sim.cpu.execute();
    sim.cpu.execute();

    TestResults results;
    expect(results, !sim.cpu.isBit3Flag() && !sim.cpu.isBit5Flag(),
           std::string(instruction) + " uses flags from the preceding flag-writing instruction");
    return z80_test_support::reportResults(std::string(instruction) + " flag-Q behavior test", results);
}

} // namespace

int main() {
    try {
        // Se informa cada instrucción por separado para identificar cuál de las
        // dos operaciones de carry pierde los bits no documentados.
        int failures = testScfPreservesUndocumentedFlags();
        failures += testCcfPreservesUndocumentedFlags();
        failures += testCarryInstructionUsesPriorFlagWrite(0x37, "SCF");
        failures += testCarryInstructionUsesPriorFlagWrite(0x3f, "CCF");
        return failures == 0 ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}