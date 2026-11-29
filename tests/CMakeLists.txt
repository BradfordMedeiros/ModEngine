cmake_minimum_required(VERSION 3.14)
project(modengine_vm_tests LANGUAGES C CXX)
enable_testing()
add_subdirectory(../src/cvm cvm)
add_executable(tinycc_vm_test tinycc_vm_test.cpp)
target_link_libraries(tinycc_vm_test PRIVATE modengine_tinyc_vm)
target_compile_definitions(tinycc_vm_test PRIVATE
  EXAMPLE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../tools/cvm/examples")
add_test(NAME tinycc_vm_test COMMAND tinycc_vm_test)
