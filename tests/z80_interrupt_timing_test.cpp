// Comprueba solicitudes NMI e INT que aparecen mientras una instrucción Z80
// sigue ejecutándose. La señal se activa durante la obtención
// del opcode, la lectura del operando/dato, la escritura de un dato o un ciclo
// interno; cada caso comprueba que la instrucción termina antes del servicio.

#include "../include/z80.h"
#include "../include/z80_bus_interface.h"
#include "z80_test_support.h"
#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

namespace {

using z80_test_support::expectEqual;
using z80_test_support::TestResults;

enum class InterruptKind : uint8_t { NMI, INT };
enum class InjectionPoint : uint8_t { OpcodeFetch, OperandRead, DataRead, DataWrite, InternalCycle };
enum class InstructionEffect : uint8_t { StoreAccumulator, LoadAccumulator, IncrementBC };

// Describe una combinación de instrucción y fase de bus donde se activa la
// interrupción, además del efecto y PC que deben haberse completado al entrar.
struct TimingCase {
    const char* name;
    InjectionPoint injectionPoint;
    uint16_t injectionAddress;
    InstructionEffect effect;
    uint16_t returnAddress;
};

// Bus de prueba que activa la señal desde un callback seleccionado y observa
// el primer acceso a la pila de interrupción. Ese acceso marca el comienzo del
// servicio y permite comprobar que el efecto de la instrucción ya ocurrió.
class InterruptTimingSim : public Z80BusInterface<InterruptTimingSim> {
  public:
    Z80<InterruptTimingSim> cpu;
    std::array<uint8_t, 0x10000> ram{};
    uint64_t tstates{0};
    bool intActive{false};
    bool interruptRaisedDuringInstruction{false};
    bool interruptStackWriteStarted{false};
    bool instructionCompletedBeforeInterruptStack{false};
    uint8_t interruptStackWriteCount{0};
    uint16_t pcAtFirstInterruptStackWrite{0};
    InjectionPoint injectionPoint{InjectionPoint::OpcodeFetch};
    uint16_t injectionAddress{0};
    InstructionEffect instructionEffect{InstructionEffect::StoreAccumulator};
    InterruptKind interruptKind{InterruptKind::NMI};

    InterruptTimingSim() : cpu(*this) {
        cpu.reset();
    }

    // Configura para este caso la fase y dirección de inyección, el efecto que
    // debe observarse y el tipo de solicitud (NMI o INT).
    void configure(const TimingCase& testCase, InterruptKind kind) {
        injectionPoint = testCase.injectionPoint;
        injectionAddress = testCase.injectionAddress;
        instructionEffect = testCase.effect;
        interruptKind = kind;
    }

    // Activa la solicitud una sola vez cuando coinciden fase y dirección. Un
    // ciclo interno no tiene una dirección de memoria significativa, así que
    // esos casos se seleccionan únicamente por la fase.
    void raiseInterrupt(InjectionPoint point, uint16_t address) {
        if (interruptRaisedDuringInstruction || point != injectionPoint
            || (point != InjectionPoint::InternalCycle && address != injectionAddress)) {
            return;
        }

        if (interruptKind == InterruptKind::NMI) {
            cpu.triggerNMI();
        } else {
            intActive = true;
        }
        interruptRaisedDuringInstruction = true;
    }

    // Cada instrucción produce un efecto identificable: escribir en RAM,
    // cargar A o incrementar BC. Se consulta al comenzar la escritura de la
    // pila para detectar si el efecto quedó pendiente al entrar la interrupción.
    [[nodiscard]] bool instructionEffectIsComplete() const {
        switch (instructionEffect) {
            case InstructionEffect::StoreAccumulator:
                return ram[0x8000] == 0x5a;
            case InstructionEffect::LoadAccumulator:
                return cpu.getRegA() == 0xa6;
            case InstructionEffect::IncrementBC:
                return cpu.getRegBC() == 0x1235;
        }
        return false;
    }

    uint8_t fetchOpcodeImpl(uint16_t address) {
        tstates += 4;
        const auto opcode = ram[address];
        // La solicitud se activa después de obtener el byte, mientras la
        // instrucción aún no ha completado su ejecución.
        raiseInterrupt(InjectionPoint::OpcodeFetch, address);
        return opcode;
    }

    uint8_t peek8Impl(uint16_t address) {
        tstates += 3;
        const auto value = ram[address];
        // Permite inyectar durante una lectura de datos, antes de que el valor
        // leído produzca su efecto final en el registro destino.
        raiseInterrupt(InjectionPoint::DataRead, address);
        return value;
    }

