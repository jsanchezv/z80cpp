# Misma version que el CMakeLists raíz: ninguna prueba usa funciones exclusivas de CMake 3.25.
cmake_minimum_required(VERSION 3.22.1)

# Prueba de simulación
add_executable(z80_sim_test z80_sim_test.cpp z80_sim_test.h)

target_compile_features(z80_sim_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_sim_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_sim_test PRIVATE z80cpp::z80cpp)
else()
  message(FATAL_ERROR "No z80cpp library target available for z80_sim_test")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/zexall.bin")
  message(FATAL_ERROR "Required ZEXALL fixture not found: ${CMAKE_CURRENT_SOURCE_DIR}/zexall.bin")
endif()
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/zexall.bin" "${CMAKE_CURRENT_BINARY_DIR}/zexall.bin" COPYONLY)

add_test(
  NAME z80_sim_test
  COMMAND z80_sim_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Pruebas de rendimiento
add_executable(z80_benchmark_test z80_benchmark_test.cpp)

target_compile_features(z80_benchmark_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_benchmark_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_benchmark_test PRIVATE z80cpp::z80cpp)
endif()

if(Z80CPP_ENABLE_PERFORMANCE_TESTS)
  add_test(
    NAME z80_benchmark_test
    COMMAND z80_benchmark_test
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
  set_tests_properties(z80_benchmark_test PROPERTIES LABELS "performance")
else()
  message(STATUS "Performance benchmark excluded from CTest; enable with Z80CPP_ENABLE_PERFORMANCE_TESTS=ON")
endif()

# Prueba de prefijos DD/FD encadenados
add_executable(z80_prefix_chain_test z80_prefix_chain_test.cpp)

target_compile_features(z80_prefix_chain_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_prefix_chain_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_prefix_chain_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_prefix_chain_test
  COMMAND z80_prefix_chain_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Prueba de cadena FD y servicio NMI/INT al estilo de nonmi
add_executable(z80_nonmi_chain_test z80_nonmi_chain_test.cpp)

target_compile_features(z80_nonmi_chain_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_nonmi_chain_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_nonmi_chain_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_nonmi_chain_test
  COMMAND z80_nonmi_chain_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba que las señales NMI/INT activadas durante una instrucción esperan a que esta termine antes de iniciar el
# servicio de interrupción.
add_executable(z80_interrupt_timing_test z80_interrupt_timing_test.cpp)

target_compile_features(z80_interrupt_timing_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_interrupt_timing_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_interrupt_timing_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_interrupt_timing_test
  COMMAND z80_interrupt_timing_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba que SCF y CCF conservan los bits no documentados 3 y 5 de F.
add_executable(z80_scf_ccf_flag_preservation_test z80_scf_ccf_flag_preservation_test.cpp)
target_compile_features(z80_scf_ccf_flag_preservation_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_scf_ccf_flag_preservation_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_scf_ccf_flag_preservation_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_scf_ccf_flag_preservation_test
  COMMAND z80_scf_ccf_flag_preservation_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Tests for the reviewed CPU behavior and benchmark harness findings.
add_executable(z80_interrupt_flags_breakpoints_test z80_interrupt_flags_breakpoints_test.cpp)
target_compile_features(z80_interrupt_flags_breakpoints_test PRIVATE cxx_std_14)
target_compile_definitions(z80_interrupt_flags_breakpoints_test PRIVATE WITH_BREAKPOINT_SUPPORT)

if(TARGET z80cpp-static)
  target_link_libraries(z80_interrupt_flags_breakpoints_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_interrupt_flags_breakpoints_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_interrupt_flags_breakpoints_test
  COMMAND z80_interrupt_flags_breakpoints_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(z80_benchmark_accounting_workloads_test z80_benchmark_accounting_workloads_test.cpp)
target_compile_features(z80_benchmark_accounting_workloads_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_benchmark_accounting_workloads_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_benchmark_accounting_workloads_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_benchmark_accounting_workloads_test
  COMMAND z80_benchmark_accounting_workloads_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica los no documentados del registro escondido WZ tras LD (nn),A, OUT (n),A y LD A,(nn).
add_executable(z80_memptr_wz_quirk_test z80_memptr_wz_quirk_test.cpp)
target_compile_features(z80_memptr_wz_quirk_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_memptr_wz_quirk_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_memptr_wz_quirk_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_memptr_wz_quirk_test
  COMMAND z80_memptr_wz_quirk_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica el encadenado DD/FD, el ED final tras prefijo y el reinicio de Q al entrar en DD/FD.
add_executable(z80_prefix_ed_flagq_quirk_test z80_prefix_ed_flagq_quirk_test.cpp)
target_compile_features(z80_prefix_ed_flagq_quirk_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_prefix_ed_flagq_quirk_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_prefix_ed_flagq_quirk_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_prefix_ed_flagq_quirk_test
  COMMAND z80_prefix_ed_flagq_quirk_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba el flag P/V de LD A,I/R cuando un Z80 NMOS acepta una INT.
add_executable(z80_ld_a_ir_interrupt_pv_test z80_ld_a_ir_interrupt_pv_test.cpp)
target_compile_features(z80_ld_a_ir_interrupt_pv_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_ld_a_ir_interrupt_pv_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_ld_a_ir_interrupt_pv_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_ld_a_ir_interrupt_pv_test
  COMMAND z80_ld_a_ir_interrupt_pv_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba que execute() procesa un solo prefijo DD por llamada.
add_executable(z80_unbounded_prefix_chain_yield_test z80_unbounded_prefix_chain_yield_test.cpp)
target_compile_features(z80_unbounded_prefix_chain_yield_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_unbounded_prefix_chain_yield_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_unbounded_prefix_chain_yield_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_unbounded_prefix_chain_yield_test
  COMMAND z80_unbounded_prefix_chain_yield_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica el valor predeterminado y la personalización del byte vectorial en IM 2.
add_executable(z80_interrupt_vector_test z80_interrupt_vector_test.cpp)
target_compile_features(z80_interrupt_vector_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_interrupt_vector_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_interrupt_vector_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_interrupt_vector_test
  COMMAND z80_interrupt_vector_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica que execDone también notifica los ciclos de espera de HALT.
add_executable(z80_halt_exec_done_test z80_halt_exec_done_test.cpp)
target_compile_features(z80_halt_exec_done_test PRIVATE cxx_std_14)
target_compile_definitions(z80_halt_exec_done_test PRIVATE WITH_EXEC_DONE)

if(TARGET z80cpp-static)
  target_link_libraries(z80_halt_exec_done_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_halt_exec_done_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_halt_exec_done_test
  COMMAND z80_halt_exec_done_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Pruebas de rendimiento con juegos (requieren archivos .tap)
file(GLOB TAP_FILES "${CMAKE_CURRENT_SOURCE_DIR}/roms/*.tap")
list(LENGTH TAP_FILES TAP_FILES_COUNT)

add_executable(z80_tap_loader_test z80_tap_loader_test.cpp)
target_compile_features(z80_tap_loader_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_tap_loader_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_tap_loader_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_tap_loader_test
  COMMAND z80_tap_loader_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(z80_game_test z80_game_test.cpp)

target_compile_features(z80_game_test PRIVATE cxx_std_14)

if(TARGET z80cpp-static)
  target_link_libraries(z80_game_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_game_test PRIVATE z80cpp::z80cpp)
endif()

if(TAP_FILES_COUNT GREATER 0)
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/roms DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

  if(Z80CPP_ENABLE_PERFORMANCE_TESTS)
    add_test(
      NAME z80_game_test
      COMMAND z80_game_test ${TAP_FILES}
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(z80_game_test PROPERTIES LABELS "performance")
  endif()
else()
  message(STATUS "No .tap files found in roms directory; z80_game_test will not be registered")
endif()

# ---------------------------------------------------------------------------
# Pruebas de regresión de portabilidad (README: "Usage / Integration -> Portability"). Fijan el contrato de
# compatibilidad para que no se reintroduzcan los fallos con toolchains antiguos, bare-metal o de integración distinta:
#
# * z80_cpp14_portability_test: las cabeceras públicas deben compilar y ejecutarse como C++14, el estándar que anuncia
#   la interfaz exportada.
# * z80_separate_translation_unit_test: Z80<Machine> debe ser utilizable con instanciación explícita en una unidad de
#   traducción separada, sin LTO y con los cuerpos *Impl de la máquina en otra unidad.
# * z80_header_policy_test: las cabeceras públicas no deben forzar el inline ni usar atributos exclusivos de C++17 fuera
#   de las macros de compatibilidad protegidas.
# * z80_build_policy_test: ningún fichero CMake del proyecto puede exigir un CMake superior al suelo documentado, y la
#   interfaz debe anunciar cxx_std_14.
# ---------------------------------------------------------------------------

# Consumidor C++14: se fija explícitamente CXX_STANDARD 14 para comprobar el contrato de compatibilidad de forma
# independiente del estándar predeterminado del proyecto.
add_executable(z80_cpp14_portability_test z80_cpp14_portability_test.cpp)

set_target_properties(
  z80_cpp14_portability_test
  PROPERTIES CXX_STANDARD 14
             CXX_STANDARD_REQUIRED ON
             CXX_EXTENSIONS OFF)

# Diagnóstico ISO estricto en GCC/Clang: las extensiones de C++17 (variables inline, [[nodiscard]], ...) se convierten
# en errores en vez de avisos, así la prueba detecta su reintroducción aunque el compilador las tolerase.
target_compile_options(
  z80_cpp14_portability_test
  PRIVATE $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-pedantic-errors>)

if(TARGET z80cpp-static)
  target_link_libraries(z80_cpp14_portability_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_cpp14_portability_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_cpp14_portability_test
  COMMAND z80_cpp14_portability_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Instanciación explícita entre unidades de traducción sin LTO.
add_executable(
  z80_separate_translation_unit_test
  z80_separate_translation_unit_test.cpp z80_separate_translation_unit_machine.h
  z80_separate_translation_unit_machine.cpp z80_separate_translation_unit_instantiate.cpp)

# El inline forzado entre unidades solo se manifiesta sin LTO: desactivar la IPO del objetivo (anula
# CMAKE_INTERPROCEDURAL_OPTIMIZATION) es parte del contrato que protege esta prueba.
set_target_properties(z80_separate_translation_unit_test PROPERTIES INTERPROCEDURAL_OPTIMIZATION FALSE)

if(TARGET z80cpp-static)
  target_link_libraries(z80_separate_translation_unit_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_separate_translation_unit_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_separate_translation_unit_test
  COMMAND z80_separate_translation_unit_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Escaneo de las cabeceras públicas en busca de política de portabilidad.
add_executable(z80_header_policy_test z80_header_policy_test.cpp)

target_compile_features(z80_header_policy_test PRIVATE cxx_std_14)
target_compile_definitions(z80_header_policy_test PRIVATE Z80CPP_INCLUDE_DIR="${PROJECT_SOURCE_DIR}/include")

add_test(
  NAME z80_header_policy_test
  COMMAND z80_header_policy_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Contrato de build: suelo de versión de CMake y estándar anunciado por la interfaz exportada.
if(NOT TARGET z80cpp)
  message(FATAL_ERROR "No z80cpp interface target available for z80_build_policy_test")
endif()

get_target_property(Z80CPP_INTERFACE_COMPILE_FEATURES z80cpp INTERFACE_COMPILE_FEATURES)
string(REPLACE ";" "," Z80CPP_INTERFACE_COMPILE_FEATURES_CSV "${Z80CPP_INTERFACE_COMPILE_FEATURES}")

add_test(
  NAME z80_build_policy_test
  COMMAND
    ${CMAKE_COMMAND} -DPROJECT_ROOT=${PROJECT_SOURCE_DIR}
    -DINTERFACE_COMPILE_FEATURES=${Z80CPP_INTERFACE_COMPILE_FEATURES_CSV} -P
    ${CMAKE_CURRENT_SOURCE_DIR}/z80_build_policy_test.cmake)

# ---------------------------------------------------------------------------
# Fixture de compilación previa a las pruebas.
#
# El objetivo "test" que generan los generadores Makefile/Ninja solo ejecuta CTest; no construye los ejecutables antes.
# En un directorio de compilación con binarios desactualizados o ausentes, `make test` informaba fallos "Not Run" (o,
# peor, ejecutaba binarios antiguos).
#
# La siguiente prueba reconstruye el árbol de pruebas con cmake --build y el resto de pruebas la exigen mediante
# FIXTURES_REQUIRED: así, un `make test` (o un `ctest` directo, también con selección -R) compila primero los binarios
# obsoletos y siempre prueba binarios actualizados.
#
# z80_build_policy_test queda excluido a propósito: no consume ningún ejecutable y debe poder ejecutarse incluso si la
# compilación está rota.
# ---------------------------------------------------------------------------
add_test(NAME z80_build_test_binaries COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config $<CONFIG>)

set_tests_properties(z80_build_test_binaries PROPERTIES FIXTURES_SETUP z80_build_test_binaries)

get_property(
  Z80CPP_ALL_TESTS
  DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  PROPERTY TESTS)
list(REMOVE_ITEM Z80CPP_ALL_TESTS z80_build_test_binaries z80_build_policy_test)
set_tests_properties(${Z80CPP_ALL_TESTS} PROPERTIES FIXTURES_REQUIRED z80_build_test_binaries)
