#include "z80_test_support.h"

namespace {

using z80_test_support::expect;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

// En un Z80 NMOS, P/V queda a cero si se acepta INT al terminar LD A,I/R.
// Esta prueba configura la instrucción y la INT antes de ejecutar; así verifica
// tanto que el procesador acepta la interrupción como el valor final de P/V.
int testLdAWithAcceptedInterrupt(uint8_t opcode, const char* instruction) {
    TestBus sim;
    // ED 57 es LD A,I y ED 5F es LD A,R; opcode selecciona cuál de las dos
    // instrucciones queda después del prefijo ED en memoria.
    sim.ram[0x0100] = 0xed;
    sim.ram[0x0101] = opcode;
    sim.cpu.setRegPC(0x0100);
    sim.cpu.setRegSP(0x9000);

    // IM 1 fija el vector de servicio en 0038h. Se habilitan IFF1 e IFF2 y se
    // activa INT antes de ejecutar, para que la solicitud pueda aceptarse al
    // completar la instrucción. I se fija explícitamente para LD A,I; en el
    // caso LD A,R, el valor de R parte del estado conocido tras cpu.reset().
    sim.cpu.setIM(Z80<TestBus>::IntMode::IM1);
    sim.cpu.setIFF1(true);
    sim.cpu.setIFF2(true);
    sim.cpu.setRegI(0x20);
    sim.intActive = true;

    sim.cpu.execute();

    // Llegar a 0038h con IFF1 borrado confirma que INT fue aceptada; la segunda
    // comprobación cubre el efecto NMOS específico sobre P/V al aceptar INT en
    // la misma instrucción LD A,I o LD A,R.
    const bool intWasAccepted = sim.cpu.getRegPC() == 0x0038 && !sim.cpu.isIFF1();
    TestResults results;
    expect(results, intWasAccepted, std::string(instruction) + " accepts the pending IM 1 interrupt");
    expect(results, !sim.cpu.isParOverFlag(),
           std::string(instruction) + " clears P/V when the same instruction accepts INT (NMOS behavior)");
    return z80_test_support::reportResults(std::string(instruction) + " interrupt P/V behavior test", results);
}

// Una INT activa no basta para aplicar la particularidad NMOS: IFF1 también
// debe permitir que el procesador acepte la solicitud al terminar la instrucción.
int testLdAWithUnacceptedInterrupt(uint8_t opcode, const char* instruction) {
    TestBus sim;
    sim.ram[0x0100] = 0xed;
    sim.ram[0x0101] = opcode;
    sim.cpu.setRegPC(0x0100);
    sim.cpu.setRegSP(0x9000);
    sim.cpu.setIM(Z80<TestBus>::IntMode::IM1);
    sim.cpu.setIFF1(false);
    sim.cpu.setIFF2(true);
    sim.cpu.setRegI(0x20);
    sim.intActive = true;

    sim.cpu.execute();

    TestResults results;
    expect(results, sim.cpu.getRegPC() == 0x0102 && sim.cpu.getRegSP() == 0x9000,
           std::string(instruction) + " does not accept INT while IFF1 is clear");
    expect(results, sim.cpu.isParOverFlag(),
           std::string(instruction) + " retains P/V from IFF2 when INT is not accepted");
    return z80_test_support::reportResults(std::string(instruction) + " unaccepted INT P/V control test", results);
}

} // namespace

int main() {
    try {
        // Se prueban las dos instrucciones que cargan A desde I y R porque ambas
        // tienen la particularidad NMOS de P/V durante la aceptación de INT.
        int failures = testLdAWithAcceptedInterrupt(0x57, "LD A,I");
        failures += testLdAWithAcceptedInterrupt(0x5f, "LD A,R");
        failures += testLdAWithUnacceptedInterrupt(0x57, "LD A,I");
        failures += testLdAWithUnacceptedInterrupt(0x5f, "LD A,R");
        return failures == 0 ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}