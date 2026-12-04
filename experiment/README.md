# The calculator experiment

A separate program that trains a small network with an exact calculator inside one of its in-between layers, and compares ways of passing slopes backward through it. The calculator is a plain multiplier, one with eight commands, or a multiplier and an adder in two layers. The idea, the results and what they mean are in `EXPERIMENT.md` in the project root.

Claude wrote all of it on 2026-12-04 at the user's request, as a reference. The eight commands and the second task with two calculators were added the same day, also at the user's request. It shares no code with `src/` and has its own build.

## Build and run

```sh
cmake -S experiment -B out/experiment -DCMAKE_BUILD_TYPE=Release
cmake --build out/experiment -j
./out/experiment/calculator-experiment --rule flip-strength \
    --layers 64,64,64 --calculator-layer 2 --calculator-to-answer 4 \
    --first-operators '*' --first-steps 300000 --steps 4000000
```

- Run it with a wrong option to see all options and all rules.
- `--calculator commands` swaps the multiplier for the calculator with eight commands, described below.
- `calculator-experiment self-test` checks the gate circuit against the exact multiplier and compares the gate walk with the flip test.
- `-DCMAKE_BUILD_TYPE=Debug` builds with the address and undefined-behaviour sanitizers.
- `--task linear` swaps the task for `a * x + b` and allows two calculators, described below.
- A run is repeatable with the same program: the same options and seed give the same numbers.
- After a change to the code, a single run can end differently although nothing about the method changed. The Release build uses `-ffast-math`, so the compiler may round a sum differently once the code around it changes. A build without it (`-DCMAKE_BUILD_TYPE=RelWithDebInfo`) gave the same numbers before and after such a change in the 19 runs that were compared.
- That happened once, when the second task was added: 73 of the 981 runs in job files 1 to 11 ended differently, all of them with `--off neurons`, and the other 908 stayed the same to the last digit. The stored results are from the program as it is now.

## The calculator with commands

With `--calculator commands` the calculator has 19 input neurons in place of 16: the two operands, 8 bits each, and 3 bits that pick a command. It still has 16 output bits.

| Code | Command | Output |
|---|---|---|
| 0 | `+` | first + second |
| 1 | `-` | first − second, wrapping around within 16 bits when the result is negative (3 − 5 gives 65534) |
| 2 | `*` | first × second |
| 3 | `/` | first divided by second, rounded down; 0 when the second is 0 |
| 4 | `and` | bitwise and, in the low 8 bits |
| 5 | `or` | bitwise or, in the low 8 bits |
| 6 | `not` | bitwise not of the first operand, in the low 8 bits; the second is ignored |
| 7 | `off` | depends on `--off`, see below |

The code is the value of the three command bits, lowest bit first, like every other number here.

`--off` chooses what the next layer sees when the command is `off`:

| Value | The next layer sees | Slopes of the input neurons |
|---|---|---|
| `zero` | sixteen zeros | from the flip rule, like any command; flipping an operand bit changes nothing, so the operands get no slope |
| `bits` | the two operands as bits, unchanged | from the flip rule, like any command |
| `neurons` | the sixteen operand neurons as they are, not rounded to bits | the ordinary slope from the next layer, as for any ordinary neuron |

- The three command neurons get their slopes from the rule chosen with `--rule`, or from another rule given with `--command-rule`.
- `--command-scale X` multiplies the slopes of the command neurons, so a value under 1 makes them change more slowly than the operands.
- `--start-command NAME` gives the command neurons a starting bias that makes them pick that command for every input at the start. `--start-command-bias W` sets its size (4 by default). The weights into the command neurons stay random and everything is still learned.
- The rules `best-strength`, `best-direction` and `gates`, and the self-test, are written for the multiplier only and are refused with commands.
- For `oracle` and `helper` the "true" inputs are: add gives `a`, `b`, `+`; multiply gives `a`, `b`, `*`; copy gives `a`, 0, `+`; xor gives `a`, `b`, `off`, because no single command computes xor.

## The task with two calculators

With `--task linear` the network gets three 8-bit numbers, `a`, `x` and `b` (24 input bits), and has to give `a * x + b` in 16 bits. The operators of the first task are not used.

```sh
./out/experiment/calculator-experiment --task linear --rule flip-strength \
    --layers 64,64 --calculator multiplier,adder --calculator-layer 1,2 \
    --calculator-to-answer 4 --calculator-to-calculator 4 \
    --helper-steps 50000 --helper-calculator 2 --steps 4000000
```

