// Unidad de traducción dedicada a la instanciación explícita del núcleo para
// la máquina de prueba. Aquí solo se ven las declaraciones de los métodos
// *Impl de SeparateTranslationUnitMachine (los cuerpos viven en
// z80_separate_translation_unit_machine.cpp), que es el patrón de integración descrito en
// el README: instanciar Z80<Machine> sin las definiciones de memoria/E/S de
// la máquina visibles en el punto de instanciación.
//
// La prueba enlaza sin LTO a propósito (INTERPROCEDURAL_OPTIMIZATION FALSE
// en tests/CMakeLists.txt): el fallo que se protege —llamadas del bus con
// __attribute__((always_inline)) / __forceinline— solo se manifiesta cuando
// el enlazador no puede fusionar los cuerpos a través de las unidades.

#include "z80_separate_translation_unit_machine.h"

template class Z80<SeparateTranslationUnitMachine>;

void runSeparateTranslationUnitProgram(SeparateTranslationUnitMachine& machine) {
    // Programa de cuenta atrás:
    //   0x0000: 3E 05    LD A,05h
    //   0x0002: 3D       loop: DEC A
    //   0x0003: 20 FD    JR NZ,loop
    //   0x0005: 76       HALT
    machine.ram[0x0000] = 0x3e;
    machine.ram[0x0001] = 0x05;
    machine.ram[0x0002] = 0x3d;
    machine.ram[0x0003] = 0x20;
    machine.ram[0x0004] = 0xfd;
    machine.ram[0x0005] = 0x76;

    // 12 instrucciones: LD A + 5 x (DEC A + JR NZ) + HALT.
    for (int i = 0; i < 12; ++i) {
        machine.cpu.execute();
    }
}