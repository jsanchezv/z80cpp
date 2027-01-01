// Máquina usada por la prueba de regresión entre unidades de traducción
// (README: "Usage / Integration -> Integration contract"). Dos detalles son
// deliberados y forman el contrato que esta prueba protege:
//
//   * Los métodos *Impl están declarados aquí pero se definen en
//     z80_separate_translation_unit_machine.cpp: la instanciación de Z80<SeparateTranslationUnitMachine>
//     (en z80_separate_translation_unit_instantiate.cpp) solo ve estas declaraciones. Ese
//     es exactamente el patrón de integración que se rompía cuando el núcleo
//     forzaba el inline de las llamadas del bus a través de los límites de
//     unidad de traducción.
//   * No hay ninguna declaración friend: el contrato CRTP del bus solo usa
//     métodos *Impl públicos, así que la máquina no debe conceder acceso a
//     Z80 ni a Z80BusInterface.
#pragma once

#include "z80.h"
#include "z80_bus_interface.h"

#include <array>
#include <cstdint>

class SeparateTranslationUnitMachine : public Z80BusInterface<SeparateTranslationUnitMachine> {
  public:
    Z80<SeparateTranslationUnitMachine> cpu;
    std::array<uint8_t, 0x10000> ram{};

    SeparateTranslationUnitMachine();

    uint8_t fetchOpcodeImpl(uint16_t address);
    uint8_t peek8Impl(uint16_t address);
    void poke8Impl(uint16_t address, uint8_t value);
    uint16_t peek16Impl(uint16_t address);
    void poke16Impl(uint16_t address, RegisterPair word);
    uint8_t inPortImpl(uint16_t port);
    void outPortImpl(uint16_t port, uint8_t value);
    void addressOnBusImpl(uint16_t address, int32_t wstates);
    void interruptHandlingTimeImpl(int32_t wstates);
    bool isActiveINTImpl() const;
};

// Ejecuta el programa de prueba a través de la CPU instanciada
// explícitamente. Se define en z80_separate_translation_unit_instantiate.cpp para que la
// unidad principal de la prueba no instancie Z80<SeparateTranslationUnitMachine> por su
// cuenta.
void runSeparateTranslationUnitProgram(SeparateTranslationUnitMachine& machine);