cmake_minimum_required(VERSION 3.25.1)

# Prueba de simulación
add_executable(z80_sim_test z80_sim_test.cpp z80_sim_test.h)

target_compile_features(z80_sim_test PRIVATE cxx_std_17)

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
  COMMAND $<TARGET_FILE:z80_sim_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Pruebas de rendimiento
add_executable(z80_benchmark_test z80_benchmark_test.cpp)

target_compile_features(z80_benchmark_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_benchmark_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_benchmark_test PRIVATE z80cpp::z80cpp)
endif()

if(Z80CPP_ENABLE_PERFORMANCE_TESTS)
  add_test(
    NAME z80_benchmark_test
    COMMAND $<TARGET_FILE:z80_benchmark_test>
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
  set_tests_properties(z80_benchmark_test PROPERTIES LABELS "performance")
else()
  message(STATUS "Performance benchmark excluded from CTest; enable with Z80CPP_ENABLE_PERFORMANCE_TESTS=ON")
endif()

# Prueba de prefijos DD/FD encadenados
add_executable(z80_prefix_chain_test z80_prefix_chain_test.cpp)

target_compile_features(z80_prefix_chain_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_prefix_chain_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_prefix_chain_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_prefix_chain_test
  COMMAND $<TARGET_FILE:z80_prefix_chain_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Prueba de cadena FD y servicio NMI/INT al estilo de nonmi
add_executable(z80_nonmi_chain_test z80_nonmi_chain_test.cpp)

target_compile_features(z80_nonmi_chain_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_nonmi_chain_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_nonmi_chain_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_nonmi_chain_test
  COMMAND $<TARGET_FILE:z80_nonmi_chain_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba que las señales NMI/INT activadas durante una instrucción esperan a que esta termine antes de iniciar el
# servicio de interrupción.
add_executable(z80_interrupt_timing_test z80_interrupt_timing_test.cpp)

target_compile_features(z80_interrupt_timing_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_interrupt_timing_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_interrupt_timing_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_interrupt_timing_test
  COMMAND $<TARGET_FILE:z80_interrupt_timing_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba que SCF y CCF conservan los bits no documentados 3 y 5 de F.
add_executable(z80_scf_ccf_flag_preservation_test z80_scf_ccf_flag_preservation_test.cpp)
target_compile_features(z80_scf_ccf_flag_preservation_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_scf_ccf_flag_preservation_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_scf_ccf_flag_preservation_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_scf_ccf_flag_preservation_test
  COMMAND $<TARGET_FILE:z80_scf_ccf_flag_preservation_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica los no documentados del registro escondido WZ tras LD (nn),A, OUT (n),A y LD A,(nn).
add_executable(z80_memptr_wz_quirk_test z80_memptr_wz_quirk_test.cpp)
target_compile_features(z80_memptr_wz_quirk_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_memptr_wz_quirk_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_memptr_wz_quirk_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_memptr_wz_quirk_test
  COMMAND $<TARGET_FILE:z80_memptr_wz_quirk_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica el encadenado DD/FD, el ED final tras prefijo y el reinicio de Q al entrar en DD/FD.
add_executable(z80_prefix_ed_flagq_quirk_test z80_prefix_ed_flagq_quirk_test.cpp)
target_compile_features(z80_prefix_ed_flagq_quirk_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_prefix_ed_flagq_quirk_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_prefix_ed_flagq_quirk_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_prefix_ed_flagq_quirk_test
  COMMAND $<TARGET_FILE:z80_prefix_ed_flagq_quirk_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba el flag P/V de LD A,I/R cuando un Z80 NMOS acepta una INT.
add_executable(z80_ld_a_ir_interrupt_pv_test z80_ld_a_ir_interrupt_pv_test.cpp)
target_compile_features(z80_ld_a_ir_interrupt_pv_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_ld_a_ir_interrupt_pv_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_ld_a_ir_interrupt_pv_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_ld_a_ir_interrupt_pv_test
  COMMAND $<TARGET_FILE:z80_ld_a_ir_interrupt_pv_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Comprueba que execute() procesa un solo prefijo DD por llamada.
add_executable(z80_unbounded_prefix_chain_yield_test z80_unbounded_prefix_chain_yield_test.cpp)
target_compile_features(z80_unbounded_prefix_chain_yield_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_unbounded_prefix_chain_yield_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_unbounded_prefix_chain_yield_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_unbounded_prefix_chain_yield_test
  COMMAND $<TARGET_FILE:z80_unbounded_prefix_chain_yield_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica el valor predeterminado y la personalización del byte vectorial en IM 2.
add_executable(z80_interrupt_vector_test z80_interrupt_vector_test.cpp)
target_compile_features(z80_interrupt_vector_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_interrupt_vector_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_interrupt_vector_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_interrupt_vector_test
  COMMAND $<TARGET_FILE:z80_interrupt_vector_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Verifica que execDone también notifica los ciclos de espera de HALT.
add_executable(z80_halt_exec_done_test z80_halt_exec_done_test.cpp)
target_compile_features(z80_halt_exec_done_test PRIVATE cxx_std_17)
target_compile_definitions(z80_halt_exec_done_test PRIVATE WITH_EXEC_DONE)

if(TARGET z80cpp-static)
  target_link_libraries(z80_halt_exec_done_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_halt_exec_done_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_halt_exec_done_test
  COMMAND $<TARGET_FILE:z80_halt_exec_done_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Pruebas de rendimiento con juegos (requieren archivos .tap)
file(GLOB TAP_FILES "${CMAKE_CURRENT_SOURCE_DIR}/roms/*.tap")
list(LENGTH TAP_FILES TAP_FILES_COUNT)

add_executable(z80_tap_loader_test z80_tap_loader_test.cpp)
target_compile_features(z80_tap_loader_test PRIVATE cxx_std_17)

if(TARGET z80cpp-static)
  target_link_libraries(z80_tap_loader_test PRIVATE z80cpp::z80cpp-static)
elseif(TARGET z80cpp)
  target_link_libraries(z80_tap_loader_test PRIVATE z80cpp::z80cpp)
endif()

add_test(
  NAME z80_tap_loader_test
  COMMAND $<TARGET_FILE:z80_tap_loader_test>
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(z80_game_test z80_game_test.cpp)

target_compile_features(z80_game_test PRIVATE cxx_std_17)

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
      COMMAND $<TARGET_FILE:z80_game_test>
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(z80_game_test PROPERTIES LABELS "performance")
  endif()
else()
  message(STATUS "No .tap files found in roms directory; z80_game_test will not be registered")
endif()
