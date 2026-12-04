# nn-calculator

A learning project: a small neural network, written from scratch in C++, that learns to act as a calculator.

## How we work here

The user is learning neural networks (background: a few videos, no hands-on experience) and writes all the code and runs all the commands themself. Claude is the teacher.

- Do not write or edit project source files (`src/`, `CMakeLists.txt`) unless explicitly asked. Explain what to build and why, then let the user write it.
- Teach in small steps: one concept at a time, with the intuition first and the math second. Tie every formula to the line of code it will become.
- Lessons are interactive and very simple (the user, 2026-12-01): one idea per message. Present the simplest idea first, show on a tiny example with numbers why it fails, then the fix. End with one question for the user and wait for the answer before the next idea. Do not give a road map of several steps in one message.
- Name things concretely in lessons. Earlier explanations left unclear which layer "previous" means, that every layer's connections get slopes, and that neuron values do not change during the backward pass.
- Do not hand over a spec of what to write (function lists, signatures, types, layouts). Name the goal and the concept, raise the questions the design has to answer, and let the user work out the design. Give specifics only when asked or when the user is stuck.
- Short illustrative snippets in chat are fine; full solutions are not, unless the user asks or is stuck.
- When the user shares code, review it: point out bugs and misunderstandings, and explain the reason, not just the fix.
- Reading files and running the build or the program to diagnose a problem is fine.
- Claude maintains this file. Update it when decisions below change.

### What Claude has written

Everything here was written at the user's explicit request. The rest of the source is the user's.

