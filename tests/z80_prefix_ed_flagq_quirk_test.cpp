// Pruebas de los prefijos DD/FD: encadenado, ED final y reinicio de lastFlagQ.
// Comportamiento esperado (igual que en hardware real):
//   * Encadenado: cada prefijo DD/FD seguidos sobrescribe el registro índice
//     activo; sólo el ÚLTIMO prefijo de la cadena selecciona IX o IY para la
//     instrucción final. Las cadenas largas (100+ bytes) no deben desbordar
//     la pila ni colgar: el núcleo cede la ejecución y se reanuda.
//   * ED final: un ED detrás de DD/FD cancela el prefijo de índice y la
//     instrucción EDxx se ejecuta normalmente con HL; no se consume un byte
//     de más y IX/IY quedan intactos.
//   * lastFlagQ: entrar en DD/FD reinicia el estado interno Q porque cada
//     prefijo es su propio ciclo M1 que no toca flags. Tras `INC B`, un
//     SCF/CCF desnudo calcula los bits 3/5 de F desde A (Q=1), mientras que
//     `DD 37`/`DD 3F` y la línea base con NOP deben usar el camino Q=0.
// Las pruebas fallan si el núcleo envenena el registro índice, trata el ED
// final como inválida o no reinicia lastFlagQ al entrar en el prefijo.

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include "z80_test_support.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using z80_test_support::expect;
using z80_test_support::expectEqual;
using z80_test_support::TestBus;
using z80_test_support::TestResults;

// Límite de ejecuciones por prueba: una cadena de prefijos mal manejada que
// no termina debe fallar de forma controlada en vez de colgar CTest.
constexpr uint32_t maxExecuteCalls = 10000;

// Ejecuta instrucciones hasta agotar el programa (PC pasa el último byte).
// execute() puede ceder (return temprano guardando pendingPrefix) al
// encontrar un prefijo DD/FD encadenado; el bucle reanuda llamando a
// execute() mientras isPrefixPending() sea cierto. El tope de iteraciones
// detecta bucles sin fin en vez de colgar CTest.
void runProgramToCompletion(TestBus& sim, size_t programLength, const std::string& description) {
    for (uint32_t call = 0; call < maxExecuteCalls; ++call) {
        sim.cpu.execute();
        if (!sim.cpu.isPrefixPending() && sim.cpu.getRegPC() >= programLength) {
            return;
        }
    }
    throw std::runtime_error("programa sin terminar tras " + std::to_string(maxExecuteCalls)
                             + " ejecuciones: " + description);
}

// Carga un programa en la dirección 0 de un bus recién construido (y con la
// CPU reiniciada). TestBus no es copiable, así que se rellena por referencia.
void loadProgram(TestBus& sim, const std::vector<uint8_t>& program) {
    if (program.size() > sim.ram.size()) {
        throw std::runtime_error("programa demasiado largo");
    }
    for (size_t i = 0; i < program.size(); ++i) {
        sim.ram[i] = program[i];
    }
}

// Cadena larga de DD seguida de LD IX,1234h: el último prefijo debe ganar y
// la instrucción ejecutarse con IX. HL no debe tocarse y el programa debe
// terminar sin desbordar la pila ni colgar.
void testLongChainLastPrefixWins(TestResults& results) {
    std::vector<uint8_t> program(200, 0xDD);
    program.push_back(0x21); // LD IX,nn
    program.push_back(0x34);
    program.push_back(0x12);

    std::cout << "Testing: 200 chained DD prefixes then LD IX,1234h" << std::endl;
    TestBus sim;
    loadProgram(sim, program);
    runProgramToCompletion(sim, program.size(), "200 x DD + LD IX,1234h");

    expectEqual(results, sim.cpu.getRegIX(), 0x1234u, "200 x DD chain -> IX loaded");
    expectEqual(results, sim.cpu.getRegIY(), 0xFFFFu, "200 x DD chain -> IY untouched");
    expectEqual(results, sim.cpu.getRegHL(), 0xFFFFu, "200 x DD chain -> HL untouched");
    expectEqual(results, sim.cpu.getRegPC(), 203u, "200 x DD chain -> PC advanced past the program");
    std::cout << std::endl;
}

