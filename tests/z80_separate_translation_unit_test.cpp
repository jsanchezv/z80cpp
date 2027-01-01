// Prueba de regresión de integración entre unidades de traducción (README:
// "Usage / Integration -> Integration contract" y "Portability"). Ejecuta el
// programa de prueba a través de Z80<SeparateTranslationUnitMachine> instanciado
// explícitamente en z80_separate_translation_unit_instantiate.cpp, con los cuerpos de los
// métodos *Impl de la máquina en otra unidad y sin LTO.
//
// Si se reintroduce el inline forzado (__attribute__((always_inline)) /
// __forceinline) en las llamadas del bus, o el núcleo vuelve a exigir que la
// máquina esté completa y conceda acceso friend en el punto de
// instanciación, la compilación o el enlazado de esta prueba falla.

#include "z80_separate_translation_unit_machine.h"

#include "z80_test_support.h"

namespace {

using z80_test_support::expect;
using z80_test_support::expectEqual;
using z80_test_support::TestResults;

int testExplicitInstantiationAcrossTranslationUnits() {
    SeparateTranslationUnitMachine machine;

    // Toda la ejecución ocurre en la unidad de instanciación explícita.
    runSeparateTranslationUnitProgram(machine);

    TestResults results;
    expectEqual(results, machine.cpu.getRegA(), 0x00, "countdown loop ends with A=0");
    expect(results, machine.cpu.isZeroFlag(), "DEC A sets the zero flag on the last iteration");
    expect(results, machine.cpu.isHalted(), "CPU is halted after HALT");
    return z80_test_support::reportResults("Separate-TU explicit instantiation test", results);
}

} // namespace

int main() {
    try {
        return testExplicitInstantiationAcrossTranslationUnits();
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}