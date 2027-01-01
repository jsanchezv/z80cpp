#ifndef Z80_TYPES_H
#define Z80_TYPES_H

#include <cstdint>

/* Política de inline para los finos adaptadores CRTP del bus (z80_bus_interface.h).
 *
 * Los adaptadores solo reenvían a los métodos *Impl de la máquina, de modo que
 * el trabajo real de memoria reside en el código del consumidor, no aquí.
 * Forzar el inline con __attribute__((always_inline)) / __forceinline es
 * frágil para los consumidores que instantician Z80<Machine> a través de
 * límites de unidad de traducción (instanciación explícita, máquinas cuyos
 * métodos están definidos en un .cpp separado, cabeceras circulares): cuando
 * el compilador no puede inlinear tal llamada, o bien falla con "always_inline
 * function might not be inlinable" o bien depende de LTO. El inline normal
 * deja que el compilador decida: estos adaptadores triviales se inlinean
 * igualmente con la optimización normal y, cuando no se inlinean, la llamada
 * es una llamada directa ordinaria que se enlaza sin problemas.
 *
 * Define Z80_FORCE_INLINE antes de incluir esta cabecera para restaurar o
 * elegir otra política (p. ej. -DZ80_FORCE_INLINE='__attribute__((always_inline)) inline'). */
#ifndef Z80_FORCE_INLINE
#    define Z80_FORCE_INLINE inline
#endif

#ifndef Z80_LIKELY
#    if defined(__GNUC__) || defined(__clang__)
#        define Z80_LIKELY(x)   __builtin_expect(!!(x), 1) // NOLINT(cppcoreguidelines-macro-usage)
#        define Z80_UNLIKELY(x) __builtin_expect(!!(x), 0) // NOLINT(cppcoreguidelines-macro-usage)
#    else
#        define Z80_LIKELY(x)   (x)
#        define Z80_UNLIKELY(x) (x)
#    endif
#endif

#if __cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
#    define Z80_NODISCARD [[nodiscard]]
#else
#    define Z80_NODISCARD
#endif

/* Unión que permite acceder a un par de registros como bytes o como palabra */
union RegisterPair {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    struct {
        uint8_t hi, lo;
    } byte8;
#else
    struct {
        uint8_t lo, hi;
    } byte8;
#endif
    uint16_t word;
};

#endif // Z80_TYPES_H
