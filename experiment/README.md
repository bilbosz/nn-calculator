# The calculator experiment

A separate program that trains a small network with an exact calculator inside one of its in-between layers, and compares ways of passing slopes backward through it. The calculator is either a plain multiplier or one with eight commands. The idea, the results and what they mean are in `EXPERIMENT.md` in the project root.

Claude wrote all of it on 2026-12-04 at the user's request, as a reference. The eight commands were added the same day, also at the user's request. It shares no code with `src/` and has its own build.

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
- A run is repeatable: the same options and seed give the same numbers.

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
- `show.sh` prints chosen columns of every run, the last measurement or the whole history.
- `jobs/` holds the job files behind the numbers in `EXPERIMENT.md`. Each line is a run name followed by the options.
- `results/` holds the summary of each job file and the last measurement of every run.

## Files

| Path | Content |
|---|---|
| `src/task.hpp`, `src/task.cpp` | The task: operators, examples, true result. The same task as `src/task/`, with the operand width as an option. |
| `src/calculator.hpp` | The exact calculator: the multiplier, and the one with eight commands. |
| `src/network.hpp`, `src/network.cpp` | Layers, the forward pass with the calculator placed after one layer, the backward pass, and the trial runs that measure the real loss after a flip. |
| `src/calculator_rules.hpp`, `src/calculator_rules.cpp` | The rules: how the slopes at the calculator's output become slopes of its input neurons. |
| `src/multiplier_circuit.hpp`, `src/multiplier_circuit.cpp` | The multiplier as logic gates, for the `gates` rule. |
| `src/evaluation.hpp`, `src/evaluation.cpp` | The measurements. |
| `src/options.hpp`, `src/options.cpp` | Command-line options and rule names. |
| `src/main.cpp` | The training loop, the report and the self-test. |
