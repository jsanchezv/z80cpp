#ifndef Z80_BUS_INTERFACE_H
#define Z80_BUS_INTERFACE_H

#include <cstdint>

#include "z80_types.h"

// CRTP bus interface: TBusInterface must implement the *Impl methods.
template <typename TBusInterface> class Z80BusInterface {
  public:
    ~Z80BusInterface() = default;
    Z80BusInterface& operator=(const Z80BusInterface&) = default;
    Z80BusInterface& operator=(Z80BusInterface&&) = default;

    /* Read opcode from RAM */
    Z80_FORCE_INLINE uint8_t fetchOpcode(uint16_t address) {
        return derived().fetchOpcodeImpl(address);
    }

    /* Read/Write byte from/to RAM */
    Z80_FORCE_INLINE uint8_t peek8(uint16_t address) {
        return derived().peek8Impl(address);
    }

    Z80_FORCE_INLINE void poke8(uint16_t address, uint8_t value) {
        derived().poke8Impl(address, value);
    }

    /* Read/Write word from/to RAM */
    Z80_FORCE_INLINE uint16_t peek16(uint16_t address) {
        return derived().peek16Impl(address);
    }

    Z80_FORCE_INLINE void poke16(uint16_t address, RegisterPair word) {
        derived().poke16Impl(address, word);
    }

    /* In/Out byte from/to IO Bus */
    Z80_FORCE_INLINE uint8_t inPort(uint16_t port) {
        return derived().inPortImpl(port);
    }

    Z80_FORCE_INLINE void outPort(uint16_t port, uint8_t value) {
        derived().outPortImpl(port, value);
    }

    /* Put an address on bus lasting 'tstates' cycles */
    Z80_FORCE_INLINE void addressOnBus(uint16_t address, int32_t wstates) {
        derived().addressOnBusImpl(address, wstates);
    }

    /* Clocks needed for processing INT and NMI */
    Z80_FORCE_INLINE void interruptHandlingTime(int32_t wstates) {
        derived().interruptHandlingTimeImpl(wstates);
    }

    /* Callback to know when the INT signal is active */
    Z80_FORCE_INLINE bool isActiveINT() {
        return derived().isActiveINTImpl();
    }

    /* Devuelve el byte que el dispositivo que solicita la interrupción pondría en las líneas de
     * datos durante el ciclo de reconocimiento de una INT aceptada en modo IM 2. En el Z80 físico,
     * el periférico seleccionado por la lógica de prioridad conduce ese byte al bus; en este
     * emulador, la implementación del bus representa ese comportamiento y lo proporciona mediante
     * interruptVectorImpl(). La selección y prioridad del dispositivo corresponden a la máquina
     * emulada, y el vector devuelto debe corresponder al mismo dispositivo cuya señal hace que
     * isActiveINTImpl() indique una INT activa. Por ejemplo, al emular un Jupiter Ace, el bus puede
     * devolver el byte que su RAM de vídeo presenta durante el reconocimiento de la interrupción.
     *
     * Este byte no es la dirección de la rutina de interrupción: la CPU lo combina con el registro
     * I, que aporta el byte alto, para obtener la dirección de una entrada en la tabla vectorial:
     *
     *     dirección de la entrada = (I << 8) | interruptVector()
     *
     * La palabra de 16 bits almacenada en esa dirección es la nueva PC (contador de programa),
     * el registro de 16 bits que contiene la dirección de la siguiente instrucción, con el byte
     * menos significativo primero. Por ejemplo, si I = 0x20 y el bus entrega 0x42, la CPU lee la entrada
     * en 0x2042; si allí hay 0x34 y en 0x2043 hay 0x12, la ejecución continúa en 0x1234. Cuando el
     * bus no implementa un valor propio, se devuelve 0xFF por defecto. Este byte solo interviene
     * en IM 2; IM 0 e IM 1 tienen mecanismos de atención distintos.
     */
    [[nodiscard]] Z80_FORCE_INLINE uint8_t interruptVector() const {
        return getInterruptVector(derived(), 0);
    }

#ifdef WITH_BREAKPOINT_SUPPORT
    /* Callback for notify at PC address */
    uint8_t breakpoint(uint16_t address, uint8_t opcode) {
        return derived().breakpointImpl(address, opcode);
    }
#endif

#ifdef WITH_EXEC_DONE
    /* Callback to notify that one instruction has ended */
    void execDone() {
        derived().execDoneImpl();
    }
#endif

  private:
    Z80BusInterface() = default;
    Z80BusInterface(const Z80BusInterface&) = default;
    Z80BusInterface(Z80BusInterface&&) = default;

    template <typename T>
    static auto getInterruptVector(const T& bus, [[maybe_unused]] int priority) -> decltype(bus.interruptVectorImpl()) {
        return bus.interruptVectorImpl();
    }

    template <typename T>
    static uint8_t getInterruptVector([[maybe_unused]] const T& bus, [[maybe_unused]] uint8_t priority) {
        return 0xFF;
    }

    [[nodiscard]] TBusInterface& derived() {
        return static_cast<TBusInterface&>(*this);
    }

    [[nodiscard]] const TBusInterface& derived() const {
        return static_cast<const TBusInterface&>(*this);
    }

    friend TBusInterface;
};

#endif // Z80_BUS_INTERFACE_H
