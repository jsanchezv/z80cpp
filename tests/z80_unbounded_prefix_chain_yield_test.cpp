#include "z80_test_support.h"

namespace {

using z80_test_support::expect;
using z80_test_support::PrefixFetchLimit;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

// Una RAM llena de DD no contiene el opcode final que completaría una
// instrucción indexada. La prueba comprueba que execute() devuelve el control
// con el prefijo pendiente, y que puede reanudar la misma instrucción después.
int testExecutionYieldsOnUnboundedPrefixChain() {
    // El callback del bus lanza PrefixFetchLimit en esta obtención si execute()
    // no cede antes; el umbral limita el tiempo y evita bloquear la suite.
    constexpr uint32_t maxOpcodeFetchesPerExecute = 32;
    TestBus sim;
    sim.ram.fill(0xdd);
    sim.opcodeFetchLimit = maxOpcodeFetchesPerExecute;
    sim.cpu.setRegSP(0x9000);
    sim.cpu.setIM(Z80<TestBus>::IntMode::IM1);
    sim.cpu.setIFF1(true);
    sim.cpu.setIFF2(true);
    sim.intActive = true;

    // No se introduce un terminador antes de la primera llamada: una devolución
    // normal con menos de 32 lecturas demuestra que el núcleo cedió durante la cadena.
    bool yielded = false;
    bool executionBudgetExceeded = false;
    try {
        sim.cpu.execute();
        yielded = true;
    } catch (const PrefixFetchLimit&) {
        // Si se alcanza el límite, execute() no cedió el control a tiempo.
        executionBudgetExceeded = true;
    }

    TestResults results;
    // Además de no alcanzar el límite, se exige conservar el prefijo pendiente
    // y no aceptar INT en mitad de la instrucción incompleta.
    const bool yieldedBeforeLimit =
        yielded && !executionBudgetExceeded && sim.opcodeFetches > 0 && sim.opcodeFetches < maxOpcodeFetchesPerExecute;
    expect(results, yieldedBeforeLimit, "Execution yields before reaching the opcode fetch limit");
    expect(results, sim.cpu.isPrefixPending(), "The unfinished DD-prefixed instruction remains pending");
    expect(results, sim.cpu.getRegPC() == sim.opcodeFetches, "PC advances for each fetched prefix byte");
    expect(results, sim.cpu.isIFF1() && sim.cpu.getRegSP() == 0x9000, "INT is deferred while the prefix is pending");

    if (!yielded || !sim.cpu.isPrefixPending()) {
        return z80_test_support::reportResults("Unbounded DD prefix-chain yield test", results);
    }

    // La siguiente ejecución continúa desde el prefijo guardado. Se cambia la
    // continuación de la RAM por FD LD IY,1234h para comprobar que el último
    // prefijo decide el registro de índice y que INT solo se acepta al acabar.
    const uint16_t continuationAddress = sim.cpu.getRegPC();
    sim.ram[continuationAddress] = 0xfd;
    sim.ram[static_cast<uint16_t>(continuationAddress + 1)] = 0x21;
    sim.ram[static_cast<uint16_t>(continuationAddress + 2)] = 0x34;
    sim.ram[static_cast<uint16_t>(continuationAddress + 3)] = 0x12;
    sim.opcodeFetchLimit = 0;
    sim.cpu.execute();

    expect(results, !sim.cpu.isPrefixPending(), "The prefix state clears when the instruction completes");
    expect(results, sim.cpu.getRegIY() == 0x1234, "The resumed instruction uses the last FD prefix");
    expect(results, sim.cpu.getRegPC() == 0x0038 && !sim.cpu.isIFF1(), "INT is accepted after instruction completion");
    const auto returnAddress = static_cast<uint16_t>(sim.ram[0x8ffe] | (sim.ram[0x8fff] << 8));
    expect(results, returnAddress == continuationAddress + 4, "INT stacks the PC after the completed instruction");
    return z80_test_support::reportResults("Unbounded DD prefix-chain yield test", results);
}

} // namespace

int main() {
    try {
        // El proceso devuelve un código distinto de cero cuando execute() no
        // respeta el presupuesto de obtenciones del caso sin terminador.
        return testExecutionYieldsOnUnboundedPrefixChain();
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}