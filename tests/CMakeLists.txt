cmake_minimum_required(VERSION 3.14)
project(modengine_vm_tests LANGUAGES C CXX)
enable_testing()
set(MODENGINE_BUILD_APP OFF)
add_subdirectory(.. modengine_root EXCLUDE_FROM_ALL)
add_executable(tinycc_vm_test tinycc_vm_test.cpp)
target_link_libraries(tinycc_vm_test PRIVATE modengine_tinyc_vm)
target_compile_definitions(tinycc_vm_test PRIVATE
  EXAMPLE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../tools/cvm/examples")
add_test(NAME tinycc_vm_test COMMAND tinycc_vm_test)
add_executable(debug_overlay_test debug_overlay_test.cpp)
target_link_libraries(debug_overlay_test PRIVATE modengine_tinyc_vm)
target_compile_definitions(debug_overlay_test PRIVATE
  EXAMPLE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../tools/cvm/examples")
add_test(NAME debug_overlay_test COMMAND debug_overlay_test)

add_executable(vm_benchmark
  vm_benchmark.cpp vm_benchmark_workload.c vm_benchmark_branches.c
  vm_benchmark_memory.c vm_benchmark_floating.c)
target_link_libraries(vm_benchmark PRIVATE modengine_tinyc_vm)
target_compile_definitions(vm_benchmark PRIVATE
  VM_BENCHMARK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  VM_BENCHMARK_BUILD_TYPE="$<CONFIG>")
add_test(NAME vm_benchmark_smoke COMMAND vm_benchmark --iterations 2000 --samples 2 --fuel 1000)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME vm_benchmark_python_smoke
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/vm_benchmark_python.py"
            --binary "$<TARGET_FILE:vm_benchmark>" --iterations 2000 --samples 2 --fuel 1000)
  add_test(NAME vm_benchmark_python_selection
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/vm_benchmark_python.py"
            --binary "$<TARGET_FILE:vm_benchmark>" --workload floating
            --iterations 1 --samples 1 --fuel 37)
  add_test(NAME vm_benchmark_python_comparison
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/vm_benchmark_python_test.py"
            "$<TARGET_FILE:vm_benchmark>")
endif()
