# nn-calculator

A learning project: a small neural network, written from scratch in C++, that learns to act as a calculator.

## How we work here

The user is learning neural networks (background: a few videos, no hands-on experience) and writes all the code and runs all the commands themself. Claude is the teacher.

- Do not write or edit project source files (`src/`, `CMakeLists.txt`) unless explicitly asked. Explain what to build and why, then let the user write it.
- Teach in small steps: one concept at a time, with the intuition first and the math second. Tie every formula to the line of code it will become.
- Do not hand over a spec of what to write (function lists, signatures, types, layouts). Name the goal and the concept, raise the questions the design has to answer, and let the user work out the design. Give specifics only when asked or when the user is stuck.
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
2. Secondary: put a hard-coded, exact calculator (add and multiply) inside the network, behind a learned gate, and study whether the network learns to use it. `CHAT.md` is the user's full hand-off note for this: the idea, prior art, the network with four heads, the losses, things to try and traps. Read it before working on section 9 of `TODO.md`. The plain network of the main goal is the baseline for that experiment.

What the experiment needs from the main-goal code, so it is not painted into a corner:

- The size of the last layer must not be fixed at 16. The experiment's last layer is 34 neurons (16 operand bits, 1 function bit, 1 gate, 16 own guess), and the final 16 output bits are computed from them outside the layers.
- The backward pass must be able to start from "how much the loss changes with each last-layer neuron", supplied from outside, rather than having one loss built in. The experiment has two losses and a gate mix in front of the network's outputs.
- `CHAT.md` assumed PyTorch and left the bit order open. Both are settled here: C++ from scratch, lowest bit first.

## Technical constraints