| Date | What |
|---|---|
| 2026-11-18 | `load`, the error structs, the error messages, and the part of `main` that prints them |
| 2026-11-23 | The body of `NewCommand::run` |
| 2026-11-25 | The compiler flags in `CMakeLists.txt` |
| 2026-11-26 | The DebugAsan build type (the names and the split are the user's) |
| 2026-11-26 | The `<Space>mr` / `<Space>mb` / `<Space>md` keys in `cmake.lua` |
| 2026-12-04 | Everything under `experiment/`: the calculator experiment, as a reference the user asked for, its calculator with eight commands, and its second task with two calculators |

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
2. Secondary: an experiment on top of the plain network. An exact calculator sits in a middle layer, next to ordinary neurons, and the network learns to use it without a gate and without a helper loss. (the user's idea, 2026-12-03)

The user opened the discussion on 2026-12-03. On 2026-12-04 the user asked Claude to write the experiment and test the backward rules, "as a reference if I will want to learn it later on". The user has not built their own version.

- **`experiment/`** is that reference: its own program and build, written and run by Claude. It shares no code with `src/`.
- **`EXPERIMENT.md`** holds the idea, the results, what was not tested and the earlier discussion. Read it before continuing, and keep it current.
- **The result in one line:** the calculator is learned and used (multiply from 4% to 99% of answers right) with the flip rule that keeps direction and strength, a starting wiring from the calculator's output to the answer, and multiplication trained first. Every direction-only rule failed.
- **Eight commands** (`+ − × / and or not off`, the user, 2026-12-04; `off` replaced `nand`): the network did not learn to pick a command by itself, and kept the right commands after a helper phase. The three forms of `off` made no difference. Part 8 of `EXPERIMENT.md`.
- **Two calculators in a row** (the user asked for a more ambitious task with more calculators and suggested the zeros of a polynomial, 2026-12-04; `a·x + b` as the step before it is Claude's proposal, which the user accepted): a multiplier and then an adder. Nothing was learned from random weights. With a helper phase for the adder alone (20,000 steps) both worked in 8 of 8 runs. The flip rule does not find an adder, even alone. Part 9 of `EXPERIMENT.md`.
- **The zeros of a polynomial are still open.** The user's suggestion has not been built. Do not present part 9 as that.
- **Section 9 of `TODO.md`** lists what the runs answered and what is open.
- **Numbers in `EXPERIMENT.md` come from runs.** When adding a claim, measure it first, or mark it as Claude's reading.
- **After changing code in `experiment/`, run every job file again.** The Release build uses `-ffast-math`, so a recompile can change the rounding and with it single runs, even in code paths that were not touched. Update the stored results and any number in `EXPERIMENT.md` that moved.
- **The earlier idea is dropped:** a calculator behind a learned gate, with four heads and a helper loss, described in `CHAT.md`. The user called it not interesting and had the file removed (2026-12-03). Do not bring it back.
- **Experiment lessons follow the same rules as the others:** one idea per message, a tiny example with numbers, one question at the end, and the user works out the design. The reference is there to check against and to read, not to copy from.
- **The plain network is not shaped for it.** The rule from 2026-12-01 stands until the user decides to build the experiment in `src/`: design the plain network for the plain network alone, and do not raise the experiment in reviews of that code.

## Technical constraints

- **Language and libraries:** C++23, CMake, standard library only. No ML or linear algebra libraries: writing them is the point.
- **No exceptions, no RTTI:** the project uses neither exceptions nor inheritance, and is built with `-fno-exceptions -fno-rtti` (the user's choice). So no `throw`, `try`, `catch`, `dynamic_cast` or `typeid` in project code, and do not suggest them. Calling `.value()` on an empty `std::expected` or `std::optional` aborts instead of throwing.
- **Includes:** `src/` is the include root (`target_include_directories`). Every project include is written relative to it (`"network/network.hpp"`, `"commands/exit_code.hpp"`), never relative to the including file and never with `..`. (the user's choice, 2026-11-23)
- **Toolchain on this machine:** CMake 4.5, GCC 16, Clang 23. Ninja is not installed, so the default Makefile generator is used.

### No comments

No comments in `src/` or in `CMakeLists.txt`: the code has to speak for itself. (the user's rule, 2026-11-25)

- The only exception is a gotcha: behaviour that is unexpected and whose root cause cannot be fixed here, such as the `'\r'` that `std::getline` leaves at the end of a line with Windows line endings.
- The bar is high: the behaviour has to be really strange, not merely a detail a reader might not know.
- These do not qualify: how a well-known format or tool works (CMake generator expressions, where a flag has to go under link-time optimization), what the code does, why a design was chosen.
- When in doubt, no comment.
- Claude adds no other comments to code it writes on request, and does not suggest them in reviews.

## Building and running

The user builds and runs from Neovim (LazyVim) with cmake-tools.nvim, which uses its default build directory `out/<BuildType>`.

| Key | Command |
|---|---|
| `<Space>mr` | `:CMakeRun` |
| `<Space>mb` | `:CMakeBuild` |
| `<Space>md` | `:CMakeDebug` |

The shell equivalent:

```sh
cmake -S . -B out/DebugAsan -DCMAKE_BUILD_TYPE=DebugAsan   # configure (once, or after CMakeLists.txt changes)
cmake --build out/DebugAsan -j                              # build
./out/DebugAsan/nn-calculator                               # run
```

### Build types

`:CMakeSelectBuildType` offers four build types, read from `cmake-variants.json`. Each has its own directory under `out/`; in the shell each is `-DCMAKE_BUILD_TYPE=<name>` with `-B out/<name>`.

| Build type | Flags on top of the common ones | Use |
|---|---|---|
| DebugAsan | `-g -fsanitize=address,undefined` | The everyday build, and the default when nothing has been selected. `:CMakeDebug` refuses it and asks for another build type. |
| Debug | `-fsanitize=undefined` | Sessions in the debugger (`:CMakeDebug`). |
| RelWithDebInfo | CMake's own flags, no sanitizers | Optimized, with debug information. |
| Release | `-march=native`, link-time optimization, `-ffast-math -fno-finite-math-only` | When training speed matters. |

- **Common flags, all builds:** `-Wall -Wextra -Wdouble-promotion -Wconversion -fno-exceptions -fno-rtti`. (2026-11-25)
- **Release:** `-fno-finite-math-only` keeps NaN and infinity checks working. Float results can differ in the last bits between Debug and Release.
- **DebugAsan** is a build type of this project, not one of CMake's. (the user's names and split, 2026-11-26)
- **Vectorization report:** `-DNN_VECTORIZE_REPORT=ON` (GCC only, off by default) adds `-fopt-info-vec-missed`: the loops the compiler could not vectorize, and why. The output is long; filter it by file name.

### Speed of views

Measured 2026-12-02 on a scratch copy of the forward pass (GCC 16, this machine). The user asked for this, to know what the views cost.

- **Outer loops** (over layers, over the neurons of a layer): views cost nothing in Release.
- **Innermost loop** (over the weights of one neuron): `zip` and `zip_transform` are not vectorized. The zip iterator ends when either of its ranges ends, so the loop has two exits and GCC reports "unsupported control flow in loop". A loop with one counter, `std::inner_product` or `std::transform_reduce` is vectorized and ran about 3 times faster (770 against 2,270 ns per forward pass).
- **`-ffast-math` is needed too:** without it the compiler may not reorder a float sum, and no version is vectorized.
- **Unoptimized builds:** the forward pass as written takes about 1.8 ms in DebugAsan, about 100 times longer than with plain index loops. Training runs belong in Release.
- The code has not been changed for this. The item is in section 8 of `TODO.md`.

### Build gotchas

- **Wrong values in the debugger:** when the user reports odd values seen in the debugger, first ask which build type is selected. With the address sanitizer, GCC 16 describes local variables to the debugger as an offset from a register that the code sometimes reuses, so the debugger at times shows wrong values for locals (seen as an all-zero `neurons` array in `infer` while the memory was right). This is why Debug and DebugAsan are separate builds.
- **Why the debugger-safe build is the one named Debug:** `:CMakeDebug` refuses any `CMAKE_BUILD_TYPE` other than `Debug` and `RelWithDebInfo`.
- **Out-of-range access without the address sanitizer:** GCC 16's standard library still stops on an out-of-range index into a `std::array` or `std::span` in unoptimized builds. Going past the end through a pointer or iterator is only caught by the address sanitizer.
- **`cmake-variants.json`:** the key of each choice has to equal its `short` name, because cmake-tools names the build directory after the key before a type is picked and after the `short` name once one is.
- **clangd** only searches the project root and `build/` for `compile_commands.json`, not `out/`. It relies on the link cmake-tools places in the project root; without it clangd reports false errors such as `no member named 'println' in namespace 'std'`.

## Editor (Neovim / LazyVim)

The user is also new to Neovim and will ask about it throughout: keys, plugins, configuration. Answer these directly, with the key or command first and a line or two of context. These are not part of the "let the user work it out" teaching rule.

- Neovim 0.12 with LazyVim. On 0.12 the old `:LspInfo`-style commands are gone; use `:checkhealth vim.lsp` or the built-in `:lsp`.
- The explorer and pickers are Snacks (LazyVim's default). The explorer has its own single-letter keys, so global `<Space>` shortcuts only work from a code window.
- Enabled extras: `lang.clangd`, `lang.cmake`, `lang.json`, `ai.claudecode`.
- User config in `~/.config/nvim/lua/plugins/`: `claudecode.lua` (loads claudecode.nvim at startup so `/ide` can connect) and `cmake.lua` (the `<Space>mr` / `<Space>mb` / `<Space>md` keys).
- Plugin sources are in `~/.local/share/nvim/lazy/`. Check them before stating a key or default; LazyVim and its plugins change often.
- When `/ide` is connected, the editor's diagnostics and open file are visible. The connection drops whenever nvim restarts, and the user has to run `/ide` again.
- The user prefers not to use arrow keys or the mouse.

## Design decisions (the user's)

Each decision ends with who made it and when, where that is known.

### Basics

- The scalar type is `float`, behind one alias, for neuron values, weights and biases.
- Bit order is lowest bit first, for `a`, `b`, `op` and the result.
- Only weights and biases are permanent. Neuron values are working memory for one example.
- The network gets its own random generator and seed, separate from the one for training examples.
- Every layer after the input uses the sigmoid as its activation function for now. Other choices are left for section 8 of `TODO.md`. (2026-11-29)

### Compile-time sizes

Layer sizes are known at compile time (`std::array`, `constexpr` counts), and positions are found by index arithmetic. The user weighed this against `std::vector` with run-time sizes and chose compile time on purpose, to see how fast the network can be made, accepting that a different shape means recompiling. Do not steer back to `std::vector`. (2026-11-18)

### Network arrays

All of this is in `network/network_layout.hpp`.

- **Ownership:** `Network` owns two flat arrays, biases and weights. The neuron values of all layers live in one local array inside `infer`. (the user's choice, 2026-11-26)
- **`Layout<N>`:** neurons, biases and weights each have a layout constant (`NEURONS_LAYOUT`, `BIASES_LAYOUT`, `WEIGHTS_LAYOUT`), made by `make_layout` from an array of block sizes. It holds the sizes, the total count and the start and end position of each block. It checks itself at compile time: `std::abort` in a `constexpr` function stops the compiler. (the user's design, 2026-11-27)
- **`Layered<LAYOUT>`:** the flat arrays themselves (`Neurons`, `Biases`, `Weights`). A struct with the layout as its template argument and the array as its public member `values`, so each array's type carries its layout. (the user's design, 2026-11-27)
- **`create_layers()`:** a member of `Layered` (C++23 explicit object parameter) that returns one `LayerSpan` per block, const or not to match the object. The spans point into the object and are made where they are used, never stored.
- **`Layers<T>`:** the array of `LayerSpan`s that `create_layers()` returns. It is declared outside the struct, next to `LayerSpan`, so a function parameter reads `Layers<const Weights &>`. It gets the number of layers from the static member `Layered::LAYER_COUNT`. (the user's, 2026-11-29)
- **`AnyLayered`:** a concept for "some `Layered<...>`, const or reference included". The user wrote it as an exercise; it restricts `LayerSpan` and `Layers`.
- **Weight order inside one block:** weights are grouped by the neuron they go into. There is one run per neuron of the later layer, each as long as the earlier layer, so the weights of later-layer neuron `j` start at `j * earlier size`. `infer` cuts the block into these runs with `std::views::chunk`. (decided 2026-11-29, on Claude's recommendation)

### Forward and backward pass

- Both are free functions in `network/network.cpp` that take the arrays as `const Layers<...> &`. The forward pass asks for read-only biases and weights, the backward pass for writable ones. (2026-11-29)
- An array of writable spans does not convert to an array of read-only spans, so `train` makes a second, read-only set with `std::as_const(_biases).create_layers()`.
- `Network::train` takes the stop flag from its caller as `const std::atomic_bool &`. The flag is not a member, because an atomic member made `Network` impossible to move and a signal handler could not reach it there. (2026-11-29)
- The loss is half the sum of squared differences between the output neurons and their targets, so the slope of an output neuron is `neuron - target`. `get_loss` computes the loss from those output slopes, so it has to run before they are changed. (the user's, 2026-12-01)
- Slopes live in `Slopes`, a layered array with one slot per neuron that has something feeding it (the same shape as the biases, and for now the same type as `Biases`). It is working memory, created in `train` next to the neuron values. (the user's, 2026-12-01)
- The backward pass is finished and training learns. (the user, 2026-12-03)
  - It walks the layers from last to first and changes each bias and weight in place, one example per step, with the fixed `LEARNING_RATE` of 0.1.
  - A weight passes its slope on to the earlier layer before it is changed.
  - Nothing reports progress: `get_loss` is not called for now (`[[maybe_unused]]`).
- First result, as the user saw it (2026-12-03): add, xor and copy are learned well, multiply only on the outermost answer bits. There are no measured numbers yet, because `eval` is not written.

### Network file

- Binary, in the machine's native layout. The file is not meant to move between machines.
- Header: `sizeof` scalar, layer count, neurons per layer, each a native `std::size_t`. This replaced the earlier `std::uint32_t` plan: native sizes are treated the same way as native byte order. (decided 2026-11-18)
- Body: all biases, then all weights, as raw arrays.
- There is no endianness marker, for the same reason. A byte-swapped file is still refused, because its first field would not read as the scalar size. (dropped by the user, 2026-11-18)
- The seed is not stored in the file. The weights are, and resuming training exactly would need the training generator's state, which is deferred. (decided 2026-11-18)

### Errors and exit codes

- `Network` is created only through static functions (`create`, `load`); its constructor is private.
- `load` and `save` each return `std::expected` with their own error type. Each error type is a `std::variant` listing only the failures that function can produce, with one struct per kind of failure, each holding its own context values. The user chose this over a code plus generic fields. (2026-11-18)
- The error structs are plain aggregates with public fields, in `network/network_error.hpp`. Each has a `to_string` overload, defined in `network/network.cpp`, and one template `to_string` handles any of the variants through `std::visit`.
- The command that hit the error prints the message to `stderr` and returns a named exit code, which `main` passes on.
- Exit codes are `nn::ExitCode`, in `commands/exit_code.hpp`. (renumbered by the user, 2026-11-22)

| Code | Meaning |
|---|---|
| 0 | Success |
| 1 | Unknown: kept for unexpected or undefined failures, following the common convention |
| 2 | Usage error |
| 3 | Save failed |
| 4 | Load failed |

Codes from 2 up each name a specific kind of error.

### Command line

Decided 2026-11-20.

| Command | Behaviour |
|---|---|
| `help [command]` | Prints help. |
| `new <out> [--seed N]` | Creates a network and saves it. An existing file is overwritten. A successful `new` prints nothing. |
| `train <in> [out]` | Trains the network. A missing `out` means "save back to `in`". |
| `infer <in>` | Reads one expression per line on stdin and prints the answer on stdout. EOF exits 0. |

- No command at all prints usage and the command list.
- No colors in the output.
- `new` without `--seed` takes a random seed from `std::random_device`. The seed is not printed or stored for now, and may be added to the file later. (decided 2026-11-23)
- `infer` was named `use` until 2026-11-23, when the user renamed it to the ML term for running a trained network without learning.
- `eval` and `test` are kept free for a later accuracy check over all inputs.
- Training stops gracefully on the first Ctrl+C (finish the current step, save, exit) and quits at once on the second. Ctrl+D is not a signal, only EOF on stdin.

### Command classes

The user's choice, 2026-11-20.

- One class per command, holding its parsed arguments. Each command parses its own arguments, prints its own error messages and handles its own parse errors.
- `main` holds a `std::variant` of the command classes and dispatches with `std::visit`. This was chosen over a virtual base class; the closed set is accepted because this is a product, not a library.
- Command classes stay thin: neural-network code knows nothing about the command line.
- Each command class carries its own meta information (name, summary, usage) as `static constexpr` members. `help` and the dispatcher find commands by going through the variant's alternatives at compile time, so a command added to the variant appears in both without naming it there. Run-time registration was considered and dropped.
- `parse` is static, takes the remaining arguments as a run-time-sized view, and returns either the command object or an exit code. It prints its own message first.
- `run()` returns the exit code.
- Headers only include what their declarations need. `help` includes the other commands in its `.cpp`, which avoids an include cycle with `command.hpp`.

### `infer` line format

The user's choice.

- Postfix (RPN): `a b op`, with op one of `+` `*` `^` `=`.
- `=` returns `a`. `b` is still given, so one can check that the network ignores it.
- Numbers above 255 are rejected.
- Parts are separated by whatever whitespace stream extraction (`>>`) accepts.
- A bad line prints an error to `stderr` and reading continues.

### `train` command

Written by the user, 2026-11-30.

- **Arguments:** `parse` settles the missing `out` (`in` is the first argument, `out` is the last), so the class always holds two real paths and `run()` never asks whether `out` was given. An argument that starts with `--` is taken as a file name, unlike in `new`, which rejects unknown options.
- **Order in `run()`:** load `in`, register the Ctrl+C handler, train, save to `out`. The handler is registered only after the load succeeded.
- **Stop flag:** a file-level `static std::atomic_bool` in `train_command.cpp`, because a signal handler is a plain function and cannot reach a local variable. A `static_assert` checks that the flag is lock-free.
- **Handler:** it does two things and nothing else: it puts the default action for `SIGINT` back, and it sets the flag. So the second Ctrl+C kills the process the normal way (exit status 130, nothing saved).
- **Known hole:** a second Ctrl+C during the save leaves a half-written file, and when `out` equals `in` that file was the only copy of the network. The open "temporary file plus `rename`" item is the fix.
- **Summary text:** one line of 87 characters, which makes the `train` line in `help` wider than 80 columns. The user tried a line break inside the text and was offered a shorter text, and kept the long one.
- **Testing the handler from a shell:** send the signal with `kill -INT <pid>`. `timeout -s INT` delivers it twice (to the program and to its process group), so the program dies without saving and the handler looks broken.

### Still open

- Saving through a temporary file plus `rename` (section 4 of `TODO.md`).
- Printing or storing the seed of `new`.
- Resuming training exactly, which needs the training generator's state.
- Activation functions other than the sigmoid (section 8 of `TODO.md`).

## Progress

`TODO.md` is the task list, grouped into big sections with small items. Keep it current: tick items when the user finishes them and add items when plans change.

## Layout

Under `src/`, each part has its own folder (`commands/`, `network/`, `task/`), and only `main.cpp` sits in `src/` itself. The network and task files were moved into their folders by the user on 2026-12-04.

| Path | Content |
|---|---|
| `CMakeLists.txt` | The build. |
| `cmake-variants.json` | Build types offered by `:CMakeSelectBuildType` (Debug, DebugAsan, RelWithDebInfo, Release). |
| `.clangd` | clangd config: the include cleaner ignores `<cstdio>` and `<cstdlib>` (false positives from C macros). |
| `TODO.md` | What is still to do. |
| `EXPERIMENT.md` | The secondary experiment: the idea, the results of Claude's reference runs, the open questions. |
| `experiment/` | Claude's reference implementation of the experiment: its own program and build, sharing no code with `src/`. `experiment/README.md` explains how to build and run it. |
| `src/main.cpp` | Entry point, command dispatch. |
| `src/task/task.hpp` | Task data: operator, input, true result, bit counts. |
| `src/task/task.cpp` | Input parsing and printing, random input, true result. |
| `src/task/task_error.hpp` | Input parsing errors. |
| `src/network/network_layout.hpp` | Scalar alias, layer sizes (`NEURON_LAYER_SIZES`), `Layout` and `make_layout`, `Layered`, `LayerSpan`, `Layers`, `AnyLayered`, and the `Neurons` / `Biases` / `Weights` / `Slopes` types. |
| `src/network/network.hpp` | `Network` class. |
| `src/network/network.cpp` | `create`, `save`, `load`, `infer`, `train`, the forward pass, the loss, the backward pass with the weight and bias update. |
| `src/network/network_error.hpp` | Error structs and the `SaveError` / `LoadError` variants. |
| `src/commands/arguments.hpp` | `Arguments`: the command-line arguments after the command name. |
| `src/commands/exit_code.hpp` | `ExitCode`. |
| `src/commands/command.hpp` | `Command` concept, `CommandList` (dispatch, command infos), `AnyCommand`. |
| `src/commands/<name>_command.{hpp,cpp}` | One class per command. |
| `out/` | Generated, git-ignored. |
| `tmp/` | The user's scratch files (test networks), git-ignored. |
