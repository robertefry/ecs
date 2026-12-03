
cmake_minimum_required(VERSION 3.21)

CPMAddPackage(
  NAME "Catch2"
  GITHUB_REPOSITORY "catchorg/Catch2"
  GIT_TAG "v3.16.1"
)

CPMAddPackage("gh:catchorg/Catch2@3.16.1")

add_executable(ecs_tests
  test_ecs.cc
  fuzz_ecs.cc
)
target_set_standards(ecs_tests)
target_link_libraries(ecs_tests PRIVATE ecs Catch2::Catch2WithMain)
add_test(NAME ecs_tests COMMAND $<TARGET_FILE:ecs_tests>)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
get_target_property(ECS_TEST_CXX_STANDARD ecs_tests CXX_STANDARD)
string(TOUPPER "${CMAKE_BUILD_TYPE}" ECS_BUILD_TYPE_UPPER)
set(ECS_CONFIG_CXX_FLAGS "${CMAKE_CXX_FLAGS_${ECS_BUILD_TYPE_UPPER}}")
add_test(
  NAME compile_fail_tests
  COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/test_compile_fail.py
    --compiler "${CMAKE_CXX_COMPILER}"
    --frontend "${CMAKE_CXX_COMPILER_FRONTEND_VARIANT}"
    "--compiler-arg1=${CMAKE_CXX_COMPILER_ARG1}"
    --standard "${ECS_TEST_CXX_STANDARD}"
    --extensions "$<TARGET_PROPERTY:ecs_tests,CXX_EXTENSIONS>"
    --include-dir "${PROJECT_SOURCE_DIR}/include"
    "--cxx-flags=${CMAKE_CXX_FLAGS}"
    "--config-cxx-flags=${ECS_CONFIG_CXX_FLAGS}"
)

add_executable(ecs_benchmarks
  bench_ecs.cc
)
target_set_standards(ecs_benchmarks)
target_link_libraries(ecs_benchmarks PRIVATE ecs Catch2::Catch2WithMain)
# add_test(NAME ecs_benchmarks COMMAND $<TARGET_FILE:ecs_benchmarks>)
