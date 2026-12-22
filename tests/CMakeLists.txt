
cmake_minimum_required(VERSION 3.21)

CPMAddPackage(
  NAME "Catch2"
  GITHUB_REPOSITORY "catchorg/Catch2"
  GIT_TAG "v3.16.1"
)

set(ECS_SANITISERS
  address,undefined
  thread,undefined
  # memory,undefined
)

set(ECS_TEST_SOURCES
  test_ecs.cc
  test_entity.cc
  test_scheduler.cc
  test_type_id.cc
  test_type_set.cc
  test_resource.cc
  fuzz_ecs.cc
)

foreach(test_source IN LISTS ECS_TEST_SOURCES)

  get_filename_component(test_name "${test_source}" NAME_WE)
  add_executable("${test_name}" "${test_source}")
  target_set_standards("${test_name}")

  target_link_libraries("${test_name}" PRIVATE ecs Catch2::Catch2WithMain)
  add_test(NAME "${test_name}" COMMAND $<TARGET_FILE:${test_name}>)

  foreach(sanitizer IN LISTS ECS_SANITISERS)

    string(REPLACE "," "_" sanitizer_suffix "${sanitizer}")
    set(sanitized_test_name "${test_name}_${sanitizer_suffix}")
    add_executable("${sanitized_test_name}" "${test_source}")
    target_set_standards("${sanitized_test_name}")

    target_link_libraries("${sanitized_test_name}" PRIVATE ecs Catch2::Catch2WithMain)
    target_compile_options("${sanitized_test_name}" PRIVATE
      "-fsanitize=${sanitizer}"
      -fno-omit-frame-pointer
    )
    target_link_options("${sanitized_test_name}" PRIVATE "-fsanitize=${sanitizer}")
    add_test(NAME "${sanitized_test_name}" COMMAND $<TARGET_FILE:${sanitized_test_name}>)

  endforeach()

endforeach()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
get_target_property(ECS_TEST_CXX_STANDARD test_ecs CXX_STANDARD)
string(TOUPPER "${CMAKE_BUILD_TYPE}" ECS_BUILD_TYPE_UPPER)
set(ECS_CONFIG_CXX_FLAGS "${CMAKE_CXX_FLAGS_${ECS_BUILD_TYPE_UPPER}}")
add_test(
  NAME test_failure_modes
  COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/test_compile_fail.py
    --compiler "${CMAKE_CXX_COMPILER}"
    --frontend "${CMAKE_CXX_COMPILER_FRONTEND_VARIANT}"
    "--compiler-arg1=${CMAKE_CXX_COMPILER_ARG1}"
    --standard "${ECS_TEST_CXX_STANDARD}"
    --extensions "$<TARGET_PROPERTY:test_ecs,CXX_EXTENSIONS>"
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
