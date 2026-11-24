cmake_minimum_required(VERSION 3.25)
project(nn-calculator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(nn-calculator
  src/commands/help_command.cpp
  src/commands/infer_command.cpp
  src/commands/new_command.cpp
  src/main.cpp
  src/network.cpp
  src/task.cpp
)
target_include_directories(nn-calculator PRIVATE src)
target_compile_options(nn-calculator PRIVATE -Wall -Wextra)

