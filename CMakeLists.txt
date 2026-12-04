cmake_minimum_required(VERSION 3.25)
project(nn-calculator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

option(NN_VECTORIZE_REPORT
  "GCC: report the loops it could not vectorize, and why" OFF)

add_executable(nn-calculator
  src/commands/help_command.cpp
  src/commands/new_command.cpp
  src/commands/infer_command.cpp
  src/commands/train_command.cpp
  src/main.cpp
  src/network/network.cpp
  src/task/task.cpp
)
target_include_directories(nn-calculator PRIVATE src)

target_compile_options(nn-calculator PRIVATE
  -Wall -Wextra
  -Wdouble-promotion -Wconversion
  -fno-exceptions -fno-rtti
  "$<$<CONFIG:Release>:-march=native;-ffast-math;-fno-finite-math-only>"
  "$<$<CONFIG:Debug,DebugAsan>:-fsanitize=undefined>"
  "$<$<CONFIG:DebugAsan>:-g;-fsanitize=address>"
)
target_link_options(nn-calculator PRIVATE
  "$<$<CONFIG:Debug,DebugAsan>:-fsanitize=undefined>"
  "$<$<CONFIG:DebugAsan>:-fsanitize=address>"
)

if(NN_VECTORIZE_REPORT AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(nn-calculator PRIVATE -fopt-info-vec-missed)
  target_link_options(nn-calculator PRIVATE -fopt-info-vec-missed)
endif()