// DD FD / FD DD / DD FD DD: sólo cuenta el último prefijo de la cadena.
void testMixedChainLastPrefixWins(TestResults& results) {
    struct Case {
        std::vector<uint8_t> program;
        uint16_t expectedIX;
        uint16_t expectedIY;
        const char* description;
    };

    const std::array<Case, 3> cases{
        {
            {{0xDD, 0xFD, 0x21, 0x34, 0x12}, 0xFFFF, 0x1234, "DD FD LD IX,1234h -> IY used (FD is last)"},
            {{0xFD, 0xDD, 0x21, 0x34, 0x12}, 0x1234, 0xFFFF, "FD DD LD IX,1234h -> IX used (DD is last)"},
            {{0xDD, 0xFD, 0xDD, 0x21, 0x34, 0x12}, 0x1234, 0xFFFF, "DD FD DD LD IX,1234h -> IX used (last is DD)"},
        },
    };

    std::cout << "Testing: mixed DD/FD chains, last prefix wins" << std::endl;
    for (const auto& testCase : cases) {
        TestBus sim;
        loadProgram(sim, testCase.program);
        runProgramToCompletion(sim, testCase.program.size(), testCase.description);

        expectEqual(results, sim.cpu.getRegIX(), testCase.expectedIX, std::string(testCase.description) + " -> IX");
        expectEqual(results, sim.cpu.getRegIY(), testCase.expectedIY, std::string(testCase.description) + " -> IY");
        expectEqual(results, sim.cpu.getRegPC(), testCase.program.size(), std::string(testCase.description) + " -> PC");
    }
    std::cout << std::endl;
}

// Cargas observables: el registro índice activo se usa de verdad para
// calcular la dirección de las cargas/almacenamientos indexados, y LD IX,(nn)
// tras una cadena deja el valor leído de la memoria apuntada por nn.
void testIndexedAccessUsesActiveLatch(TestResults& results) {
    std::cout << "Testing: indexed accesses use the last-prefixed index register" << std::endl;

    // (a) LD IY,2000h y después DD FD 46 05 (LD B,(IY+5)): la carga debe
    //     venir de IY, no de IX.
    {
        const std::vector<uint8_t> program{
            0xFD, 0xFD, 0x21, 0x00, 0x20, // LD IY,2000h
            0xDD, 0xFD, 0x46, 0x05,
        }; // LD B,(IY+05h)
        TestBus sim;
        loadProgram(sim, program);
        sim.ram[0x2005] = 0x77;
        runProgramToCompletion(sim, program.size(), "LD B,(IY+5) via DD FD");

        expectEqual(results, sim.cpu.getRegB(), 0x77u, "DD FD LD B,(IY+5) -> B loaded through IY");
        expectEqual(results, sim.cpu.getRegIX(), 0xFFFFu, "DD FD LD B,(IY+5) -> IX untouched");
        expectEqual(results, sim.cpu.getRegIY(), 0x2000u, "DD FD LD B,(IY+5) -> IY kept");
    }

    // (b) Lo mismo al revés: FD DD 46 05 (LD B,(IX+5)) debe leer de IX. Se
    //     fija IX=3000h con una centinela distinta de la de IY para probar
    //     que no se usa el registro equivocado.
    {
        const std::vector<uint8_t> program{
            0xFD, 0xFD, 0x21, 0x00, 0x20, // LD IY,2000h
            0xFD, 0xDD, 0x46, 0x05,
        }; // LD B,(IX+05h)
        TestBus sim;
        loadProgram(sim, program);
        sim.cpu.setRegIX(0x3000);
        sim.ram[0x2005] = 0x77; // valor que NO debe usarse
        sim.ram[0x3005] = 0x99;
        runProgramToCompletion(sim, program.size(), "LD B,(IX+5) via FD DD");

        expectEqual(results, sim.cpu.getRegB(), 0x99u, "FD DD LD B,(IX+5) -> B loaded through IX");
        expectEqual(results, sim.cpu.getRegIY(), 0x2000u, "FD DD LD B,(IX+5) -> IY untouched");
    }

    // (c) Cadena de DD seguida de DD 2A 34 12 (LD IX,(1234h)): IX recibe el
    //     valor de la memoria en 1234h y HL/ su centinela no se tocan.
    {
        const std::vector<uint8_t> program{
            0xDD, 0xDD, 0xDD, 0xDD, 0xDD, // cadena de DD
            0xDD, 0x2A, 0x34, 0x12,
        }; // LD IX,(1234h)
        TestBus sim;
        loadProgram(sim, program);
        sim.cpu.setRegHL(0x4000);
        sim.ram[0x1234] = 0x34;
        sim.ram[0x1235] = 0x12;
        sim.ram[0x4000] = 0xEE; // centinela HL: ninguna instrucción la toca
        runProgramToCompletion(sim, program.size(), "DD chain + LD IX,(1234h)");

        expectEqual(results, sim.cpu.getRegIX(), 0x1234u, "DD chain LD IX,(1234h) -> IX loaded from nn");
        expectEqual(results, sim.cpu.getRegHL(), 0x4000u, "DD chain LD IX,(1234h) -> HL untouched");
        expectEqual(results, sim.ram[0x4000], 0xEEu, "DD chain LD IX,(1234h) -> HL sentinel memory intact");
    }
    std::cout << std::endl;
}