    void poke8Impl(uint16_t address, uint8_t value) {
        tstates += 3;
        // El servicio guarda el PC en SP-2 y SP-1. Antes del primer byte de esa
        // pila se registra el efecto de la instrucción y el PC de retorno; así
        // se puede distinguir la entrada de interrupción de la escritura que
        // forma parte de LD (nn),A.
        if ((address == 0x8ffe || address == 0x8fff) && !interruptStackWriteStarted) {
            interruptStackWriteStarted = true;
            instructionCompletedBeforeInterruptStack = instructionEffectIsComplete();
            pcAtFirstInterruptStackWrite = cpu.getRegPC();
        }
        if (address == 0x8ffe || address == 0x8fff) {
            ++interruptStackWriteCount;
        }
        raiseInterrupt(InjectionPoint::DataWrite, address);
        ram[address] = value;
    }

    uint16_t peek16Impl(uint16_t address) {
        tstates += 6;
        const auto nextAddress = static_cast<uint16_t>(address + 1);
        const auto value = static_cast<uint16_t>(ram[address] | (static_cast<uint16_t>(ram[nextAddress]) << 8));
        // Devuelve normalmente la dirección del operando, pero activa la
        // solicitud antes de que la CPU use esa dirección para efectuar la
        // lectura/escritura de datos de la instrucción.
        raiseInterrupt(InjectionPoint::OperandRead, address);
        return value;
    }

    void poke16Impl(uint16_t address, RegisterPair word) {
        tstates += 6;
        ram[address] = word.byte8.lo;
        ram[static_cast<uint16_t>(address + 1)] = word.byte8.hi;
    }

    uint8_t inPortImpl([[maybe_unused]] uint16_t port) {
        tstates += 4;
        return 0xff;
    }

    void outPortImpl([[maybe_unused]] uint16_t port, [[maybe_unused]] uint8_t value) {
        tstates += 4;
    }

    void addressOnBusImpl([[maybe_unused]] uint16_t address, int32_t wstates) {
        tstates += static_cast<uint64_t>(wstates);
        // Este callback expone ciclos internos, como el ciclo de INC BC, donde
        // no hay una lectura o escritura ordinaria de memoria que observar.
        raiseInterrupt(InjectionPoint::InternalCycle, address);
    }

    void interruptHandlingTimeImpl(int32_t wstates) {
        tstates += static_cast<uint64_t>(wstates);
    }

