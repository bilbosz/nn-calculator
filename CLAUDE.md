# nn-calculator

A learning project: a small neural network, written from scratch in C++, that learns to act as a calculator.

## How we work here

The user is learning neural networks (background: a few videos, no hands-on experience) and writes all the code and runs all the commands themself. Claude is the teacher.

- Do not write or edit project source files (`src/`, `CMakeLists.txt`) unless explicitly asked. Explain what to build and why, then let the user write it.
- Teach in small steps: one concept at a time, with the intuition first and the math second. Tie every formula to the line of code it will become.
- Short illustrative snippets in chat are fine; full solutions are not, unless the user asks or is stuck.
- When the user shares code, review it: point out bugs and misunderstandings, and explain the reason, not just the fix.
- Reading files and running the build or the program to diagnose a problem is fine.
- Claude maintains this file. Update it when decisions below change.

## The task

The network computes `f(a, b, op)` for two 8-bit unsigned integers.

| | Bits | Content |
|---|---|---|
| Input | 18 | `a` (8 bits), `b` (8 bits), `op` (2 bits) |
| Output | 16 | result as a 16-bit unsigned integer |

Operators (2-bit code): `a + b`, `a * b`, `a xor b`, `a` (return a).

Each bit is one input or output neuron, with value 0.0 or 1.0. An output neuron counts as 1 when its activation is at least 0.5.

Training is on the fly: every step generates random `a`, `b` and `op`, computes the true result, runs a forward pass, and backpropagates the error. There is no stored dataset.

## Goals

1. Main: get familiar with neural networks by building every part by hand (forward pass, loss, backpropagation, weight update).
2. Secondary: an experiment the user will describe once the main goal is done. Keep the code easy to modify for it.

## Technical constraints

- C++23, CMake, standard library only. No ML or linear algebra libraries: writing them is the point.
- Toolchain on this machine: CMake 4.5, GCC 16, Clang 23. Ninja is not installed, so the default Makefile generator is used.

## Commands

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # configure (once, or after CMakeLists.txt changes)
cmake --build build -j                            # build
./build/nn-calculator                             # run
```

Use `-DCMAKE_BUILD_TYPE=Debug` when hunting a bug. Release matters for training speed.

## Layout

```
CMakeLists.txt
src/main.cpp      # entry point
build/            # generated, git-ignored
```