- C++23, CMake, standard library only. No ML or linear algebra libraries: writing them is the point.
- `src/` is the include root (`target_include_directories`, the user's choice 2026-11-23): every project include is written relative to it (`"network.hpp"`, `"commands/exit_code.hpp"`), never relative to the including file and never with `..`.
- No comments (the user's rule, 2026-11-25), in `src/` and in `CMakeLists.txt`. The code has to speak for itself. The only exception is a gotcha: behaviour that is unexpected and whose root cause cannot be fixed here, such as the `'\r'` that `std::getline` leaves at the end of a line with Windows line endings. The bar is high: the behaviour has to be really strange, not merely a detail a reader might not know. How a well-known format or tool works (CMake generator expressions, where a flag has to go under link-time optimization) does not qualify, and neither does a comment that explains what the code does or why a design was chosen. When in doubt, no comment. Claude adds no other comments to code it writes on request, and does not suggest them in reviews.
- Toolchain on this machine: CMake 4.5, GCC 16, Clang 23. Ninja is not installed, so the default Makefile generator is used.
- Compiler flags (added by Claude 2026-11-25 at the user's explicit request):
  - All builds: `-Wall -Wextra -Wdouble-promotion -Wconversion`, and `-fno-exceptions -fno-rtti` (the user's choice: the project uses neither exceptions nor inheritance). So no `throw`, `try`, `catch`, `dynamic_cast` or `typeid` in project code, and do not suggest them. Calling `.value()` on an empty `std::expected` or `std::optional` aborts instead of throwing.
  - Release: `-march=native`, link-time optimization, `-ffast-math -fno-finite-math-only` (NaN and infinity checks keep working). Float results can differ in the last bits between Debug and Release.
  - Debug: `-fsanitize=undefined` only. This is the build for the debugger.
  - DebugAsan (the user's names and split, 2026-11-26; written by Claude at the user's explicit request): a build type of this project, `-g -fsanitize=address,undefined`. This is the everyday build. The split exists because with the address sanitizer GCC 16 describes local variables to the debugger as an offset from a register that the code sometimes reuses, so the debugger at times shows wrong values for locals (seen as an all-zero `neurons` array in `infer` while the memory was right). When the user reports odd values seen in the debugger, first ask which build type is selected. The debugger-safe build has to be the one named Debug, because `:CMakeDebug` refuses any `CMAKE_BUILD_TYPE` other than `Debug` and `RelWithDebInfo`.
  - RelWithDebInfo: CMake's own flags and no sanitizers.
  - Without the address sanitizer, GCC 16's standard library still stops on an out-of-range index into a `std::array` or `std::span` in unoptimized builds; going past the end through a pointer or iterator is only caught by the address sanitizer.
  - `-DNN_VECTORIZE_REPORT=ON` (GCC only, off by default) adds `-fopt-info-vec-missed`: the loops the compiler could not vectorize, and why. The output is long; filter it by file name.

## Commands

The user builds and runs from Neovim (LazyVim) with cmake-tools.nvim, which uses its default build directory `out/<BuildType>`: `<Space>mr` runs `:CMakeRun`, `<Space>mb` runs `:CMakeBuild`, `<Space>md` runs `:CMakeDebug` (added by Claude 2026-11-26 at the user's request). The shell equivalent:

```sh
cmake -S . -B out/DebugAsan -DCMAKE_BUILD_TYPE=DebugAsan   # configure (once, or after CMakeLists.txt changes)
cmake --build out/DebugAsan -j                              # build
./out/DebugAsan/nn-calculator                               # run
```

`:CMakeSelectBuildType` offers four build types, read from `cmake-variants.json`; each has its own directory under `out/`, and in the shell each is `-DCMAKE_BUILD_TYPE=<name>` with `-B out/<name>`:

- DebugAsan: the everyday build, with both sanitizers, and the default when nothing has been selected. `:CMakeDebug` refuses it and asks for another build type.
- Debug: for sessions in the debugger (`:CMakeDebug`).
- RelWithDebInfo: optimized, with debug information.
- Release: when training speed matters.

In `cmake-variants.json` the key of each choice has to equal its `short` name, because cmake-tools names the build directory after the key before a type is picked and after the `short` name once one is.

clangd only searches the project root and `build/` for `compile_commands.json`, not `out/`. It relies on the link cmake-tools places in the project root; without it clangd reports false errors such as `no member named 'println' in namespace 'std'`.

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

- Scalar type is `float`, behind one alias, for neuron values, weights and biases.
- Bit order is lowest bit first, for `a`, `b`, `op` and the result.
- A `Network` class owns two flat arrays (biases, weights). The neuron values of all layers live in one local array inside `infer` (the user's choice, 2026-11-26), and each layer is reached through a `std::span` built from a compile-time table of start and end positions. Neurons, biases and weights each have a `Layout<N>` constant (`NEURONS_LAYOUT`, `BIASES_LAYOUT`, `WEIGHTS_LAYOUT`; the user's design, 2026-11-27) made by `make_layout` from an array of block sizes: it holds the sizes, the total count and the start and end positions, and checks itself at compile time (`std::abort` in a `constexpr` function, which stops the compiler). The flat arrays themselves are `Layered<LAYOUT>` objects (`Neurons`, `Biases`, `Weights`; the user's design, 2026-11-27): a struct with the layout as its template argument and the array as its public member `values`, so each array's type carries its layout. Its member `create_layers()` (C++23 explicit object parameter) returns one `LayerSpan` per block, const or not to match the object; the spans point into the object and are made where they are used, never stored. `AnyLayered` is a concept for "some `Layered<...>`, const or reference included", written by the user as an exercise and used to restrict `LayerSpan` and `Layers`. `Layers<T>` (the user's, 2026-11-29) is the array of `LayerSpan`s that `create_layers()` returns, declared outside the struct next to `LayerSpan` so a function parameter reads `Layers<const Weights &>`; it gets the number of layers from the static member `Layered::LAYER_COUNT`, after stripping const and reference from its argument. All of this is in `network_layout.hpp`. The forward and backward pass are free functions in `network.cpp` that take these arrays as `const Layers<...> &` (2026-11-29): the forward pass asks for read-only biases and weights, and the backward pass for writable ones. An array of writable spans does not convert to an array of read-only spans, so `train` makes a second, read-only set with `std::as_const(_biases).create_layers()`. `Network::train` takes the stop flag from its caller as `const std::atomic_bool &` (2026-11-29); the flag is not a member, because an atomic member made `Network` impossible to move and a signal handler could not reach it there. Inside one weight block the weights are grouped by the neuron they go into (decided 2026-11-29, on Claude's recommendation): one run per neuron of the later layer, each as long as the earlier layer, so the weights of later-layer neuron `j` start at `j * earlier size`. `infer` cuts the block into these runs with `std::views::chunk`. Every layer after the input uses the sigmoid as its activation function for now (2026-11-29); other choices are left for section 8 of `TODO.md`. Layer sizes are known at compile time (`std::array`, `constexpr` counts); positions are found by index arithmetic. The user weighed this against `std::vector` with run-time sizes (2026-11-18) and chose compile time on purpose, to see how fast the network can be made, accepting that a different shape means recompiling. Do not steer back to `std::vector`.
- Only weights and biases are permanent. Neuron values are working memory for one example.
- The network gets its own random generator and seed, separate from the one for training examples.
- Network file: binary, in the machine's native layout. Header fields are native `std::size_t` (decided 2026-11-18, replacing the earlier `std::uint32_t` plan: the file is not meant to move between machines, so native sizes are treated the same way as native byte order): `sizeof` scalar, layer count, neurons per layer. Then all biases, then all weights, as raw arrays. There is no endianness marker (dropped by the user 2026-11-18, same reasoning); a byte-swapped file is still refused because its first field would not read as the scalar size. The seed is not stored in the file (decided 2026-11-18): the weights are, and resuming training exactly would need the training generator's state, which is deferred.
- Errors: `load` and `save` each return `std::expected` with their own error type (one for `load`, one for `save`), a `std::variant` listing only the failures that function can produce, with one struct per kind of failure, each holding its own context values (the user chose this over a code plus generic fields, 2026-11-18). `Network` is created only through static functions (`create`, `load`); its constructor is private. The error structs are plain aggregates with public fields in `network_error.hpp`; each has a `to_string` overload (defined in `network.cpp`), and one template `to_string` handles any of the variants through `std::visit`. The command that hit the error prints the message to `stderr` and returns a named exit code, which `main` passes on (`nn::ExitCode`, in `commands/exit_code.hpp`: 0 success, 1 unknown, 2 usage error, 3 save failed, 4 load failed; renumbered by the user 2026-11-22. 1 is kept for unexpected or undefined failures, following the common convention; 2 and up name a specific kind of error). Claude wrote `load`, the error structs, the messages and that part of `main` on 2026-11-18 at the user's explicit request; Claude also wrote the body of `NewCommand::run` on 2026-11-23, again on request (a successful `new` prints nothing); the rest of the source is the user's.
- Command line (decided 2026-11-20): subcommands `help [command]`, `new <out> [--seed N]` (without `--seed` the seed is random, from `std::random_device`; it is not printed or stored for now, and may be added to the file later, decided 2026-11-23; an existing file is overwritten), `train <in> [out]`, `infer <in>` (one expression per line on stdin, answer on stdout, EOF exits 0; named `use` until 2026-11-23, renamed by the user to the ML term for running a trained network without learning; `eval` and `test` are kept free for a later accuracy check over all inputs). No command prints usage and the command list. No colors in the output. Training stops gracefully on the first Ctrl+C (finish the current step, save, exit) and quits at once on the second (Ctrl+D is not a signal, only EOF on stdin). Structure (the user's choice, 2026-11-20): one class per command, holding its parsed arguments; each command parses its own arguments; `main` holds a `std::variant` of the command classes and dispatches with `std::visit` (chosen over a virtual base class; the closed set is accepted because this is a product, not a library). Command classes stay thin: neural-network code knows nothing about the command line. Each command class carries its own meta information (name, summary, usage) as `static constexpr` members; `help` and the dispatcher find commands by going through the variant's alternatives at compile time, so a command added to the variant appears in both without naming it there (run-time registration was considered and dropped). Headers only include what their declarations need; `help` includes the other commands in its `.cpp`, which avoids an include cycle with `command.hpp`. `parse` is static, takes the remaining arguments as a run-time-sized view, and returns either the command object or an exit code (it prints its own message first); `run()` returns the exit code; each command prints its own error messages and handles its own parse errors. `infer` line format (the user's choice): postfix (RPN) `a b op`, op one of `+` `*` `^` `=` (`=` returns `a`; `b` is still given, so one can check the network ignores it). A bad line prints an error to `stderr` and reading continues; numbers above 255 are rejected; parts are separated by whatever whitespace stream extraction (`>>`) accepts. Still open: temporary file plus `rename` for saving.
- `train` command (written by the user, 2026-11-30): a missing `out` means "save back to `in`". `parse` settles this (`in` is the first argument, `out` is the last), so the class always holds two real paths and `run()` never asks whether `out` was given. An argument that starts with `--` is taken as a file name, unlike in `new`, which rejects unknown options. `run()` loads `in`, registers the Ctrl+C handler, trains, then saves to `out`; the handler is registered only after the load succeeded. The stop flag is a file-level `static std::atomic_bool` in `train_command.cpp`, because a signal handler is a plain function and cannot reach a local variable; a `static_assert` checks that the flag is lock-free. The handler does two things and nothing else: it puts the default action for `SIGINT` back, and it sets the flag. So the second Ctrl+C kills the process the normal way (exit status 130, nothing saved). A second Ctrl+C during the save leaves a half-written file, and when `out` equals `in` that file was the only copy of the network; the open "temporary file plus `rename`" item is the fix. The summary is one line of 87 characters, which makes the `train` line in `help` wider than 80 columns; the user tried a line break inside the text and a shorter text was offered, and the user kept the long one. To test the handler from a shell, send the signal with `kill -INT <pid>`: `timeout -s INT` delivers it twice (to the program and to its process group), so the program dies without saving and the handler looks broken.

## Progress

`TODO.md` is the task list, grouped into big sections with small items. Keep it current: tick items when the user finishes them and add items when plans change.

## Layout

```
CMakeLists.txt
cmake-variants.json  # build types offered by :CMakeSelectBuildType (Debug, DebugAsan, RelWithDebInfo, Release)
.clangd           # clangd config: include cleaner ignores <cstdio>, <cstdlib> (false positives from C macros)
TODO.md           # what is still to do
CHAT.md           # the user's notes on the secondary experiment
src/main.cpp      # entry point, command dispatch
src/task.hpp      # task data: operator, input, true result, bit counts
src/task.cpp      # input parsing and printing, random input, true result
src/task_error.hpp  # input parsing errors
src/network_layout.hpp  # scalar alias, layer sizes (NEURON_LAYER_SIZES), Layout and make_layout, Layered (flat array plus its layout, create_layers), LayerSpan, Layers, AnyLayered, and the Neurons / Biases / Weights types
src/network.hpp   # Network class
src/network.cpp   # create, save, load, infer, train, the forward pass, the backward pass (for now a stub that is `assert(false)`, so `train` aborts at its first step)
src/network_error.hpp  # error structs and the SaveError / LoadError variants
src/commands/arguments.hpp    # Arguments: the command-line arguments after the command name
src/commands/exit_code.hpp    # ExitCode
src/commands/command.hpp      # Command concept, CommandList (dispatch, command infos), AnyCommand
src/commands/<name>_command.{hpp,cpp}  # one class per command
out/              # generated, git-ignored
tmp/              # the user's scratch files (test networks), git-ignored
```
