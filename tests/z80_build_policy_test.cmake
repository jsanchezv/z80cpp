# Prueba de regresión del contrato de build (README: "Prerequisites" y "Portability").
#
# Se invoca por CTest con -DPROJECT_ROOT y -DINTERFACE_COMPILE_FEATURES (lista CSV).
#
# Puerta 1: ningún fichero CMake del proyecto puede exigir un CMake superior al suelo documentado (3.22). Los
# consumidores integran la librería con CMake más antiguos (add_subdirectory()/find_package()).
#
# Puerta 2: la interfaz exportada z80cpp debe anunciar cxx_std_14, pues las cabeceras públicas son compatibles con
# C++14.

cmake_minimum_required(VERSION 3.22.1)

set(Z80CPP_MAX_CMAKE_MAJOR 3)
set(Z80CPP_MAX_CMAKE_MINOR 22)

# Misma cobertura que el target lint-cmake del CMakeLists raíz, para que ningún fichero CMake del proyecto (raíz,
# cmake/, docs/ o tests/) pueda elevar el suelo de versión sin ser detectado.
set(Z80CPP_POLICY_FILES "${PROJECT_ROOT}/CMakeLists.txt" "${PROJECT_ROOT}/tests/CMakeLists.txt")
file(
  GLOB
  Z80CPP_EXTRA_CMAKE_FILES
  "${PROJECT_ROOT}/*.cmake"
  "${PROJECT_ROOT}/cmake/*"
  "${PROJECT_ROOT}/docs/CMakeLists.txt"
  "${PROJECT_ROOT}/docs/*.cmake"
  "${PROJECT_ROOT}/tests/*.cmake")
list(APPEND Z80CPP_POLICY_FILES ${Z80CPP_EXTRA_CMAKE_FILES})

foreach(Z80CPP_POLICY_FILE IN LISTS Z80CPP_POLICY_FILES)
  if(NOT EXISTS "${Z80CPP_POLICY_FILE}")
    continue()
  endif()

  file(READ "${Z80CPP_POLICY_FILE}" Z80CPP_FILE_CONTENT)
  if(NOT Z80CPP_FILE_CONTENT MATCHES "cmake_minimum_required\\(VERSION ([0-9]+)\\.([0-9]+)")
    continue()
  endif()

  set(Z80CPP_REQUIRED_MAJOR "${CMAKE_MATCH_1}")
  set(Z80CPP_REQUIRED_MINOR "${CMAKE_MATCH_2}")
  if(Z80CPP_REQUIRED_MAJOR GREATER Z80CPP_MAX_CMAKE_MAJOR OR (Z80CPP_REQUIRED_MAJOR EQUAL Z80CPP_MAX_CMAKE_MAJOR
                                                              AND Z80CPP_REQUIRED_MINOR GREATER Z80CPP_MAX_CMAKE_MINOR))
    message(
      FATAL_ERROR
        "${Z80CPP_POLICY_FILE} exige CMake ${CMAKE_MATCH_1}.${CMAKE_MATCH_2}, por encima del suelo documentado "
        "${Z80CPP_MAX_CMAKE_MAJOR}.${Z80CPP_MAX_CMAKE_MINOR} (README: Prerequisites). Bajar el requisito o "
        "actualizar el suelo documentado de forma consciente; un toolchain antiguo o bare-metal no debe "
        "quedarse fuera por la comprobación de versión.")
  endif()
  message(STATUS "CMake floor OK: ${Z80CPP_POLICY_FILE} requiere ${CMAKE_MATCH_1}.${CMAKE_MATCH_2}")
endforeach()

if(NOT "${INTERFACE_COMPILE_FEATURES}" MATCHES "(^|,)cxx_std_14(,|$)")
  message(FATAL_ERROR "La interfaz z80cpp debe anunciar cxx_std_14 (las cabeceras públicas son compatibles con C++14); "
                      "recibido: '${INTERFACE_COMPILE_FEATURES}'.")
endif()
message(STATUS "La interfaz z80cpp anuncia cxx_std_14")

file(READ "${PROJECT_ROOT}/CMakeLists.txt" Z80CPP_ROOT_CMAKE_CONTENT)
string(REGEX MATCHALL "if\\(Z80CPP_NATIVE_ARCH AND NOT CMAKE_CROSSCOMPILING\\)" Z80CPP_NATIVE_ARCH_GUARDS
             "${Z80CPP_ROOT_CMAKE_CONTENT}")
list(LENGTH Z80CPP_NATIVE_ARCH_GUARDS Z80CPP_NATIVE_ARCH_GUARD_COUNT)
if(NOT Z80CPP_NATIVE_ARCH_GUARD_COUNT EQUAL 2)
  message(FATAL_ERROR "GCC and Clang native architecture flags must both be disabled when cross-compiling.")
endif()

file(READ "${PROJECT_ROOT}/tests/CMakeLists.txt" Z80CPP_TEST_CMAKE_CONTENT)
if(Z80CPP_TEST_CMAKE_CONTENT MATCHES "\\$<TARGET_FILE:")
  message(FATAL_ERROR "CTest executables must be named as targets so CMake can prepend CROSSCOMPILING_EMULATOR.")
endif()
message(STATUS "Test commands preserve CMake cross-compilation emulator support")