// DD/FD + ED: el ED cancela el prefijo y la instrucción EDxx se ejecuta con
// HL. BC debe cargarse desde nn, IX/IY quedar intactos y la instrucción
// centinela siguiente debe ejecutarse alineada (sin bytes consumidos de más).
void testTrailingEdCancelsIndexPrefix(TestResults& results) {
    std::cout << "Testing: trailing ED after DD/FD executes HL-based ED instruction" << std::endl;

    // (a) DD ED 4B 34 12 + centinela INC A.
    {
        TestBus sim;
        loadProgram(sim, {
                             0xDD,
                             0xED,
                             0x4B,
                             0x34,
                             0x12, // LD BC,(1234h)
                             0x3C,
                         }); // INC A (centinela)
        sim.ram[0x1234] = 0x78;
        sim.ram[0x1235] = 0x56;
        sim.cpu.setRegA(0x41);

        runProgramToCompletion(sim, 5, "DD ED 4B nn");
        expectEqual(results, sim.cpu.getRegBC(), 0x5678u, "DD ED 4B nn -> BC loaded (HL-based ED op)");
        expectEqual(results, sim.cpu.getRegIX(), 0xFFFFu, "DD ED 4B nn -> IX untouched");
        expectEqual(results, sim.cpu.getRegIY(), 0xFFFFu, "DD ED 4B nn -> IY untouched");
        expectEqual(results, sim.cpu.getRegPC(), 5u, "DD ED 4B nn -> PC advanced exactly 5 bytes");

        sim.cpu.execute();
        expectEqual(results, sim.cpu.getRegA(), 0x42u, "DD ED 4B nn -> sentinel INC A executes (alignment intact)");
    }

    // (b) FD ED 4B 34 12: igual con IY.
    {
        TestBus sim;
        loadProgram(sim, {0xFD, 0xED, 0x4B, 0x34, 0x12});
        sim.ram[0x1234] = 0x78;
        sim.ram[0x1235] = 0x56;

        runProgramToCompletion(sim, 5, "FD ED 4B nn");
        expectEqual(results, sim.cpu.getRegBC(), 0x5678u, "FD ED 4B nn -> BC loaded (HL-based ED op)");
        expectEqual(results, sim.cpu.getRegIX(), 0xFFFFu, "FD ED 4B nn -> IX untouched");
        expectEqual(results, sim.cpu.getRegIY(), 0xFFFFu, "FD ED 4B nn -> IY untouched");
        expectEqual(results, sim.cpu.getRegPC(), 5u, "FD ED 4B nn -> PC advanced exactly 5 bytes");
    }

    // (c) Cadena DD DD seguida de ED: el ED sigue ejecutándose con HL.
    {
        TestBus sim;
        loadProgram(sim, {0xDD, 0xDD, 0xED, 0x4B, 0x34, 0x12});
        sim.ram[0x1234] = 0x78;
        sim.ram[0x1235] = 0x56;

        runProgramToCompletion(sim, 6, "DD DD ED 4B nn");
        expectEqual(results, sim.cpu.getRegBC(), 0x5678u, "DD DD ED 4B nn -> BC loaded");
        expectEqual(results, sim.cpu.getRegIX(), 0xFFFFu, "DD DD ED 4B nn -> IX untouched");
        expectEqual(results, sim.cpu.getRegIY(), 0xFFFFu, "DD DD ED 4B nn -> IY untouched");
        expectEqual(results, sim.cpu.getRegPC(), 6u, "DD DD ED 4B nn -> PC advanced exactly 6 bytes");
    }

    // (d) DD ED 43 34 12 (LD (nn),BC): la escritura va a 1234h.
    {
        TestBus sim;
        loadProgram(sim, {0xDD, 0xED, 0x43, 0x34, 0x12});
        sim.cpu.setRegBC(0xABCD);

        runProgramToCompletion(sim, 5, "DD ED 43 nn");
        expectEqual(results, sim.ram[0x1234], 0xCDu, "DD ED 43 nn -> C written to nn");
        expectEqual(results, sim.ram[0x1235], 0xABu, "DD ED 43 nn -> B written to nn+1");
        expectEqual(results, sim.cpu.getRegIX(), 0xFFFFu, "DD ED 43 nn -> IX untouched");
        expectEqual(results, sim.cpu.getRegPC(), 5u, "DD ED 43 nn -> PC advanced exactly 5 bytes");
    }
    std::cout << std::endl;
}

