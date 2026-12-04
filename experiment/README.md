# The calculator experiment

A separate program that trains a small network with an exact multiplier inside one of its in-between layers, and compares ways of passing slopes backward through it. The idea, the results and what they mean are in `EXPERIMENT.md` in the project root.

Claude wrote all of it on 2026-12-04 at the user's request, as a reference. It shares no code with `src/` and has its own build.

## Build and run

```sh
cmake -S experiment -B out/experiment -DCMAKE_BUILD_TYPE=Release
cmake --build out/experiment -j
./out/experiment/calculator-experiment --rule flip-strength \
    --layers 64,64,64 --calculator-layer 2 --calculator-to-answer 4 \
    --first-operators '*' --first-steps 300000 --steps 4000000
```

- Run it with a wrong option to see all options and all rules.
- `calculator-experiment self-test` checks the gate circuit against the exact multiplier and compares the gate walk with the flip test.
- `-DCMAKE_BUILD_TYPE=Debug` builds with the address and undefined-behaviour sanitizers.
- A run is repeatable: the same options and seed give the same numbers.

## What a run prints

One `row` per measurement, over every possible input of each operator.

| Column | Meaning |
|---|---|
| `step` | training steps so far |
| `loss` | mean loss per example |
| `+bits`, `+answers` | add: share of answer bits right, share of whole answers right (the same for `*`, `^`, `=`) |
| `calculator` | on multiply examples, how often the calculator's output is exactly `a * b` |
| `operands` | on multiply examples, how many calculator input bits equal the bits of `a` and `b` (the better of the two orders) |

The lines after the last row describe the end state:

| Line | Meaning |
|---|---|
| `multiply-bits` | share right for each answer bit of multiply, lowest bit first |
| `operands-straight`, `operands-swapped` | for each calculator input bit, how often it equals the matching bit of `a`,`b` or of `b`,`a` |
| `operands-ones` | how often each calculator input bit is 1 |
| `calculator-gives-zero` | per operator, how often the calculator's output is 0 |
| `calculator-gives-product` | per operator, how often the calculator's output is exactly `a * b` |

## Many runs at once

```sh
experiment/sweep.sh out/experiment/calculator-experiment experiment/jobs/5-four-operators.txt tmp/results/5
experiment/summarize.sh tmp/results/5
experiment/show.sh tmp/results/5 'calculator,operands' history
```

- `sweep.sh` runs every line of a job file, one process per core, and writes one `.tsv` per run.
- `summarize.sh` groups the runs by name without the seed and prints one line per group.
- `show.sh` prints chosen columns of every run, the last measurement or the whole history.
- `jobs/` holds the seven job files behind the numbers in `EXPERIMENT.md`. Each line is a run name followed by the options.
- `results/` holds the summary of each job file and the last measurement of every run.

## Files

| Path | Content |
|---|---|
| `src/task.hpp`, `src/task.cpp` | The task: operators, examples, true result. The same task as `src/task/`, with the operand width as an option. |
| `src/calculator.hpp` | The exact calculator: two operands in, their product out. |
| `src/network.hpp`, `src/network.cpp` | Layers, the forward pass with the calculator placed after one layer, the backward pass, and the trial runs that measure the real loss after a flip. |
| `src/operand_rules.hpp`, `src/operand_rules.cpp` | The rules: how the slopes at the calculator's output become slopes of its input neurons. |
| `src/multiplier_circuit.hpp`, `src/multiplier_circuit.cpp` | The multiplier as logic gates, for the `gates` rule. |
| `src/evaluation.hpp`, `src/evaluation.cpp` | The measurements. |
| `src/options.hpp`, `src/options.cpp` | Command-line options and rule names. |
| `src/main.cpp` | The training loop, the report and the self-test. |
