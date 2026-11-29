include(FetchContent)

FetchContent_Declare(modengine_tinycc
  GIT_REPOSITORY https://github.com/TinyCC/tinycc.git
  GIT_TAG 79ba990875c3c316f8cd06672896063e38f40887)
FetchContent_Declare(modengine_libriscv
  GIT_REPOSITORY https://github.com/fwsGonzo/libriscv.git
  GIT_TAG 1c2860f6108fb7678fee139a71b2067d60a9e1ed)

FetchContent_MakeAvailable(modengine_tinycc)

set(RISCV_BINARY_TRANSLATION OFF CACHE BOOL "" FORCE)
set(RISCV_32I OFF CACHE BOOL "" FORCE)
set(RISCV_128I OFF CACHE BOOL "" FORCE)
set(RISCV_EXT_V OFF CACHE BOOL "" FORCE)
set(RISCV_FLAT_RW_ARENA OFF CACHE BOOL "" FORCE)
set(RISCV_THREADED OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(modengine_libriscv)

configure_file(tinycc_config.h.in "${CMAKE_CURRENT_BINARY_DIR}/config.h" COPYONLY)
set(MODENGINE_GUEST_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/cvm/include")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${MODENGINE_GUEST_INCLUDE_DIR}/modengine.h"
  "${MODENGINE_GUEST_INCLUDE_DIR}/modengine_api.def")
file(READ "${MODENGINE_GUEST_INCLUDE_DIR}/modengine.h" MODENGINE_GUEST_HEADER)
file(READ "${MODENGINE_GUEST_INCLUDE_DIR}/modengine_api.def" MODENGINE_GUEST_DEFINITIONS)
configure_file(embedded_api.h.in "${CMAKE_CURRENT_BINARY_DIR}/embedded_api.h" @ONLY)

add_executable(modengine_tcc_predefs "${modengine_tinycc_SOURCE_DIR}/conftest.c")
target_compile_definitions(modengine_tcc_predefs PRIVATE C2STR)
add_custom_command(
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/tccdefs_.h"
  COMMAND modengine_tcc_predefs "${modengine_tinycc_SOURCE_DIR}/include/tccdefs.h"
          "${CMAKE_CURRENT_BINARY_DIR}/tccdefs_.h"
  DEPENDS modengine_tcc_predefs "${modengine_tinycc_SOURCE_DIR}/include/tccdefs.h"
  VERBATIM)
add_library(modengine_tcc SHARED
  "${CMAKE_CURRENT_BINARY_DIR}/tccdefs_.h"
  "${modengine_tinycc_SOURCE_DIR}/libtcc.c"
  "${modengine_tinycc_SOURCE_DIR}/tccpp.c"
  "${modengine_tinycc_SOURCE_DIR}/tccgen.c"
  "${modengine_tinycc_SOURCE_DIR}/tccdbg.c"
  "${modengine_tinycc_SOURCE_DIR}/tccelf.c"
  "${modengine_tinycc_SOURCE_DIR}/tccasm.c"
  "${modengine_tinycc_SOURCE_DIR}/tccrun.c"
  "${modengine_tinycc_SOURCE_DIR}/riscv64-gen.c"
  "${modengine_tinycc_SOURCE_DIR}/riscv64-link.c"
  "${modengine_tinycc_SOURCE_DIR}/riscv64-asm.c")
target_include_directories(modengine_tcc PRIVATE "${modengine_tinycc_SOURCE_DIR}"
  "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(modengine_tcc PRIVATE ONE_SOURCE=0)
target_link_libraries(modengine_tcc PRIVATE ${CMAKE_DL_LIBS} m)

add_library(modengine_tinyc_vm STATIC tinycc_compiler.cpp riscv_vm.cpp)
target_compile_features(modengine_tinyc_vm PUBLIC cxx_std_17)
target_include_directories(modengine_tinyc_vm PRIVATE "${modengine_tinycc_SOURCE_DIR}"
  "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(modengine_tinyc_vm PRIVATE modengine_tcc riscv)