// Ejecuta la secuencia INC B; <resto> en una CPU nueva con A=00h y B=27h y
// devuelve F resultante. INC B deja bits 3/5 de F a 1 y flagQ activo.
uint8_t runIncBThen(const std::vector<uint8_t>& rest) {
    TestBus sim;
    loadProgram(sim, rest);
    sim.cpu.setRegA(0x00);
    sim.cpu.setRegB(0x27);

    sim.cpu.execute(); // INC B
    runProgramToCompletion(sim, rest.size(), "INC B + SCF/CCF variant");
    return sim.cpu.getFlags();
}

// SCF (0x37) tras un prefijo DD/FD: entrar en el prefijo reinicia lastFlagQ,
// de modo que los bits 3/5 se calculan por el camino Q=0 (F previo | A) en
// vez del camino Q=1 (sólo A) del SCF desnudo.
void testScfResetsLastFlagQOnPrefix(TestResults& results) {
    std::cout << "Testing: SCF after DD/FD prefix uses the Q=0 flag path (lastFlagQ reset)" << std::endl;

    const uint8_t flagsBare = runIncBThen({0x04, 0x37});             // INC B; SCF
    const uint8_t flagsDD = runIncBThen({0x04, 0xDD, 0x37});         // INC B; DD SCF
    const uint8_t flagsNop = runIncBThen({0x04, 0x00, 0x37});        // INC B; NOP; SCF
    const uint8_t flagsFD = runIncBThen({0x04, 0xFD, 0x37});         // INC B; FD SCF
    const uint8_t flagsDDDD = runIncBThen({0x04, 0xDD, 0xDD, 0x37}); // INC B; DD DD SCF

    // Camino Q=1 (SCF desnudo tras instrucción que escribió flags): bits
    // 3/5 = A[3:5] = 00. Caminos Q=0 (prefijo o NOP previo): bits 3/5 = 11.
    expectEqual(results, flagsBare & 0x28, 0x00u, "INC B; SCF -> F bits 3/5 from A (Q=1 path)");
    expectEqual(results, flagsDD & 0x28, 0x28u, "INC B; DD SCF -> F bits 3/5 Q=0 path");
    expectEqual(results, flagsNop & 0x28, 0x28u, "INC B; NOP; SCF -> F bits 3/5 Q=0 path");
    expectEqual(results, flagsFD & 0x28, 0x28u, "INC B; FD SCF -> F bits 3/5 Q=0 path");
    expectEqual(results, flagsDDDD & 0x28, 0x28u, "INC B; DD DD SCF -> F bits 3/5 Q=0 path");

    expect(results, flagsDD == flagsNop, "DD SCF result equals NOP-baseline SCF result");
    expect(results, flagsFD == flagsNop, "FD SCF result equals NOP-baseline SCF result");
    expect(results, flagsDDDD == flagsNop, "chained DD DD SCF result equals NOP-baseline SCF result");
    expect(results, flagsDD != flagsBare, "DD SCF differs from bare SCF (prefix resets Q)");
    expect(results, (flagsBare & 0x01) != 0 && (flagsDD & 0x01) != 0, "SCF sets carry in both paths");
    std::cout << std::endl;
}