    [[nodiscard]] bool isActiveINTImpl() const {
        return intActive;
    }

#ifdef WITH_BREAKPOINT_SUPPORT
    uint8_t breakpointImpl(uint16_t, uint8_t opcode) {
        return opcode;
    }
#endif
};

void prepareInstruction(InterruptTimingSim& sim, const TimingCase& testCase) {
    // Todas las instrucciones parten de una ubicación y pila conocidas para
    // que tanto el PC de retorno como las escrituras del servicio sean exactos.
    sim.cpu.setRegPC(0x0100);
    sim.cpu.setRegSP(0x9000);

    switch (testCase.effect) {
        case InstructionEffect::StoreAccumulator:
            // LD (0x8000),A
            sim.ram[0x0100] = 0x32;
            sim.ram[0x0101] = 0x00;
            sim.ram[0x0102] = 0x80;
            sim.cpu.setRegAF(0x5a00);
            break;
        case InstructionEffect::LoadAccumulator:
            // LD A,(0x8001)
            sim.ram[0x0100] = 0x3a;
            sim.ram[0x0101] = 0x01;
            sim.ram[0x0102] = 0x80;
            sim.ram[0x8001] = 0xa6;
            sim.cpu.setRegA(0x11);
            break;
        case InstructionEffect::IncrementBC:
            // INC BC incluye un ciclo interno de dos estados T antes del
            // incremento; sirve para inyectar sin un acceso normal a memoria.
            sim.ram[0x0100] = 0x03;
            sim.cpu.setRegBC(0x1234);
            break;
    }
}

void expectInstructionEffect(TestResults& results, const InterruptTimingSim& sim, const TimingCase& testCase,
                             const std::string& prefix) {
    // Verifica el resultado visible de la instrucción independientemente de
    // que la CPU haya cambiado después el PC para atender la interrupción.
    switch (testCase.effect) {
        case InstructionEffect::StoreAccumulator:
            expectEqual(results, sim.ram[0x8000], 0x5a, prefix + "LD (nn),A memory write completed");
            break;
        case InstructionEffect::LoadAccumulator:
            expectEqual(results, sim.cpu.getRegA(), 0xa6, prefix + "LD A,(nn) register write completed");
            break;
        case InstructionEffect::IncrementBC:
            expectEqual(results, sim.cpu.getRegBC(), 0x1235, prefix + "INC BC register update completed");
            break;
    }
}

void runTimingCase(TestResults& results, const TimingCase& testCase, InterruptKind kind) {
    const bool isNMI = kind == InterruptKind::NMI;
    const uint16_t vector = isNMI ? 0x0066 : 0x0038;
    const std::string prefix = std::string(isNMI ? "NMI" : "INT") + " / " + testCase.name + ": ";
    std::cout << "Testing " << prefix << "service after instruction completion" << std::endl;

    InterruptTimingSim sim;
    sim.configure(testCase, kind);
    prepareInstruction(sim, testCase);
    if (!isNMI) {
        // IM 1 proporciona un vector determinista para INT; NMI usa siempre
        // su vector fijo y no depende de IFF1.
        sim.cpu.setIFF1(true);
        sim.cpu.setIM(Z80<InterruptTimingSim>::IntMode::IM1);
    }

    sim.cpu.execute();

    // Confirma que la señal se activó en la fase pedida, que el primer acceso
    // a la pila ocurrió después del efecto y del PC final de la instrucción, y
    // que a continuación se completó el servicio normal de NMI o INT.
    expectEqual(results, sim.interruptRaisedDuringInstruction ? 1 : 0, 1,
                prefix + "signal raised at requested bus phase");
    expectEqual(results, sim.interruptStackWriteStarted ? 1 : 0, 1, prefix + "interrupt entry started");
    expectEqual(results, sim.interruptStackWriteCount, 2, prefix + "exactly two interrupt stack bytes written");
    expectEqual(results, sim.instructionCompletedBeforeInterruptStack ? 1 : 0, 1,
                prefix + "instruction effect complete before first interrupt stack write");
    expectEqual(results, sim.pcAtFirstInterruptStackWrite, testCase.returnAddress,
                prefix + "PC at interrupt entry follows complete instruction");
    expectInstructionEffect(results, sim, testCase, prefix);
    expectEqual(results, sim.cpu.getRegPC(), vector, prefix + "interrupt vector PC");
    expectEqual(results, sim.cpu.getRegSP(), 0x8ffe, prefix + "interrupt stack pointer");

    const auto returnAddress = static_cast<uint16_t>(sim.ram[0x8ffe] | (static_cast<uint16_t>(sim.ram[0x8fff]) << 8));
    expectEqual(results, returnAddress, testCase.returnAddress, prefix + "stacked return address");
    if (isNMI) {
        expectEqual(results, sim.cpu.isNMI() ? 1 : 0, 0, prefix + "NMI request consumed");
    } else {
        expectEqual(results, sim.cpu.isIFF1() ? 1 : 0, 0, prefix + "IFF1 cleared on INT entry");
    }
    std::cout << std::endl;
}

} // namespace

int main() {
    TestResults results;
    std::cout << "========================================" << std::endl;
    std::cout << "Z80 Mid-Instruction Interrupt Timing Test" << std::endl;
    std::cout << "========================================" << std::endl << std::endl;

    try {
        // Cubre cinco fases distintas: obtención de opcode, lectura de la
        // dirección operando, escritura y lectura de datos, y ciclo interno.
        // Cada caso se ejecuta con NMI y con INT; por eso se detectan tanto
        // diferencias de fase como diferencias entre ambas clases de señal.
        const std::array<TimingCase, 5> timingCases = {
            TimingCase{
                "LD (nn),A opcode fetch",
                InjectionPoint::OpcodeFetch,
                0x0100,
                InstructionEffect::StoreAccumulator,
                0x0103,
            },
            TimingCase{
                "LD (nn),A operand read",
                InjectionPoint::OperandRead,
                0x0101,
                InstructionEffect::StoreAccumulator,
                0x0103,
            },
            TimingCase{
                "LD (nn),A memory write",
                InjectionPoint::DataWrite,
                0x8000,
                InstructionEffect::StoreAccumulator,
                0x0103,
            },
            TimingCase{
                "LD A,(nn) memory read",
                InjectionPoint::DataRead,
                0x8001,
                InstructionEffect::LoadAccumulator,
                0x0103,
            },
            TimingCase{
                "INC BC internal cycle",
                InjectionPoint::InternalCycle,
                0x0000,
                InstructionEffect::IncrementBC,
                0x0101,
            },
        };

        for (const auto& testCase : timingCases) {
            runTimingCase(results, testCase, InterruptKind::NMI);
            runTimingCase(results, testCase, InterruptKind::INT);
        }
    } catch (const std::exception& error) {
        std::cerr << "Exception: " << error.what() << std::endl;
        return 1;
    }

    return z80_test_support::reportResults("Mid-instruction interrupt timing tests", results);
}