- `--calculator` and `--calculator-layer` take lists of the same length, one entry per calculator, with the layers in rising order. Neither calculator can have commands, and the rules that rerun the later layers (`trial-strength`, `trial-direction`) are refused with more than one calculator.
- `adder` is a calculator with two 16-bit operands (32 input neurons) and their sum in 16 bits. A sum that does not fit wraps around.
- `--calculator-to-answer W` wires the last calculator to the answer. `--calculator-to-calculator W` wires output bit j of each calculator to input neuron j of the next one, which is the first operand. With layers in between, the bit is carried through neuron j of each.
- `--adder-starts-at-zero W` makes the adder's second operand 0 for every input at the start: the weights into those 16 neurons are 0 and their bias is `-W`. The adder then starts out passing its first operand through.
- `--helper-calculator K` limits the helper phase (`--helper-steps`) to the K-th calculator. The others keep the rule given with `--rule`.
- `--first-operators '*' --first-steps N` keeps `b` at 0 for the first `N` steps, and `'+'` keeps `x` at 1.
- `--linear-part multiply` or `add` does the same for the whole run and for the measurements: the task is then `a * x` or `a + b` alone, still with 24 input bits.
- For `oracle` and `helper` the true inputs are `a` and `x` for the multiplier, and `a * x` and `b` for the adder.

The task has 16,777,216 different inputs, so a run is measured on a fixed sample of 65,536 of them, the same in every run. Its rows have their own columns:

| Column | Meaning |
|---|---|
| `bits`, `answers` | share of answer bits right, share of whole answers right |
| `calc1`, `calc2` | how often the output of the first and of the second calculator is exactly what it would be with its true inputs: `a * x` for the multiplier, `a * x + b` for the adder |
| `inputs1`, `inputs2` | how many input bits of that calculator equal its true inputs (the better of the two operand orders) |

The lines after the last row are `answer-bits`, and for each calculator `inputs-straight-K`, `inputs-swapped-K` and `inputs-ones-K`, with the meaning of the `operands-` lines below. A run with one calculator has only the columns and lines numbered 1, whichever kind it is.

## What a run prints

One `row` per measurement, over every possible input of each operator.

| Column | Meaning |
|---|---|
| `step` | training steps so far |
| `loss` | mean loss per example |
| `+bits`, `+answers` | add: share of answer bits right, share of whole answers right (the same for `*`, `^`, `=`) |
| `calculator` | on multiply examples, how often the calculator's output is exactly `a * b` |
| `operands` | on multiply examples, how many calculator operand bits equal the bits of `a` and `b` (the better of the two orders) |
| `+calc`, `*calc`, `^calc`, `=calc` | with commands only: per operator, how often the calculator's output is exactly the true answer |

The lines after the last row describe the end state:

| Line | Meaning |
|---|---|
| `multiply-bits` | share right for each answer bit of multiply, lowest bit first |
| `operands-straight`, `operands-swapped` | for each calculator input bit, how often it equals the matching bit of `a`,`b` or of `b`,`a` |
| `operands-ones` | how often each calculator input bit is 1; with commands the last three are the command bits |
| `calculator-gives-zero` | per operator, how often the calculator's output is 0 |
| `calculator-gives-product` | per operator, how often the calculator's output is exactly `a * b` |
| `calculator-gives-answer` | with commands only: per operator, how often the calculator's output is exactly the true answer |
| `command-chosen` | with commands only: one line per operator, how often each command is picked, in the order of `command-names` |

## Many runs at once

```sh
experiment/sweep.sh out/experiment/calculator-experiment experiment/jobs/5-four-operators.txt tmp/results/5
experiment/summarize.sh tmp/results/5
experiment/show.sh tmp/results/5 'calculator,operands' history
```

- `sweep.sh` runs every line of a job file, one process per core, and writes one `.tsv` per run.
- `summarize.sh` groups the runs by name without the seed and prints one line per group.
- `summarize-chain.sh` does the same for runs of `--task linear`.
- `show.sh` prints chosen columns of every run, the last measurement or the whole history.
- `jobs/` holds the job files behind the numbers in `EXPERIMENT.md`. Each line is a run name followed by the options.
- `results/` holds the summary of each job file and the last measurement of every run.

## Files

| Path | Content |
|---|---|
| `src/task.hpp`, `src/task.cpp` | The two tasks: examples and true result. The first is the task of `src/task/`, with the operand width as an option; the second is `a * x + b`. |
| `src/calculator.hpp` | The exact calculator: the multiplier, the one with eight commands, and the adder. |
| `src/network.hpp`, `src/network.cpp` | Layers, the forward pass with each calculator placed after one layer, the backward pass, and the trial runs that measure the real loss after a flip. |
| `src/calculator_rules.hpp`, `src/calculator_rules.cpp` | The rules: how the slopes at the calculator's output become slopes of its input neurons. |
| `src/multiplier_circuit.hpp`, `src/multiplier_circuit.cpp` | The multiplier as logic gates, for the `gates` rule. |
| `src/evaluation.hpp`, `src/evaluation.cpp` | The measurements. |
| `src/options.hpp`, `src/options.cpp` | Command-line options and rule names. |
| `src/main.cpp` | The training loop, the report and the self-test. |