// CCF (0x3F): misma regla de Q que SCF. Tras INC B (carry=1 de F=FDh del
// reset), el CCF desnudo deja bits 3/5 = A[3:5] = 00 mientras que el camino
// Q=0 (prefijo o NOP previo) los deja a 11.
void testCcfResetsLastFlagQOnPrefix(TestResults& results) {
    std::cout << "Testing: CCF after DD/FD prefix uses the Q=0 flag path (lastFlagQ reset)" << std::endl;

    const uint8_t flagsBare = runIncBThen({0x04, 0x3F});      // INC B; CCF
    const uint8_t flagsDD = runIncBThen({0x04, 0xDD, 0x3F});  // INC B; DD CCF
    const uint8_t flagsNop = runIncBThen({0x04, 0x00, 0x3F}); // INC B; NOP; CCF
    const uint8_t flagsFD = runIncBThen({0x04, 0xFD, 0x3F});  // INC B; FD CCF

    expectEqual(results, flagsBare & 0x28, 0x00u, "INC B; CCF -> F bits 3/5 from A (Q=1 path)");
    expectEqual(results, flagsDD & 0x28, 0x28u, "INC B; DD CCF -> F bits 3/5 Q=0 path");
    expectEqual(results, flagsNop & 0x28, 0x28u, "INC B; NOP; CCF -> F bits 3/5 Q=0 path");
    expectEqual(results, flagsFD & 0x28, 0x28u, "INC B; FD CCF -> F bits 3/5 Q=0 path");

    expect(results, flagsDD == flagsNop, "DD CCF result equals NOP-baseline CCF result");
    expect(results, flagsFD == flagsNop, "FD CCF result equals NOP-baseline CCF result");
    expect(results, flagsDD != flagsBare, "DD CCF differs from bare CCF (prefix resets Q)");
    expect(results, (flagsBare & 0x01) == 0 && (flagsDD & 0x01) == 0, "CCF toggles carry in both paths");
    std::cout << std::endl;
}

} // namespace

int main() {
    TestResults results;
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Z80 DD/ED/FD prefix quirk test suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        testLongChainLastPrefixWins(results);
        testMixedChainLastPrefixWins(results);
        testIndexedAccessUsesActiveLatch(results);
        testTrailingEdCancelsIndexPrefix(results);
        testScfResetsLastFlagQOnPrefix(results);
        testCcfResetsLastFlagQOnPrefix(results);

        return z80_test_support::reportResults("DD/ED/FD prefix quirk tests", results);
    } catch (const std::exception& exception) {
        std::cerr << "Exception: " << exception.what() << std::endl;
        return 1;
    }
}