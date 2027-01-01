// Definiciones de los callbacks del bus de SeparateTranslationUnitMachine. Viven en una
// unidad de traducción distinta a la instanciación explícita de
// Z80<SeparateTranslationUnitMachine>: cuando las llamadas del bus se fuerzan a inlinear
// o el núcleo exige ver los cuerpos de los métodos de la máquina en el punto
// de instanciación, este esquema ya no compila ni enlaza.

#include "z80_separate_translation_unit_machine.h"

SeparateTranslationUnitMachine::SeparateTranslationUnitMachine() : cpu(*this) {
    cpu.reset();
}

uint8_t SeparateTranslationUnitMachine::fetchOpcodeImpl(uint16_t address) {
    return ram[address];
}

uint8_t SeparateTranslationUnitMachine::peek8Impl(uint16_t address) {
    return ram[address];
}

void SeparateTranslationUnitMachine::poke8Impl(uint16_t address, uint8_t value) {
    ram[address] = value;
}

uint16_t SeparateTranslationUnitMachine::peek16Impl(uint16_t address) {
    const auto nextAddress = static_cast<uint16_t>(address + 1);
    return static_cast<uint16_t>(ram[address] | (static_cast<uint16_t>(ram[nextAddress]) << 8));
}

void SeparateTranslationUnitMachine::poke16Impl(uint16_t address, RegisterPair word) {
    ram[address] = word.byte8.lo;
    ram[static_cast<uint16_t>(address + 1)] = word.byte8.hi;
}

// Los stubs neutros se mantienen no estáticos por simetría con el resto de
// callbacks *Impl de la máquina (decisión del proyecto).
uint8_t SeparateTranslationUnitMachine::inPortImpl( // NOLINT(readability-convert-member-functions-to-static)
    uint16_t /*port*/) {
    return 0xff;
}

void SeparateTranslationUnitMachine::outPortImpl(uint16_t /*port*/, uint8_t /*value*/) {
}

void SeparateTranslationUnitMachine::addressOnBusImpl(uint16_t /*address*/, int32_t /*wstates*/) {
}

void SeparateTranslationUnitMachine::interruptHandlingTimeImpl(int32_t /*wstates*/) {
}

bool SeparateTranslationUnitMachine::isActiveINTImpl() const { // NOLINT(readability-convert-member-functions-to-static)
    return false;
}