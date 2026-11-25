cmake_minimum_required(VERSION 3.25)
project(nn-calculator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Release: optimize across .cpp files (link-time optimization).
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

# Tuning aid, off by default: cmake -DNN_VECTORIZE_REPORT=ON ...
option(NN_VECTORIZE_REPORT "GCC: report the loops it could not vectorize, and why" OFF)

add_executable(nn-calculator
  src/commands/help_command.cpp
  src/commands/infer_command.cpp
  src/commands/new_command.cpp
  src/main.cpp
  src/network.cpp
  src/task.cpp
)
target_include_directories(nn-calculator PRIVATE src)

# The lists inside $<...> are separated by ';' and quoted: a space would split
# the expression into separate arguments and break it.
target_compile_options(nn-calculator PRIVATE
  -Wall -Wextra
  # float is the scalar type: warn when a value is silently widened to double
  # (x * 0.5) or narrowed with possible loss (double -> float, size_t -> int).
  -Wdouble-promotion -Wconversion
  # The project uses neither exceptions nor inheritance.
  -fno-exceptions -fno-rtti
  # Release: use every instruction of this CPU, and let the compiler reorder
  # float math so sums can be vectorized. -fno-finite-math-only keeps NaN and
  # infinity checks working.
  "$<$<CONFIG:Release>:-march=native;-ffast-math;-fno-finite-math-only>"
  # Debug: stop at out-of-bounds accesses and undefined behaviour.
  "$<$<CONFIG:Debug>:-fsanitize=address,undefined>"
)
target_link_options(nn-calculator PRIVATE
  "$<$<CONFIG:Debug>:-fsanitize=address,undefined>"
)

if(NN_VECTORIZE_REPORT AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  # With link-time optimization the vectorizer runs at link time, so the flag
  # is needed there as well.
  target_compile_options(nn-calculator PRIVATE -fopt-info-vec-missed)
  target_link_options(nn-calculator PRIVATE -fopt-info-vec-missed)
endif()

