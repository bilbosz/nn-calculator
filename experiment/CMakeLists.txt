cmake_minimum_required(VERSION 3.25)
project(calculator-experiment LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_executable(calculator-experiment
  src/calculator_rules.cpp
  src/evaluation.cpp
  src/main.cpp
  src/multiplier_circuit.cpp
  src/network.cpp
  src/options.cpp
  src/task.cpp
)
target_include_directories(calculator-experiment PRIVATE src)

target_compile_options(calculator-experiment PRIVATE
  -Wall -Wextra
  -Wdouble-promotion -Wconversion
  -fno-exceptions -fno-rtti
  "$<$<CONFIG:Release>:-march=native;-ffast-math;-fno-finite-math-only>"
  "$<$<CONFIG:Debug>:-g;-fsanitize=address,undefined>"
)
target_link_options(calculator-experiment PRIVATE
  "$<$<CONFIG:Debug>:-fsanitize=address,undefined>"
)
