# z80cpp - Z80 Core in C++

This project is a C++ port of the Java-based [Z80Core](https://github.com/jsanchezv/Z80Core). It provides a highly optimized, standards-compliant Z80 emulator core.

## Features

*   **Complete Instruction Set**:
      * Full emulation of the Z80 instruction set.
      * Emulates the undocumented bits 3 & 5 from flags register
      * Emulates the MEMPTR register (known as WZ in official Zilog documentation)
      * Strict execution order for every instruction
      * Precise timing for all instructions, totally decoupled from the core
*   **High Performance**: Optimized for modern C++ compilers with specific performance tuning.
*   **Code Quality**: Enforced via clang-format, clang-tidy, and continuous integration.
*   **Build System**: Modern CMake build system with support for caching and parallel builds.


## Usage / Integration

z80cpp is a header-only C++14-compatible library. The CPU is the class template `Z80<TBusInterface>`
(`include/z80.h`); the bus is the CRTP base `Z80BusInterface<TBusInterface>`
(`include/z80_bus_interface.h`). Your machine class derives from that base, owns the CPU as a
member, and implements the bus callbacks as public `*Impl` methods:

```cpp
#include "z80.h"
#include "z80_bus_interface.h"

class Machine : public Z80BusInterface<Machine> {
  public:
    Z80<Machine> cpu;

    Machine() : cpu(*this) {
        cpu.reset();
    }

    // Required bus callbacks (all public):
    uint8_t fetchOpcodeImpl(uint16_t address);      // opcode fetch (M1 cycle)
    uint8_t peek8Impl(uint16_t address);            // byte read
    void poke8Impl(uint16_t address, uint8_t value);
    uint16_t peek16Impl(uint16_t address);          // word read
    void poke16Impl(uint16_t address, RegisterPair word);
    uint8_t inPortImpl(uint16_t port);              // I/O input
    void outPortImpl(uint16_t port, uint8_t value); // I/O output
    void addressOnBusImpl(uint16_t address, int32_t wstates); // wait cycles
    void interruptHandlingTimeImpl(int32_t wstates);          // INT/NMI clocks
    bool isActiveINTImpl() const;                 // INT signal state

    // Optional:
    // uint8_t interruptVectorImpl();  // IM 2 vector byte; when omitted the core uses 0xFF
    // With -DWITH_BREAKPOINT_SUPPORT: uint8_t breakpointImpl(uint16_t address, uint8_t opcode);
    // With -DWITH_EXEC_DONE:          void execDoneImpl();  // per-instruction callback (ULA sync)
};
```

See the *test* directory (e.g. `tests/z80_test_support.h`) for a complete, runnable example.

### Integration contract

*   **CRTP with public `*Impl` methods**: the core never accesses machine internals through
    `friend` declarations and uses no virtual dispatch; it only calls your public `*Impl`
    methods through the CRTP interface.
*   **The machine type must be complete where `Z80<Machine>` is instantiated**: the library is
    header-only and its member bodies are instantiated at the point of use, so every
    translation unit that uses `Z80<Machine>` must see the full `Machine` definition (all
    `*Impl` methods declared) there. The simplest layout — the one the tests use — keeps the
    machine class (with its `Z80<Machine> cpu` member) in a header and includes it everywhere.
    Because the bus wrappers are plain `inline` (see *Portability* below), the `*Impl` methods
    may be declared in that header and defined in a separate `.cpp`; the calls then link as
    ordinary direct calls.
*   **Host loop**: `execute()` runs a single instruction (including a whole DD/FD-prefixed
    one). Pathologically long prefix runs yield early: keep calling `execute()` while
    `isPrefixPending()` is true. INT/NMI are only sampled after an instruction completes.
*   **Compile-time extensions**: define `WITH_BREAKPOINT_SUPPORT` for the per-address
    breakpoint API (`setBreakpointAddress`/`clearBreakPoints`) and `WITH_EXEC_DONE` for the
    `execDone()` callback; the machine must then implement the matching `*Impl` methods.
*   **Consuming from CMake**: the install exports the `z80cpp::z80cpp` (and
    `z80cpp::z80cpp-static`) INTERFACE targets — `find_package(z80cpp)` plus
    `target_link_libraries(app PRIVATE z80cpp::z80cpp)` is enough; no archive is built.

### Portability

*   Project code, public headers, and tests require a C++14-compatible compiler (GCC, Clang, or MSVC).
    CMake 3.22.1 or newer is required.
*   The bus wrappers in `z80_bus_interface.h` are plain `inline` by default. They were
    previously force-inlined with `__attribute__((always_inline))` / `__forceinline`, which is
    brittle for consumers that instantiate the core across translation-unit boundaries
    (explicit instantiation, machines defined in a separate `.cpp`, circular headers): when
    the compiler cannot inline such a call it either fails with
    "always_inline function might not be inlinable" or depends on LTO. Benchmarks show no
    measurable difference from plain `inline` (it is still inlined under normal optimization),
    and the relaxed policy degrades gracefully to an ordinary direct call. To force inlining
    again, define `Z80_FORCE_INLINE` before including the headers, e.g.
    `-DZ80_FORCE_INLINE='__attribute__((always_inline)) inline'`.
*   Branch hints (`Z80_LIKELY`/`Z80_UNLIKELY`) fall back to plain expressions on compilers
    without `__builtin_expect`.
*   These guarantees are enforced by regression tests (`z80_cpp14_portability_test`,
    `z80_separate_translation_unit_test`, `z80_header_policy_test`, `z80_build_policy_test`) so they cannot be
    silently reintroduced; see *Testing → Portability regression tests*.

*jspeccy at gmail dot com*


---

## 🚀 Quick Start

### Prerequisites

*   **CMake** (3.22.1 or newer)
*   **C++ Compiler** (GCC, Clang, or MSVC supporting C++14)
*   **Tools** (Optional): `ccache`, `clang-format`, `clang-tidy`

### Build and Run

```bash
cmake -S . -B build
cmake --build build --parallel
```

### Run Tests

```bash
ctest --test-dir build --output-on-failure
```

---

## 🛠️ Building the Project

### Build Options

You can configure the build using the following CMake options:

| Option                               | Default | Description                                          |
|--------------------------------------|---------|------------------------------------------------------|
| `Z80CPP_NATIVE_ARCH`                 | `ON`    | Use host-specific architecture flags with GCC/Clang. |
| `Z80CPP_ENABLE_LTO`                  | `ON`    | Enable Link-Time Optimization.                       |
| `Z80CPP_ENABLE_TESTING`              | `ON`    | Build test suite.                                    |
| `Z80CPP_ENABLE_PERFORMANCE_TESTS`    | `OFF`   | Register performance-threshold benchmarks with CTest.|
| `Z80CPP_ENABLE_CCACHE`               | `ON`    | Enable ccache for faster rebuilds.                   |
| `Z80CPP_PARALLEL_BUILD`              | `ON`    | Enable parallel builds using all CPU cores.          |
| `Z80CPP_ENABLE_FORMAT`               | `ON`    | Enable clang-format targets (`format`, `format-check`). |
| `Z80CPP_ENABLE_LINT`                 | `ON`    | Enable clang-tidy lint targets (`lint`, `lint-fix`). |

### Build Configurations

#### Maximum Performance (Local Use)
Optimized for the machine you are building on.
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DZ80CPP_NATIVE_ARCH=ON \
      -DZ80CPP_ENABLE_LTO=ON
cmake --build build --parallel
```

#### Distribution Build
Portable binary without architecture-specific instructions.
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DZ80CPP_NATIVE_ARCH=OFF \
      -DZ80CPP_ENABLE_LTO=ON
cmake --build build --parallel
```

### Build Performance

The project automatically optimizes build times using:
*   **ccache**: Compiler cache for reusing compiled objects (auto-enabled if installed).
*   **Parallel Builds**: Uses all available CPU cores by default.

To install `ccache`:
*   **macOS**: `brew install ccache`
*   **Ubuntu/Debian**: `sudo apt-get install ccache`
*   **Fedora/RHEL**: `sudo dnf install ccache`

---

## ⚡ Performance Optimizations

This fork implements several optimizations to improve emulation speed.

### Optimization Summary

| Priority | Optimization                      | Expected Gain | Status                    |
|----------|-----------------------------------|---------------|---------------------------|
| 1        | Jump table dispatch               | 15-30%        | Not implemented           |
| 2        | Inline bus calls (compiler-decided) | 10-20%      | ✅ Implemented             |
| 3        | Combined flag table               | 5-10%         | Not implemented           |
| 4        | Inline carry flag                 | 5-8%          | Not implemented           |
| 5        | Branch hints                      | 3-5%          | ✅ Implemented             |
| 6        | Profile-Guided Optimization (PGO) | 5-15%         | Not implemented           |
| 7        | Memory prefetch                   | 2-4%          | Not implemented           |
| 8        | Reduce flagQ writes               | 1-2%          | ✅ Implemented             |
| 9        | Full Link-Time Optimization (LTO) | 2-5%          | ✅ Implemented             |
| 10       | Prefix shadowing / register swap  | 1-3%          | Not implemented           |
| 11       | Cache-friendly member layout      | 2-5%          | ⚠️ Partial (alignas only) |
| 12       | Upstream develop integration      | N/A           | ✅ Integrated              |

The expected-gain figures are rough estimates, not measurements of this project.

### Detailed Descriptions

#### 1. Jump Table / Computed Goto
Replaces large `switch` statements in opcode decoding with function pointer tables or computed gotos (GCC/Clang) to reduce branch misprediction.

#### 2. Inline Bus Interface Calls
The critical memory access methods (`fetchOpcode`, `peek8`, `poke8`) are thin CRTP wrappers around the machine's `*Impl` methods. They are plain `inline` by default, allowing the compiler to inline them under optimization while remaining robust for consumers that instantiate the core across translation-unit boundaries, where `__attribute__((always_inline))` / `__forceinline` can fail with "always_inline function might not be inlinable". Define `Z80_FORCE_INLINE` before including the headers to request forced inlining; see *Usage / Integration → Portability*.

#### 3. Combined Flag Tables
Combines four separate 256-byte flag tables into a single structure array to improve cache locality and reduce cache pressure.

#### 4. Inline Carry Flag
The carry flag is the only flag kept in a dedicated member (`carryFlag`) instead of the packed `sz5h3pnFlags` byte. Folding it into the flags byte, as the real Z80 does, would eliminate the separate update path for carry on flag-modifying instructions and shrink the hot CPU state, at the cost of extra masking on every carry read/write.

#### 5. Branch Hints
The `Z80_LIKELY`/`Z80_UNLIKELY` macros in `include/z80_types.h` wrap `__builtin_expect`; the unlikely variant steers the compiler to lay out the rare paths of `execute()` (pending prefix opcodes, the exec-done callback, NMI and INT checks) out of line, keeping the common instruction path branch-predictable.

#### 6. Profile-Guided Optimization (PGO)
Building the emulator against representative workloads (ZEXALL, the game benchmarks) with `-fprofile-generate` and recompiling with `-fprofile-use` would let the compiler tune block layout and inlining decisions from real execution frequencies. Not yet wired into the CMake build.

#### 7. Memory Prefetch
`__builtin_prefetch` hints for the next opcode/operand bytes or for flag-table lookups would hide memory latency during deep instruction sequences. Not implemented.

#### 8. Reduce FlagQ Writes
`flagQ` tracks whether the running instruction modified the F register (needed for the bits 3/5 quirk of `SCF`/`CCF`). Rather than having every flag-modifying operation write it, `execute()` now sets `flagQ = true` once per instruction by default, so only instructions that never touch flags need to clear it.

#### 9. Full Link-Time Optimization (LTO)
The CMake build turns on interprocedural optimization (`CMAKE_INTERPROCEDURAL_OPTIMIZATION`) by default when the compiler supports it (`Z80CPP_ENABLE_LTO=ON`), letting the linker inline and optimize across the emulator core and its consumers.

#### 10. Prefix Shadowing / Register Swap
`DD`/`FD` instructions share a single `decodeDDFD(uint8_t opCode, RegisterPair& regIXY)` helper that receives a reference to either `regIX` or `regIY`. Shadowing the active index pair in a local copy (or swapping register roles) would remove that reference indirection and improve register allocation on indexed-instruction hot paths.

#### 11. Cache-Friendly Member Layout
The four 256-byte flag lookup tables are grouped in a single `FlagTables` structure with `alignas(64)`, so they stay cache-line aligned and share locality during flag computation. Reordering the remaining `Z80` members by access frequency (hot vs. cold) is still pending.

#### 12. Upstream Develop Integration
Synchronizes the core with the upstream `develop` branch: a per-address breakpoint API (`std::bitset<65536> brkAddr` with `setBreakpointAddress`/`isBreakpointAddress`/`clearBreakPoints`, replacing the single enable flag), reworked `DD`/`ED`/`FD` prefix decoding (`decodeDDFD` decodes a trailing `ED` directly and `lastFlagQ` is reset on `DD`/`FD` entry), and the `LD (nn),A` / `OUT (n),A` corrections. The archived benchmark comparison is described below and should not be treated as current performance evidence.

---

## 🧹 Code Quality & Tools

This project uses **clang-format** and **clang-tidy** to maintain consistent code style and detect issues.

### Installation

*   **macOS**: `brew install clang-format llvm`
*   **Linux (Ubuntu/Debian)**: `sudo apt install clang-format clang-tools`
*   **Linux (Fedora/RHEL)**: `sudo dnf install clang-tools-extra`

### Usage

From the configured `build/` directory (these commands work with any CMake generator):

| Command             | Description                                                        |
|---------------------|--------------------------------------------------------------------|
| `cmake --build . --target format`       | Format all source files.                                           |
| `cmake --build . --target format-check` | Verify formatting without modifying files.                         |
| `cmake --build . --target lint`         | Run clang-tidy static analysis.                                    |
| `cmake --build . --target lint-fix`     | Run clang-tidy and automatically fix issues.                       |

The format targets are available when `clang-format` is found at configure time; the lint targets
are available when `clang-tidy` is found. With lint enabled (the default), CMake exports
`compile_commands.json` automatically.

The `.clang-tidy` configuration sets `WarningsAsErrors: '*'`, so every clang-tidy finding fails the
`lint` target: warnings are treated as build failures and cannot be merged silently.

### IDE Integration

*   **VS Code**: Install the C/C++ extension. It will automatically use the `.clang-format` file.
*   **CLion**: Go to Settings → Editor → Code Style → C/C++ and enable clang-format.
*   **Xcode**: Run the generated CMake targets from Xcode or with `cmake --build build --target format`.

---

## 🧪 Testing

The project includes a test suite to verify the emulator's correctness.

### Running Tests

1.  Configure and build the project with testing enabled (default).
2.  Run the tests with CTest.

```bash
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

To run the simulator manually:
```bash
./build/bin/z80_sim_test
```

Throughput benchmarks use machine-sensitive thresholds and are excluded from the default correctness suite. To opt in,
configure with `-DZ80CPP_ENABLE_PERFORMANCE_TESTS=ON`, build, and run only the labeled performance tests:

```bash
cmake -B build -DZ80CPP_ENABLE_PERFORMANCE_TESTS=ON
cmake --build build
ctest --test-dir build -L performance --output-on-failure
```

The performance suite can also be run from the manually triggered GitHub Actions workflow. Game benchmarks are
registered only when TAP files are present in `tests/roms`.

### Portability regression tests

The compatibility contract described in *Usage / Integration → Portability* is pinned by four
additional CTest entries, so the old failure modes cannot be silently reintroduced:

*   `z80_cpp14_portability_test` — compiles and runs a consumer of the public headers with
    `CXX_STANDARD 14` (and `-pedantic-errors` on GCC/Clang), proving the headers stay
    consumable from C++14 code.
*   `z80_separate_translation_unit_test` — explicitly instantiates `Z80<Machine>` in its own translation
    unit, with the machine's `*Impl` bodies in a third unit and LTO disabled, proving the core
    links across translation-unit boundaries without forced inlining or `friend` access.
*   `z80_header_policy_test` — scans the public headers (comments stripped) and fails on
    reintroduced `always_inline`/`__forceinline`, bare `[[nodiscard]]`/`[[maybe_unused]]`, or
    unguarded `__builtin_expect`.
*   `z80_build_policy_test` — fails if any project CMake file demands a newer CMake than the
    documented floor (3.22.1) or if the exported `z80cpp` interface stops advertising
    `cxx_std_14`.

---

## ❓ Troubleshooting

| Issue                             | Solution                                           |
|-----------------------------------|----------------------------------------------------|
| "clang-format not found"          | Install using package manager (brew/apt/dnf).      |
| "CMake targets not found"         | Configure with `cmake -S . -B build`, then build from that directory. |
| "compile_commands.json not found" | Enable lint with `-DZ80CPP_ENABLE_LINT=ON` and ensure `clang-tidy` is installed when configuring. |

## Performance Benchmarks

The tables below are historical snapshots, not fresh measurements of the current code. The current
benchmark harness reports completed instructions as its MIPS numerator, but the Instruction Mix and
Arithmetic Heavy generated loops overwrite `B` and `C` while using `BC` as their iteration counter,
so those workloads do not reliably run the requested iteration counts. The historical tables should
not be used as current performance claims until the generated workloads are corrected and the
measurements are rerun.

### Z80all instruction exerciser timings

This table presents detailed timing measurements from the Z80all instruction exerciser, which systematically tests individual Z80 instruction groups and their variants.

**Column descriptions:**
- **Test**: Instruction or instruction group being tested
- **Time (sec)**: Execution time in seconds for the test (baseline)
- **Optimized (sec)**: Execution time in seconds after optimizations

| #           | Instruction group            | Baseline (sec) | Optimized (sec) | Speedup (%) |
|-------------|------------------------------|---------------:|----------------:|------------:|
| 1           | <adc,sbc> hl,<bc,de,hl,sp>   |          4.290 |           0.870 |        79.7 |
| 2           | add hl,<bc,de,hl,sp>         |          2.098 |           0.420 |        80.0 |
| 3           | add ix,<bc,de,ix,sp>         |          2.125 |           0.420 |        80.2 |
| 4           | add iy,<bc,de,iy,sp>         |          2.120 |           0.426 |        79.9 |
| 5           | aluop a,nn                   |          1.063 |           0.213 |        79.9 |
| 6           | aluop a,<b,c,d,e,h,l,(hl),a> |         37.504 |           7.422 |        80.1 |
| 7           | aluop a,<ixh,ixl,iyh,iyl>    |         19.405 |           3.792 |        80.5 |
| 8           | aluop a,(<ix,iy>+1)          |          9.732 |           1.922 |        80.3 |
| 9           | bit n,(<ix,iy>+1)            |          0.076 |           0.014 |        81.6 |
| 10          | bit n,<b,c,d,e,h,l,(hl),a>   |          2.462 |           0.481 |        80.5 |
| 11          | cpd<r>                       |          0.475 |           0.094 |        80.2 |
| 12          | cpi<r>                       |          0.475 |           0.093 |        80.4 |
| 13          | <daa,cpl,scf,ccf>            |          2.073 |           0.410 |        80.2 |
| 14          | <inc,dec> a                  |          0.111 |           0.022 |        80.2 |
| 15          | <inc,dec> b                  |          0.111 |           0.021 |        81.1 |
| 16          | <inc,dec> bc                 |          0.058 |           0.011 |        81.0 |
| 17          | <inc,dec> c                  |          0.112 |           0.022 |        80.4 |
| 18          | <inc,dec> d                  |          0.112 |           0.022 |        80.4 |
| 19          | <inc,dec> de                 |          0.056 |           0.011 |        80.4 |
| 20          | <inc,dec> e                  |          0.112 |           0.021 |        81.3 |
| 21          | <inc,dec> h                  |          0.111 |           0.022 |        80.2 |
| 22          | <inc,dec> hl                 |          0.057 |           0.011 |        80.7 |
| 23          | <inc,dec> ix                 |          0.057 |           0.011 |        80.7 |
| 24          | <inc,dec> iy                 |          0.057 |           0.011 |        80.7 |
| 25          | <inc,dec> l                  |          0.112 |           0.022 |        80.4 |
| 26          | <inc,dec> (hl)               |          0.111 |           0.022 |        80.2 |
| 27          | <inc,dec> sp                 |          0.057 |           0.011 |        80.7 |
| 28          | <inc,dec> (<ix,iy>+1)        |          0.235 |           0.046 |        80.4 |
| 29          | <inc,dec> ixh                |          0.112 |           0.022 |        80.4 |
| 30          | <inc,dec> ixl                |          0.114 |           0.022 |        80.7 |
| 31          | <inc,dec> iyh                |          0.112 |           0.022 |        80.4 |
| 32          | <inc,dec> iyl                |          0.112 |           0.022 |        80.4 |
| 33          | ld <bc,de>,(nnnn)            |          0.001 |           0.000 |       100.0 |
| 34          | ld hl,(nnnn)                 |          0.000 |           0.000 |         N/A |
| 35          | ld sp,(nnnn)                 |          0.000 |           0.000 |         N/A |
| 36          | ld <ix,iy>,(nnnn)            |          0.001 |           0.000 |       100.0 |
| 37          | ld (nnnn),<bc,de>            |          0.002 |           0.000 |       100.0 |
| 38          | ld (nnnn),hl                 |          0.000 |           0.000 |         N/A |
| 39          | ld (nnnn),sp                 |          0.000 |           0.000 |         N/A |
| 40          | ld (nnnn),<ix,iy>            |          0.002 |           0.000 |       100.0 |
| 41          | ld <bc,de,hl,sp>,nnnn        |          0.002 |           0.000 |       100.0 |
| 42          | ld <ix,iy>,nnnn              |          0.001 |           0.000 |       100.0 |
| 43          | ld a,<(bc),(de)>             |          0.001 |           0.000 |       100.0 |
| 44          | ld <b,c,d,e,h,l,(hl),a>,nn   |          0.002 |           0.000 |       100.0 |
| 45          | ld (<ix,iy>+1),nn            |          0.001 |           0.000 |       100.0 |
| 46          | ld <b,c,d,e>,(<ix,iy>+1)     |          0.019 |           0.004 |        78.9 |
| 47          | ld <h,l>,(<ix,iy>+1)         |          0.009 |           0.001 |        88.9 |
| 48          | ld a,(<ix,iy>+1)             |          0.004 |           0.000 |       100.0 |
| 49          | ld <ixh,ixl,iyh,iyl>,nn      |          0.001 |           0.000 |       100.0 |
| 50          | ld <bcdehla>,<bcdehla>       |          0.177 |           0.033 |        81.4 |
| 51          | ld <bcdexya>,<bcdexya>       |          0.355 |           0.069 |        80.6 |
| 52          | ld a,(nnnn) / ld (nnnn),a    |          0.001 |           0.000 |       100.0 |
| 53          | ldd<r> (1)                   |          0.001 |           0.000 |       100.0 |
| 54          | ldd<r> (2)                   |          0.001 |           0.000 |       100.0 |
| 55          | ldi<r> (1)                   |          0.001 |           0.000 |       100.0 |
| 56          | ldi<r> (2)                   |          0.001 |           0.000 |       100.0 |
| 57          | neg                          |          0.485 |           0.096 |        80.2 |
| 58          | <rrd,rld>                    |          0.264 |           0.052 |        80.3 |
| 59          | <rlca,rrca,rla,rra>          |          0.226 |           0.045 |        80.1 |
| 60          | shf/rot (<ix,iy>+1)          |          0.015 |           0.003 |        80.0 |
| 61          | shf/rot <b,c,d,e,h,l,(hl),a> |          0.348 |           0.069 |        80.2 |
| 62          | <set,res> n,<bcdehl(hl)a>    |          0.346 |           0.068 |        80.3 |
| 63          | <set,res> n,(<ix,iy>+1)      |          0.016 |           0.003 |        81.3 |
| 64          | ld (<ix,iy>+1),<b,c,d,e>     |          0.044 |           0.009 |        79.5 |
| 65          | ld (<ix,iy>+1),<h,l>         |          0.009 |           0.001 |        88.9 |
| 66          | ld (<ix,iy>+1),a             |          0.002 |           0.000 |       100.0 |
| 67          | ld (<bc,de>),a               |          0.003 |           0.000 |       100.0 |
| **Total**   |                              |     **88.158** |      **17.404** |   **80.3%** |
| **Average** |                              |      **1.316** |       **0.260** |   **80.3%** |

### Z80 Performance Benchmark Test Suite

This test suite measures the performance of the Z80 emulator core across various instruction patterns and workloads, demonstrating both throughput (MT/s) and instruction execution rate (MIPS).

**Column descriptions:**
- **Test**: Name of the benchmark test
- **Elapsed (sec)**: Total execution time in seconds
- **T-States**: Total CPU clock cycles executed
- **MT/s**: Million T-States per second (throughput)
- **MIPS**: Million Instructions Per Second

Results before optimization:

| Test             | Elapsed (sec) |      T-States |    MT/s |  MIPS |
|------------------|--------------:|--------------:|--------:|------:|
| ZEXALL           |        13.241 | 8,099,612,806 | 611.700 | 0.755 |
| Instruction Mix  |        11.137 | 6,812,499,998 | 611.676 | 0.449 |
| Memory Intensive |         4.136 | 4,000,039,014 | 967.207 | 0.484 |
| Arithmetic Heavy |        10.093 | 4,781,818,189 | 473.791 | 0.495 |
| Branch Heavy     |         4.114 | 4,000,410,001 | 972.331 | 0.729 |

Results after optimization:

| Test             | Elapsed (sec) | Performance (MIPS) | Speedup (%) |
|------------------|--------------:|-------------------:|------------:|
| ZEXALL           |          0.04 |             240.30 |      555.15 |
| Instruction Mix  |          0.02 |             332.64 |      647.47 |
| Memory Intensive |          0.00 |           48096.58 |      680.46 |
| Arithmetic Heavy |          0.01 |             365.40 |      499.23 |
| Branch Heavy     |          0.00 |            6954.51 |      589.48 |

### Z80 Game Benchmark Test Suite

This test suite is designed to measure and evaluate the performance characteristics of the Z80cpp emulator on real ZX Spectrum games. It provides benchmarks for CPU instruction execution, memory operations, and overall emulation speed to help identify optimization opportunities and track performance improvements across different versions.

**Column descriptions:**
- **Game**: Name of the ZX Spectrum game under test
- **Time (sec)**: Total execution time in seconds
- **T-States**: Total CPU clock cycles executed
- **MT/s**: Million T-States per second (throughput)
- **MIPS**: Million Instructions Per Second

Results before optimization:

| Game          | Time (sec) |      T-States |    MT/s |  MIPS |
|---------------|-----------:|--------------:|--------:|------:|
| Ant Attack    |     10.341 | 5,222,568,303 | 505.046 | 0.484 |
| Arkanoid      |      8.831 | 4,875,000,001 | 552.034 | 0.566 |
| Horace Skiing |      6.890 | 4,000,721,887 | 580.694 | 0.726 |
| Jet Set Willy |      6.740 | 4,000,113,568 | 593.520 | 0.742 |
| Manic Miner   |      9.386 | 8,312,414,602 | 885.635 | 0.533 |
| Pyjamarama    |      5.436 | 4,000,176,409 | 735.807 | 0.920 |

Results after optimization:

| Game          | Time (sec) | Performance (MIPS) | Speedup (%) |
|---------------|-----------:|-------------------:|------------:|
| Ant Attack    |      0.021 |             241.76 |      280.62 |
| Arkanoid      |      0.022 |             224.14 |      312.19 |
| Horace Skiing |      0.012 |             418.42 |      478.34 |
| Jet Set Willy |      0.011 |             442.89 |      506.18 |
| Manic Miner   |      0.011 |             466.08 |      542.15 |
| Pyjamarama    |      0.010 |             493.43 |      563.97 |

### Benchmarks after integrating upstream develop changes

This section measures the performance of the code after integrating the changes from the upstream `develop` branch (per-address breakpoint API, reworked DD/ED/FD instruction decoding, and the `LD (nn),A` / `OUT (n),A` corrections). Both measurements were taken on the same machine and with the same build configuration to isolate the impact of the integration.

**Measurement environment:**
- **Machine**: Apple M4 Max (arm64), macOS 27.3.1
- **Compiler**: Apple clang 21.0.0 (clang-2100.5.3.3)
- **Build**: CMake 4.5.2, Release with Link-Time Optimization and `-march=native`
- **Methodology**: median of 8 runs per test; each table row shows the run closest to the median

Z80 Performance Benchmark Test Suite, before integration (`main` @ f24de99):

| Test             | Elapsed (sec) |   T-States |     MT/s |      MIPS |
|------------------|---------------:|------------:|----------:|-----------:|
| ZEXALL           |         0.040 | 80,857,591 | 2025.089 |   250.451 |
| Instruction Mix  |         0.016 | 34,062,498 | 2147.275 |   315.196 |
| Memory Intensive |         0.000 |     99,034 | 2486.168 | 50208.365 |
| Arithmetic Heavy |         0.014 | 23,909,099 | 1681.026 |   351.545 |
| Branch Heavy     |         0.000 |    890,009 | 1994.418 |  6722.689 |

Z80 Performance Benchmark Test Suite, after integration (upstream `develop` @ 3a4bdf3):

| Test             | Elapsed (sec) |   T-States |     MT/s |      MIPS |
|------------------|---------------:|------------:|----------:|-----------:|
| ZEXALL           |         0.042 | 80,857,591 | 1936.326 |   239.474 |
| Instruction Mix  |         0.016 | 34,062,498 | 2145.568 |   314.946 |
| Memory Intensive |         0.000 |     99,034 | 2494.057 | 50367.684 |
| Arithmetic Heavy |         0.014 | 23,909,099 | 1710.348 |   357.677 |
| Branch Heavy     |         0.000 |    890,009 | 1972.319 |  6648.199 |

Z80 Game Benchmark Test Suite, before integration (`main` @ f24de99):

| Game          | Time (sec) |   T-States |     MT/s |    MIPS |
|---------------|------------:|------------:|----------:|---------:|
| Ant Attack    |       0.010 | 20,313,352 | 2120.078 | 521.844 |
| Arkanoid      |       0.017 | 24,375,008 | 1431.834 | 293.709 |
| Horace Skiing |       0.010 | 20,006,264 | 2037.713 | 509.269 |
| Jet Set Willy |       0.010 | 20,001,064 | 2016.185 | 504.020 |
| Manic Miner   |       0.010 | 20,356,296 | 1975.932 | 485.337 |
| Pyjamarama    |       0.010 | 20,001,660 | 1963.642 | 490.870 |

Z80 Game Benchmark Test Suite, after integration (upstream `develop` @ 3a4bdf3):

| Game          | Time (sec) |   T-States |     MT/s |    MIPS |
|---------------|------------:|------------:|----------:|---------:|
| Ant Attack    |       0.010 | 20,313,352 | 2121.240 | 522.130 |
| Arkanoid      |       0.017 | 24,375,008 | 1416.194 | 290.501 |
| Horace Skiing |       0.010 | 20,006,264 | 1969.848 | 492.308 |
| Jet Set Willy |       0.010 | 20,001,064 | 1958.736 | 489.658 |
| Manic Miner   |       0.010 | 20,356,296 | 2010.010 | 493.707 |
| Pyjamarama    |       0.010 | 20,001,660 | 1976.164 | 494.000 |

The recorded T-State totals are identical before and after the integration for every test. The tables show only one representative value per test, not the measurement ranges, so the claimed overlap in run-to-run variance cannot be verified from the published results. In any case, these historical figures are not a current performance baseline (see the benchmark-harness caveat above).



## References

- [Z80 Instruction Set](https://www.z80.info/zip/z80instr.pdf)
- [ZX Spectrum Technical Specifications](https://www.zxnet.co.uk/faq/specs.html)
- [Z80.info](https://www.z80.info/)
- [ticalc.org Z80 Text Collection](https://www.ticalc.org/pub/text/z80/)
- [Z80 Assembly Guide (.zip)](http://www.ticalc.org/pub/text/z80/z80asmg.zip)
- [ticalc.org Z80 Index](http://www.ticalc.org/pub/text/z80/index.html)
- [Z80 Undocumented (PDF)](http://www.myquest.nl/z80undocumented/z80-documented-v0.91.pdf)
- [The Undocumented Z80 Documented](http://www.ticalc.org/archives/files/fileinfo/128/12883.html)
- [Z80 Undocumented Features](http://www.ticalc.org/archives/files/fileinfo/1/109.html)