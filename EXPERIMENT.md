# EXPERIMENT.md: an exact calculator in a middle layer

Notes on the secondary experiment: the idea, what Claude's reference runs showed, and what is still open.

- **State:** a reference implementation exists in `experiment/`, written and run by Claude on 2026-12-04 at the user's request. The user has not built their own version. The calculator with eight commands (part 8) and the task with two calculators (part 9) were added the same day.
- **Kind of result:** measurements on one small task, with 3 to 16 random seeds per setup. They show what happened here, not a general law.
- **Replaces:** the earlier idea in `CHAT.md` (a gate, four heads and a helper loss). The user dropped it as not interesting on 2026-12-03. That file is still in git history, last in commit `289d100`.

## The idea

The user's, 2026-12-03.

- **Where:** a hard-coded, exact calculator sits in one middle layer of the network. The same layer also has ordinary neurons.
- **How many:** the first thought was a calculator on every layer. One in the middle is enough to start with.
- **Size:** it can be small, "just a couple of bits on some layer".
- **Inputs:** some neurons feed the calculator. Their values have to become bits on the way in.
- **Outputs:** the calculator's output bits are read by the next layer through ordinary weights, like any neuron value.
- **No gate, no helper loss:** the network uses the calculator by itself. Nothing tells it when to use it or what to put in.
- **One operation:** the calculator only multiplies. Multiplication is the one operator the plain network cannot learn. (the user, 2026-12-04)
- **Backward pass:** flip one calculator input bit, see which output bits change, and blame the input bit by that. It is done on the fly, during the backward pass. (the user, 2026-12-03 and 2026-12-04)
- **More operations:** after the multiplier runs, the calculator got eight commands: `+`, `−`, `×`, `/`, `and`, `or`, `not` and `off`, picked by three more input neurons. The network's own input and output stay as they are. `off` replaced the `nand` of the first list. (the user, 2026-12-04)
- **A larger task, more calculators:** the user asked for something more ambitious, compared with and without calculators, "maybe multiple", and suggested the zeros of a polynomial. The step taken first is `a·x + b`, with a multiplier and an adder in two layers, one after the other. That step is Claude's proposal; the user agreed to it. (2026-12-04)

The forward pass is the easy part. The backward pass is the experiment: the calculator has no slope, so ordinary backpropagation stops at it.

## The answer in short

It works, under three conditions, and only with one of the rules tried.

| Network | Multiply, whole answers right | Add | Xor | Copy |
|---|---|---|---|---|
| Plain, 18-64-64-64-16 | 4.4% | 99.3% | 99.8% | 100.0% |
| The same with the calculator in the middle layer | 99.0% | 99.9% | 99.9% | 100.0% |

The second row is the mean of 16 seeds. In all 16 the calculator's output was exactly `a * b` on at least 99.89% of the multiply examples. Whole multiply answers were at least 99.89% right in 15 of them. The last one stood at 85% and reached 100% when trained three times longer.

The three conditions:

1. **The rule keeps direction and strength.** Every direction-only rule failed.
2. **The calculator's output starts out wired to the answer.** Without that starting wiring nothing was learned in any setup.
3. **Multiplication is trained first**, for a short phase, before the other operators join. Without it 2 of 8 seeds worked, with it all 16.

And one limit: with two ordinary layers in front of the calculator it never worked.

With eight commands in place of the one multiplication (part 8), the network did not learn to pick a command by itself, in any setup tried.

- It keeps the right commands once it has them. After 300,000 steps with a helper loss, it held them alone for 3.7 million more steps in 48 of 48 runs, with all four operators 100.0% right.
- The three forms of `off` that were tried made no difference to either result.

With two calculators in a row (part 9: `a·x + b`, a multiplier and then an adder), nothing was learned from random weights either. Whole answers right, as means of 8 seeds:

| Network | `a·x + b` |
|---|---|
| Plain, 24-64-64-16 | 1.2% |
| The same with both calculators, nothing taught | 0.7% |
| Both calculators, the adder taught for the first 20,000 steps | 100.0% |
| The multiplier alone, fed its true inputs for the whole run | 95.2% |

- Teaching the last calculator for a short phase was enough. The first one was found without a helper for its inputs, and both were kept for the rest of the 4 million steps, in 8 of 8 runs.
- The flip rule does not find an adder, not even alone on `a + b`. Claude's reading is that this, and not the chain, stops the runs without teaching.
- A taught multiplier alone was lost again in 8 of 8 runs. With the adder behind it, it was kept in 40 of 40.

## The reference implementation

All of it is in `experiment/`; `experiment/README.md` says how to build and run it.

### The network

| | |
|---|---|
| Task | the same as the plain network: 18 input bits, 16 answer bits, four operators |
| Layers | 18, 64, 64, 16 or 18, 64, 64, 64, 16 |
| Training | as in `src/`: sigmoid, one example per step, learning rate 0.1, weights start between −0.5 and 0.5 |
| Calculator layer | 48 ordinary neurons and 16 calculator input neurons |
| Calculator input | a neuron value of 0.5 or more is a 1 bit; 8 bits for each operand, lowest first |
| Calculator output | the 16 bits of the product, as values 0.0 or 1.0 |
| What the next layer sees | the 48 ordinary neurons and the 16 output bits; it does not see the 16 input neurons |

So the calculator layer has as many neurons, and the next layer as many weights, as in a plain network of the same shape.

### The rules

A rule turns the 16 slopes that arrive at the calculator's output bits into slopes for the 16 input neurons. From there back to the network's input, the backward pass is the ordinary one.

| Rule | What it does | Uses |
|---|---|---|
| `flip-strength` | Flip one input bit, run the calculator again, add up `change × slope` over the output bits. That sum is the estimated loss change, and it becomes the slope of the input neuron. | direction and strength |
| `flip-direction` | The same test. If the estimate says the flip helps, the flipped bit is the neuron's target, otherwise the current bit. Slope = `neuron − target`. | direction only |
| `trial-strength` | Flip one input bit, run the calculator and the later layers again, and measure the real change of the loss. That becomes the slope. | direction and strength |
| `trial-direction` | The same measurement, used as in `flip-direction`. | direction only |
| `best-strength` | Search all 65,536 input combinations for the one whose product has the lowest slope-weighted cost. That combination is the target. | strength to choose, then a full-strength push |
| `best-direction` | The same search with every slope cut to +1 or −1: the combination whose product is closest to the result the slopes point at. This is the user's first rule. | direction only |
| `gates` | The multiplier written as 320 logic gates (AND = `a × b`, XOR = `a + b − 2ab`), and the chain rule through them. | direction and strength |

Rules for comparison:

| Rule | What it does |
|---|---|
| `plain` | no calculator |
| `frozen` | calculator present, its input neurons get no slope |
| `oracle` | the calculator is fed the true `a` and `b` |
| `helper` | the input neurons are aimed at the true `a` and `b`, which is a helper loss |

### The calculator with commands

An option, `--calculator commands`, added for part 8. The multiplier stays the default, so parts 1 to 7 run as before.

| | |
|---|---|
| Calculator input | 19 neurons: the two operands, 8 bits each, and 3 command bits |
| Calculator layer | 45 ordinary neurons and the 19 calculator input neurons |
| Calculator output | 16 bits, as before |
| Command codes | 0 `+`, 1 `−`, 2 `×`, 3 `/`, 4 `and`, 5 `or`, 6 `not`, 7 `off` |

- `−` wraps around within 16 bits when the result is negative. `/` rounds down and gives 0 when dividing by 0. `not` flips the 8 bits of the first operand and ignores the second. These three details are Claude's choices.
- A command bit is one more calculator input bit. A flip rule flips it like the others, and one flip changes the command to one of three others. From `×` those are `+`, `/` and `not`.

`off` comes in three forms, chosen with `--off`. The user asked which works best: the input neurons treated as ordinary neurons with the ordinary rule, or `off` treated like any other command.

| Form | The next layer sees | Slopes of the operand neurons while off |
|---|---|---|
| `zero` | sixteen zeros | none: no flip of an operand bit changes anything |
| `bits` | the two operands as bits, passed through | from the flip rule, like any command |
| `neurons` | the sixteen operand neurons as they are, not rounded | the ordinary slope from the next layer |

Three more options act on the command neurons only: `--command-rule` gives them another rule than the operands, `--command-scale` multiplies their slopes, and `--start-command` sets a starting bias that makes them pick one command for every input.

### The starting wiring

An option, `--calculator-to-answer W`. Before training, the weight from calculator output bit j to answer bit j is set to `W`, and the bias of that answer neuron to `−W / 2`. With a layer in between, the bit is carried through neuron j of that layer in the same way. Every other weight is random as usual.

- It is a starting point, not a training signal. Training may change these weights like any others.
- It tells the network where the calculator's result belongs. It does not tell it what to feed in.

### Multiplication first

An option, `--first-operators '*' --first-steps N`. For the first `N` steps every example is a multiplication. After that all four operators are drawn as usual.

### The second task, with two calculators

An option, `--task linear`, added for part 9. The first task stays the default.

| | |
|---|---|
| Task | three numbers of 8 bits, `a`, `x` and `b`: 24 input bits. The answer is `a·x + b` in 16 bits (at most 65,280) |
| Layers | 24, 64, 64, 16 |
| First in-between layer | 48 ordinary neurons and the 16 input neurons of a multiplier |
| Second in-between layer | 32 ordinary neurons and the 32 input neurons of an adder: two operands of 16 bits each |
| Adder output | the 16 bits of the sum; a sum that does not fit wraps around |
| What the answer layer sees | the 32 ordinary neurons and the 16 output bits of the adder |
| Backward pass | the rule is applied at each calculator. Slopes from the answer pass through the adder, then through the weights of the second layer, then through the multiplier |
| Measured on | a fixed sample of 65,536 of the 16.8 million inputs, the same in every run |

Neither calculator has commands. The options that go with it:

- **Joined** (`--calculator-to-calculator W`): a second starting wiring, from output bit j of the multiplier to neuron j of the adder's first operand, set like the wiring to the answer.
- **The adder starts at zero** (`--adder-starts-at-zero W`): the weights into the 16 neurons of the adder's second operand start at 0 and their bias at `−W`. The adder then starts out passing its first operand through.
- **`b` = 0 first** (`--first-operators '*' --first-steps N`): for the first `N` steps `b` is always 0, so the answer is the product alone. This is "multiplication first" for this task.
- **A helper for one calculator** (`--helper-calculator K`): the helper phase aims only the K-th calculator's input neurons at its true inputs. Those are `a` and `x` for the multiplier, and `a·x` and `b` for the adder.
- **One part alone** (`--linear-part multiply` or `add`): `b` is always 0, or `x` is always 1, in training and in the measurements.

## Results

The tables are from `experiment/results/`, made by the job files in `experiment/jobs/`. Details such as single bits or single operators come from the full output of the runs, which is not stored; running a job file again gives the same numbers.

- **"Calculator right"** means its output is exactly `a * b` on at least 99.9% of all 65,536 multiply examples.
- **Percentages** are means over the seeds.
- Part 9 has its own task and says there what "right" means.

### 1. From random weights, with nothing added

18-64-64-16, the calculator in the second in-between layer, all four operators, 5 million steps (2 million for the two `best` rules), 3 seeds each.

| Rule | Multiply answers | Calculator right |
|---|---|---|
| `plain` | 3.4% | – |
| `oracle` | 100% | 3 of 3 |
| `helper` | 100% | 3 of 3 |
| `frozen` | 2.5% | 0 of 3 |
| `flip-strength` | 2.6% | 0 of 3 |
| `flip-direction` | 2.7% | 0 of 3 |
| `trial-strength` | 2.7% | 0 of 3 |
| `trial-direction` | 2.8% | 0 of 3 |
| `best-strength` | 2.0% | 0 of 3 |
| `best-direction` | 2.0% | 0 of 3 |
| `gates` | 2.9% | 0 of 3 |

- The network uses a correct calculator when it has one (`oracle`, `helper`).
- No rule finds the right inputs. The calculator's input bits stay at chance against `a` and `b`.
- The plain network's multiply, bit by bit (lowest first, one seed): 100%, 100%, 100%, 99%, 91%, 64%, 54%, 52%, 52%, 53%, 58%, 70%, 92%, 97%, 99%, 100%. This is the user's observation of 2026-12-03 in numbers: the outer bits are learned, the middle ones are a coin flip.

### 2. Keeping a calculator that already works

The same setup. The first million steps use `helper`, which sets the calculator up correctly. Then the helper is removed and the rule takes over for 4 million steps.

| Rule | Calculator right at the end | What happened |
|---|---|---|
| `flip-strength` | 3 of 3 | stays right, and repairs small slips |
| `trial-strength` | 3 of 3 | stays right |
| `trial-direction` | 2 of 3 | one seed lost it |
| `frozen` | 0 of 3 | drifts away slowly, to 52% on average |
| `flip-direction` | 0 of 3 | lost at once, all inputs go to 0 |
| `best-strength`, `best-direction` | 0 of 3 each | lost at once |
| `gates` | 0 of 3 | lost at once |

- `frozen` drifting shows that a working calculator needs upkeep: the earlier layers keep changing, and the input neurons move with them.
- `flip-direction` shows the trouble discussed on 2026-12-03. Near the right answer every slope is tiny. Read by direction alone, a slope of −0.0001 still means "flip this bit", at full strength.

### 3. Multiplication only, the calculator as the only route

16 input bits, 64 neurons, then 16 calculator input neurons and nothing beside them, then the 16 answer neurons. 8 seeds each (4 for the two `best` rules).

| Setup | Calculator right |
|---|---|
| `plain`, same shape | – (1.6% of answers right) |
| `flip-strength`, no starting wiring | 0 of 8 |
| `flip-strength`, starting wiring 4 | 7 of 8 |
| `flip-direction`, starting wiring 4 | 0 of 8 |
| `trial-strength`, starting wiring 4 | 0 of 8 |
| `trial-direction`, starting wiring 4 | 0 of 8 (two seeds reach about 88%) |
| `best-strength`, `best-direction`, starting wiring 4 | 0 of 4 each |
| `gates`, starting wiring 4 | 0 of 8 |

- This is the comparison of direction against direction and strength, under conditions where learning is possible. Only `flip-strength` learns.
- When it works it is fast. In one run the share of input bits that equal `a` and `b` went 51%, 66%, 74%, 79%, 80%, 85%, 92% and then 100%, measured every 10,000 steps. The calculator itself was right on under 4% of the examples until step 50,000, on 28% at step 60,000 and on all of them at step 70,000: a slow climb and then a snap.
- The one failed seed ended with input bits that agree with `a` on 50% to 69% of the examples and with `b` about as often, so with neither.
- `trial-strength` ended with every input neuron frozen at a constant 0 or 1, and `flip-direction` with every input at 0.

### 4. What `flip-strength` needs

Multiplication only, as in part 3, 8 seeds each.

| Changed | Calculator right |
|---|---|
| Starting wiring 0.5 | 0 of 8 |
| Starting wiring 1 | 3 of 8 |
| Starting wiring 2 | 8 of 8 |
| Starting wiring 4 | 7 of 8 |
| Starting wiring 8 | 3 of 8 |
| Starting wiring 16 | 0 of 8 |
| Input slopes multiplied by 0.3 | 7 of 8 |
| Input slopes multiplied by 3 | 0 of 8 |
| Input bits drawn at random in training (1 with a chance equal to the neuron value) | 0 of 8 |
| 48 ordinary neurons beside the calculator | 7 of 8 |
| 4-bit operands | 7 of 8 |
| 4-bit operands, no starting wiring | 0 of 8 |

- The starting wiring has a middle range that works. Too weak and the slopes say too little; too strong did not work either.
- Making the calculator's slopes larger hurt. Smaller did not.

### 5. All four operators

18-64-64-16, the calculator in the second in-between layer, starting wiring 4, `flip-strength`, 4 million steps.

| Setup | Seeds | Calculator right | Multiply answers at 99.9% |
|---|---|---|---|
| All four operators from the first step | 8 | 0 | 0 |
| Multiplication first for 300,000 steps | 16 | 14 | 13 |
| Multiplication first for 100,000 steps | 8 | 7 | 7 |
| Multiplication first, no starting wiring | 8 | 0 | 0 |

- From the first step, the calculator gets silenced. At the end its output is 0 on 26% to 68% of the multiply examples, and right on under 1%. See "the dead spot" below.
- In one seed the calculator is right but the answer layer follows it on only 72% of the multiply examples, also after three times more steps.
- In the runs that work, add, xor and copy end between 99.96% and 100%.

### 6. The calculator in a middle layer

18-64-64-64-16, starting wiring 4, `flip-strength`, 4 million steps.

| Setup | Seeds | Calculator right | Multiply answers at 99.9% |
|---|---|---|---|
| `plain` | 3 | – | 0 (4.4% of answers right) |
| `oracle`, calculator in the second layer | 3 | 3 | 3 |
| Second layer, multiplication first for 300,000 steps | 16 | 15, and the last at 99.89% | 14, one more at 99.89%, the last at 85% |
| Second layer, all four operators from the first step | 8 | 2 | 2 |
| Second layer, multiplication first, no starting wiring | 8 | 0 | 0 |
| Second layer, multiplication only, nothing beside the calculator | 8 | 8 | 8 |
| Third layer, multiplication first | 8 | 0 | 0 |
| Third layer, multiplication only | 8 | 0 | 0 |
| Third layer, `helper` | 3 | 3 | 3 |

- The second layer is the user's picture: ordinary neurons beside the calculator, one ordinary layer in front of it and one after it. This is the setup that works best.
- When the other operators join at step 300,000, the calculator slips and then recovers. At the next measurement, step 400,000, it was right on 75% to 99% of the multiply examples, depending on the seed.
- The seed whose multiply answers stood at 85% reached 100% with 12 million steps.
- With two ordinary layers in front of the calculator the rule finds nothing, even for multiplication alone. `helper` works there, so the placement itself is fine. Why the rule fails there is not known.

### 7. Showing the calculator's inputs to the next layer too

The user's question of 2026-12-04: would it help to put the calculator's input next to its output? With the option `--inputs-visible 1` the next layer sees the 16 input neurons beside the 16 output bits. Two versions were run:

- **With the ordinary slope:** the input neurons take the slope the next layer sends back, added to the slope from the flip rule.
- **Without it** (`--visible-inputs-learn 0`): the next layer sees the input neurons, but only the flip rule teaches them.

`flip-strength`, starting wiring 4. "Right" is as before, 99.9% or more.

| Setup | Inputs hidden (parts 3, 5, 6) | Shown, with the ordinary slope | Shown, without it |
|---|---|---|---|
| Multiplication only | 7 of 8 | 0 of 8 | 8 of 8 |
| Last in-between layer, multiplication first | 14 of 16 | 0 of 8 | 7 of 8 |
| Middle layer, multiplication first | 15 of 16 | 2 of 8 | 3 of 8 |
| Middle layer, all four operators from the first step | 2 of 8 | 0 of 8 | 2 of 8 |
| Middle layer, multiplication first, no starting wiring | 0 of 8 | 0 of 4 | – |
| Third layer, multiplication first | 0 of 8 | 0 of 8 | – |

- It does not help, and with the ordinary slope it hurts badly.
- In the middle layer the line at 99.9% is strict. Counting the runs where the calculator is right on 97% or more: 16 of 16 hidden, 4 of 8 shown with the slope, 6 of 8 shown without it. The others are under 1%.
- Claude's reading: the two slopes pull the input neurons in different directions. The flip rule wants them to be the bits of `a` and `b`; the ordinary slope wants them to be whatever feature lowers the loss right now. This fits part 4, where making the calculator's slopes three times larger also failed.
- Showing the inputs did not rescue any setup that failed before.

### 8. A calculator with eight commands

The task is unchanged: add, multiply, xor and copy. So `+` and `×` are the commands that give an answer directly, copy can be had as `a + 0` or `a or 0`, and no single command gives xor. Starting wiring 4 in every run, and `flip-strength` for the operands. "The calculator gives the answer" means its output is exactly the true answer of the example.

**From the start, the flip rule for all 19 inputs.** One operator alone, with the calculator as the only route to the answer (18, 64, 19, 16), 8 seeds for each form of `off`. Whole answers right:

| Operator trained | `zero` | `bits` | `neurons` | The calculator gives the answer |
|---|---|---|---|---|
| Multiply | 0.5% | 0.7% | 1.4% | never: 0 of 24 runs |
| Add | 12.8% | 17.8% | 85.8% | on under 1% of the examples |
| Xor | 7.1% | 5.8% | 43.8% | on about 1% |
| Copy | 100.0% | 100.0% | 100.0% | on 99.9% or more in 23 of 24 runs |

- Copy works through the calculator. The most picked command is `or` (`a or 0`) in 18 of the 24 runs, `and` in 3, `−` in 2 and `off` in 1.
- Multiply does not. The plain multiplier in the same setup was right in 7 of 8 runs (part 3).
- Add with the `neurons` form is not the calculator's doing. The network picks `off` (the most picked command in 8 of 8 runs) and learns add in the passed-through neurons, as a plain network would. 3 of 8 runs reached 99.9%.
- Xor with the `neurons` form is the same: `off` is the most picked command in 6 of 8 runs, and 2 of 8 reached 99.9%.
- The single runs behind these two means lie far apart (add from 5.0% to 100.0%, xor from 5.8% to 100.0%), so the means move a lot when a few runs end differently. After a later change to the program, which altered only its rounding, they came out as 85.8% and 43.8% where they had been 81.9% and 10.3%, and the copy count as 23 of 24 where it had been 24 of 24. The counts of runs with the calculator right, in the tables below, stayed as they were.

All four operators, the calculator in the middle layer (18, 64, 64, 64, 16), 8 seeds each:

| Setup | Calculator right, `zero` / `bits` / `neurons` | Multiply answers right |
|---|---|---|
| All four operators from the first step | 0 / 0 / 0 of 8 | 3.5% to 3.9% |
| Multiplication first, 300,000 steps | 0 / 0 / 0 of 8 | 3.6% to 3.9% |
| `oracle`: the calculator is fed the true inputs, no starting wiring | 3 / 3 / 3 of 3 | 100.0% |

- Multiply ends where the plain network is (4.4%). As a mean over the runs, the calculator's output is the true answer on under 5% of the examples of any operator.
- The `oracle` runs show the layers after the calculator are not the problem: add, multiply and copy are 100.0% right there.
- One oddity in the `oracle` runs: with the `bits` and `neurons` forms xor stayed at 10.0% in 3 of 3 runs, where the `zero` form gave 100.0%. The numbers fit an answer of `a or b` in place of `a xor b`. Not looked into.

**What the command neurons do.** Multiplication only, the calculator as the only route, 8 seeds. The operands keep `flip-strength`; only the treatment of the three command neurons changes. Runs with the calculator right:

| Command neurons | `zero` | `bits` | `neurons` |
|---|---|---|---|
| Flip rule, as above | 0 | 0 | 0 |
| Flip rule, slopes ten times smaller | 0 | 0 | 0 |
| Flip rule, input bits drawn at random by neuron value | 0 | 0 | 0 |
| Flip rule, started on `×` | 0 | 0 | 0 |
| Flip rule, started on `×`, ten times smaller | 0 | 0 | 0 |
| No slope at all, started on `×` | 5 | 5 | 5 |
| Real loss change (`trial-strength`) | 0 | 1 | 0 |
| Real loss change, ten times smaller | 0 | 0 | 0 |
| Real loss change, started on `×` | 5 | 5 | 5 |
| Real loss change, started on `×`, ten times smaller | 7 | 7 | 7 |
| Real loss change, direction only, started on `×`, ten times smaller | 8 | 3 | 6 |
| Real loss change, started on `+`, ten times smaller | 0 | 0 | 0 |
| Real loss change, started on `off`, ten times smaller | 0 | 0 | 0 |

- **With the flip rule the command never settles.** In rows 1, 2, 4 and 5 a single command was picked for 99% or more of the inputs in 3 of 96 runs. In the others the command changes from input to input, and the operand bits match `a` and `b` on about half the bits, which is chance. The runs started on `×` end on other commands, mostly `off` and `or`.
- **With the real loss change it always settles, on any command.** All 144 runs of the six rows that use it with direction and strength ended with one command for every input. Without a starting command the 24 runs landed on `off` 13 times, `and` 7, `or` 2, `/` once and `×` once. The run that landed on `×` is the one run that learned to multiply.
- **Started on `×` and left there, it is the multiplier of part 3 again.** The command does not move in the runs that work. That is a given answer, not a found one.

**All four operators, with the real loss change for the command neurons.** Middle layer, 8 seeds for each form of `off`:

| Setup | Calculator right | Commands picked at the end |
|---|---|---|
| Multiplication first | 0 / 0 / 0 of 8 | one command for every operator in 24 of 24 runs: `and`, `/`, `or`, `+`, `not` or `off` |
| Started on `×`, ten times smaller, multiplication first | 5 / 5 / 5 of 8 | `×` for every operator, in every run |
| Started on `off`, ten times smaller | 0 / 0 / 0 of 8 | `off` for every operator, in every run |

- The command never came to depend on the operator. Each run ends with one command for everything.
- The middle row is the multiplier of part 6 again, where 15 of 16 runs were right.
- In the middle row the three forms of `off` give the same numbers to the last digit, because `off` is never picked.

**Keeping the commands.** The `helper` rule for the first 300,000 steps aims the 19 input neurons at the true inputs: `a`, `b`, `+` for add; `a`, `b`, `×` for multiply; `a`, 0, `+` for copy; `a`, `b`, `off` for xor. Then training goes on alone for 3.7 million steps. 8 seeds for each form of `off`:

| Rule after the helper phase | Calculator right | All four operators 99.9% right or more |
|---|---|---|
| `flip-strength` for all 19 inputs | 8 / 8 / 8 of 8 | 8 / 8 / 8 of 8 |
| `flip-strength` for the operands, real loss change for the command | 8 / 8 / 8 of 8 | 8 / 8 / 8 of 8 |

- Every operator is 100.0% right in all 48 runs. `+` is still picked for add and copy and `×` for multiply, in every run.
- With the flip rule and the `zero` form, xor moved off the `off` it was taught: `or` is the most picked command for xor in 6 of 8 runs. With the other two forms, and with the real loss change, xor stays on `off`.
- This is part 2 again, on a larger calculator: the rule keeps what it has, and does not find it.

**Which form of `off` works best.** None of them makes the network use the calculator, and all of them keep a taught one. The differences seen:

- **`neurons`** is the only form the network uses as a switch. In the first four-operator table, in the runs with multiplication first, `off` is the most picked command in most cases (25 of 32 pairs of run and operator), and the passed-through neurons then do ordinary work. That is why add alone reaches 85.8% there.
- **`zero`** gives the next layer nothing. The picks stay a mix of `or`, `and`, `not` and `off`.
- **`bits`** showed no advantage over `zero`.

### 9. Two calculators in a row: `a·x + b`

The second task. `flip-strength` at both calculators, the starting wiring 4 from the last calculator to the answer, 8 seeds and 4,000,000 steps in every row.

- **"Whole answers right"** is measured on the fixed sample.
- **"Multiplier right"** means its output is exactly `a·x` on at least 99.9% of the sample. **"Adder right"** means its output is exactly the answer, `a·x + b`, on at least 99.9%.
- **"`b` = 0 first"** lasts 300,000 steps. "Joined" and "starts at zero" are the options described above, with 4 and 2.

**From random weights.**

| Setup | Whole answers right | Multiplier right | Adder right |
|---|---|---|---|
| Plain, 24-64-64-16 | 1.2% | – | – |
| Plain, 24-64-64-64-16 | 0.9% | – | – |
| Plain, `b` = 0 first | 1.5% | – | – |
| Multiplier alone | 1.6% | 0 of 8 | – |
| Multiplier alone, `b` = 0 first | 23.2% | 0 of 8 | – |
| Both, joined | 0.7% | 0 of 8 | 0 of 8 |
| Both, joined, `b` = 0 first | 1.0% | 0 of 8 | 0 of 8 |
| Both, not joined, `b` = 0 first | 0.9% | 0 of 8 | 0 of 8 |
| Both, joined, one more layer after the adder, `b` = 0 first | 1.1% | 0 of 8 | 0 of 8 |
| Both, joined, one more layer in front of the multiplier, `b` = 0 first | 1.1% | 0 of 8 | 0 of 8 |
| Both, joined, the adder starts at zero | 0.7% | 0 of 8 | 0 of 8 |
| Both, joined, the adder starts at zero, `b` = 0 first | 26.8% | 1 of 8 | 0 of 8 |
| The same, the adder as the only route to the answer (24-64-32-16) | 0.8% | 0 of 8 | 0 of 8 |

- No setup learned the task. Two calculators with nothing taught end where the plain network is.
- **The multiplier alone is found and then lost.** With `b` = 0 first it was right at step 200,000 in 8 of 8 runs. After `b` joined it came apart: at the end its output is `a·x` on 27.9% of the sample (0.0% to 60.0% over the runs).
- **Behind an adder with random weights it is not found at all.** In the five rows with both calculators and no zero start, its output was `a·x` on at most 0.3% of the sample at step 200,000, as a mean over the runs.
- **Behind an adder that starts as a pass-through it is found in half the runs.** In the row with 26.8% the multiplier was right at step 200,000 in 4 of 8 runs. At the end it still is in 1, and the adder is right in none.
- That one run has 97.4% of whole answers right, while the adder's output is the answer on 0.4% of the sample. Bit 11 of the adder's second operand is 1 on 97.4% of the examples, a bit that `b` never has. So the adder adds something else, and the answer layer reads its output in another way. Not looked into further.

**With teaching.** The `helper` rule aims a calculator's input neurons at its true inputs. Where a number of steps is given, the helper runs for that many steps and the flip rule goes on alone after it. Joined unless the row says otherwise. The four rows with `oracle` or with the helper for the whole run have no starting wiring at all.

| Setup | Whole answers right | Runs with 99.9% or more | Multiplier right | Adder right |
|---|---|---|---|---|
| `oracle`: both calculators are fed their true inputs | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| `helper` for the whole run | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for both, 300,000 steps | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for both, 50,000 steps | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for both, 300,000 steps, not joined | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for the adder only, 300,000 steps | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for the adder only, 50,000 steps | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for the adder only, 20,000 steps | 100.0% | 8 of 8 | 8 of 8 | 8 of 8 |
| Helper for the adder only, 5,000 steps | 68.2% | 0 of 8 | 1 of 8 | 0 of 8 |
| Helper for the adder only, 300,000 steps, not joined | 13.4% | 1 of 8 | 1 of 8 | 1 of 8 |
| Helper for the adder only, 300,000 steps, `b` = 0 first | 25.5% | 1 of 8 | 1 of 8 | 1 of 8 |
| Helper for the multiplier only, 300,000 steps | 99.4% | 4 of 8 | 8 of 8 | 4 of 8 |
| The same, the adder starts at zero | 99.4% | 6 of 8 | 8 of 8 | 6 of 8 |
| Multiplier alone, `oracle` | 95.2% | 0 of 8 | 8 of 8 | – |
| Multiplier alone, `helper` for the whole run | 95.5% | 0 of 8 | 8 of 8 | – |
| Multiplier alone, helper for 300,000 steps | 9.6% | 0 of 8 | 0 of 8 | – |

- **A taught chain is kept.** After a helper phase for both calculators, the flip rule held both for the rest of the run in 24 of 24 runs.
- **Teaching the adder alone is enough, for 20,000 steps.** In those rows nothing aims the multiplier's inputs at `a` and `x`. The helper does aim the adder's first operand at the product, and through the wiring that is a target for the multiplier's output.
- **The multiplier is found during that phase, not after it.** The eight runs of the 50,000-step row were repeated with a measurement every 25,000 steps: both calculators were right at step 25,000 in 8 of 8.
- **It needs the wiring between the two**, where the helper for both did not: 1 of 8 without it.
- **It does not go together with `b` = 0 first:** 1 of 8. While `b` is 0, the helper aims the adder's second operand at 0, and the phase ends with the helper.
- **Teaching the multiplier alone gives nearly the same answers, in more than one way.** In all 16 runs of the two rows the multiplier stayed right and whole answers ended at 95.5% or more.
  - In 10 of them the adder's output is the answer itself. In 3 of those 10 the adder is fed other operands than `a·x` and `b`, with the same sum: its input bits agree with the true ones on 95% to 98%.
  - In the other 6 the adder's output is the answer on 29% to 89% of the sample, and whole answers are right on 95.5% to 99.85%. So the layer after the adder corrects it.
  - What the adder is at step 200,000, still inside the helper phase, it stays: the counts of right adders at that step are the same 4 and 6.
- **A taught multiplier alone is not kept.** Its output was `a·x` on 12.9% of the sample at the end, and right in none of 8 runs. With the adder behind it, it stayed right in 40 of 40 runs: the three rows with a helper for both and the two with a helper for the multiplier only.
- **The multiplier alone cannot do the task even with its true inputs:** 95.2%, and no run above 98.1%. The ordinary layer after it has to add `b` to the product.

**The parts alone.** One operation, still with 24 input bits: `a + b` with `x` always 1, or `a·x` with `b` always 0. "Calculator right" compares its output with the answer of that part.

| Task | Setup | Whole answers right | Runs with 99.9% or more | Calculator right |
|---|---|---|---|---|
| `a + b` | Plain, 24-64-64-16 | 100.0% | 8 of 8 | – |
| `a + b` | Adder in the second layer, beside 32 ordinary neurons | 96.0% | 3 of 8 | 0 of 8 |
| `a + b` | Adder as the only route to the answer (24-64-32-16) | 74.1% | 0 of 8 | 0 of 8 |
| `a + b` | Adder in the second layer, `helper` for the whole run | 100.0% | 8 of 8 | 8 of 8 |
| `a·x` | Plain, 24-64-64-16 | 6.3% | 0 of 8 | – |
| `a·x` | Multiplier as the only route to the answer (24-64-16-16) | 75.1% | 6 of 8 | 6 of 8 |

- **The flip rule does not find the adder.** Its output is the sum on at most 0.1% of the sample in each of the 16 runs.
- As the only route it is still used: whole answers reach 47.9% to 99.2%. The network feeds the adder something else and the answer layer reads the output in its own way.
- Beside ordinary neurons the adder makes things worse than no calculator: 96.0% against 100.0%.
- The multiplier in the same place is found in 6 of 8 runs, as in part 3 (7 of 8 there).

## What the runs say

### Direction and strength

- **Strength is needed in the size of the step.** Every rule that pushes at full strength once it has picked a direction or a target failed, both at keeping a working calculator and at finding one. That covers `flip-direction`, `best-direction` and also `best-strength`, which uses strength only to choose.
- **The user's first rule** (an expected result, then a picked combination) is `best-direction`. It failed everywhere, for the reason found in the discussion: a bit has no room for strength.
- **The exact measurement did worse than the estimate at finding.** `trial-strength` keeps a working calculator but never found one; its input neurons froze at constant values.
- **Claude's reading of that, not tested:** the estimate is one-sided. The slope on an output bit that is already right is close to zero, so breaking that bit looks free, while fixing a wrong bit counts in full. The estimate therefore keeps flipping bits as long as anything is wrong, and settles only when everything is right. The exact measurement weighs a fixed bit against a broken one, sees no gain in most single flips, and stays where it is.

### Gates

The `self-test` compares the chain rule through the gates with the flip test, over every input and every pair of input bit and output bit.

| | |
|---|---|
| Wrong products of the gate circuit | 0 of 65,536 |
| Flips that change an output bit: the gates agree on the direction | 96.8% |
| Flips that change an output bit: the gates say nothing happens | 3.2% |
| Flips that change nothing: the gates invent an effect | 24.7% |

- A single gate agrees with the flip test exactly. The errors come from one input bit reaching an output along several paths, which the chain rule counts once per path.
- In training, `gates` neither kept nor found a working calculator.
- This answers the Karnaugh question of 2026-12-03 for hard bits: gates add nothing over flipping, and they are less accurate. Gates fed with values that are not bits were not tested.

### The dead spot at zero

- At 0 × 0 no single flip changes the product, so every flip rule sees no reason to move.
- With all four operators from the first step, the calculator ended up giving 0 on about half of all examples (part 5).
- Claude's reading: at the start the calculator's output is noise for add, xor and copy, which are three examples out of four. The cheapest fix for the network is to push the calculator's inputs towards 0, and multiplication gets stuck there with them.
- This is the open question "each bit is tested alone" in its concrete form.
- Ordinary multiplication has the same spot: the slope of `x × y` is zero when both are zero.

### What the calculator does for the other operators

Measured in the 16 middle-layer runs of part 6, on add, xor and copy examples.

| The calculator's output is | Share of those examples |
|---|---|
| 0 | under 1% |
| exactly `a * b` | about 1% (at most 3.4% for one operator in one run) |
| something else | the rest |

- So the network does not switch the calculator off for the other operators, and it does not go on multiplying `a` by `b` either. It feeds the calculator something else there.
- What that is, and whether the later layers use it or overrule it, was not looked at.

### Choosing a command

From part 8. The measurements are in the tables there; the explanations are Claude's reading and were not tested further.

- **The one-sided estimate does not suit a command bit.** Flipping an operand bit changes a few output bits. Flipping a command bit swaps the whole result, about half of the 16 bits. The estimate counts every wrong bit that would be fixed in full, and a bit that is already right has a slope near zero, so breaking it costs almost nothing. Whenever the answer is wrong, another command looks better than the current one, whichever it is. That fits the command never settling under the flip rule, and settling in every run under the real loss change.
- **The same property helped the operands.** In "Direction and strength" above, the estimate's restlessness is what lets it find `a` and `b`. For a command it only keeps the operands from learning, because they learn against a command that changes under them.
- **The real loss change decides too early.** At the start the operands are noise, and no command is better than another. The command settles on whichever looks slightly better, the operands then adapt to that command, and `×` never gets a turn. `×` only pays once the operands are `a` and `b`, and the operands only become `a` and `b` under `×`.
- **Nothing ties the command to the operator.** In no run from the start did the command come to depend on the operator. It did hold a dependence it was taught.

### Two calculators in a row

From part 9. The counts are in the tables there; the explanations are Claude's reading and were not tested further.

- **Slopes do pass through two calculators.** The flip rule at the adder gives slopes for its first operand, the weights carry them to the multiplier's output, and the flip rule at the multiplier turns them into slopes for its inputs. That path found the multiplier in 4 of 8 runs behind a pass-through adder, and held it in 40 of 40 runs once it was taught.
- **The adder is the weak part, not the chain.** The flip rule did not find an adder even alone on `a + b`. Three things differ from the multiplier, and which of them matters was not tested:
  - The sum can be learned around the adder. A plain network gets `a + b` right, so little is left to push the adder's inputs. Nothing learns `a·x` around a multiplier.
  - A wrongly fed adder is still useful. Its output is a simple function of whatever goes in, and the runs with the adder as the only route show the network using it that way. A wrongly fed multiplier gives something close to noise.
  - Many pairs of operands have the same sum. Runs with a right adder fed it other pairs than `a·x` and `b`.
- **A calculator is kept only while the rest gets the answer fully right.** This fits "Direction and strength" above: the estimate keeps flipping bits as long as anything is wrong. Behind the multiplier alone the ordinary layer reaches about 95%, something is always wrong, and the multiplier is lost. With the adder the answer is right and both stay.
- **So the second calculator does two things here:** the adding, and keeping the first calculator in place.
- **An order of the examples was not enough.** `b` = 0 first finds the multiplier, and it is lost when `b` joins: by then nothing adds `b` well enough for the answer to be right.

### What has to be given

- **The starting wiring.** Without it, nothing ties the calculator's output to the answer. The network then uses the output as odd features, and the slopes it sends back lead nowhere near `a` and `b`.
- **Multiplication first.** It is a schedule of the examples, not a helper loss: nothing tells the network what to feed the calculator.
- Both are less than the helper loss of the dropped `CHAT.md` idea, but they are more than "by itself".
- **For the commands, more.** The only runs with working commands had a helper loss for the first 300,000 steps, which is what the idea set out to avoid. A starting command without it gives that one command for everything.
- **For two calculators in a row, a short helper phase for the last one.** 20,000 steps aimed at the adder's inputs, with both starting wirings, gave a working chain in 8 of 8 runs. 5,000 steps did not, and neither did any setup without a helper.

## Not tested

- The zeros of a polynomial, which the user suggested. The first degree, `a·x = b`, needs a division.
- Three or more calculators, two of the same kind, or one on every layer.
- Two calculators that each have commands.
- The other order, `(a + b)·x`, where the adder comes first.
- Why the flip rule finds a multiplier and not an adder. An adder with operands of 8 bits, or one whose operands cannot both carry the same number, was not tried.
- A helper phase for the adder between 5,000 and 20,000 steps.
- What the answer layer does in the runs where the answers are right and the adder's output is not.
- Testing all seven other commands in the backward pass, in place of the three that are one bit flip away.
- Other command codes. Which commands are one flip apart was not varied.
- A helper phase shorter than 300,000 steps, or a helper for the command neurons only.
- A task that needs the other commands. `−`, `/`, `and` and `not` are never the right answer to add, multiply, xor or copy.
- Why the `oracle` runs with passed-through operands give `a or b` for xor.
- Flipping two bits together, to leave the dead spot.
- Gates fed with values that are not bits.
- Other learning rates, layer widths or activation functions.
- Why two ordinary layers in front of the calculator fail.
- What the calculator is fed on add, xor and copy examples.
- Whether the one-sided estimate is really the reason `flip-strength` beats `trial-strength`.

## The discussion before the runs

Kept because the examples explain the rules. 2026-12-03.

### What arrives at the calculator

- The calculator's output bits are in the middle of the network. Ordinary layers lie between them and the answer.
- So the backward pass brings them what it brings any middle neuron: a slope, made from the next layer's slopes and weights.
- A slope has a direction and a strength. Negative means "the loss goes down if this value is higher".
- It is not a target. Nothing arrives that says "this bit should be 1" or "the result should be 12".

On the output layer this is different. There the target comes from outside the network (`calculate_output`), and the slope is `neuron - target`.

### The user's first rule, and its trouble

1. Read the expected result at the calculator's output.
2. Pick one combination of inputs that gives this result. That combination is the target of the calculator's input neurons.
3. Slope of each input neuron = `neuron - target`, the same formula as on the output layer.

Say the calculator computed 5 + 3 = 8. Take four output bits, lowest first, with these slopes from the next layer:

| Output bit | Value now | Slope | Wants | Expected bit |
|---|---|---|---|---|
| 0 | 0 | −0.30 | higher | 1 |
| 1 | 0 | +0.02 | lower | 0 |
| 2 | 0 | −0.01 | higher | 1 |
| 3 | 1 | +0.25 | lower | 0 |

- Read by direction alone, the expected result is 1 + 4 = 5.
- The slope on bit 2 is −0.01, which means "I hardly care". Without that bit the expected result is 1.
- So a slope of almost nothing moves the expected result from 1 to 5. The user's words: the network "would flip too much at first".

### The flip rule

The user's idea: work out how much each calculator input bit affects the output, and divide the blame between the input bits. This is `flip-strength`.

The same example, flipping bit 0 of the first number (5 becomes 4, the result becomes 7):

| Output bit | Before (8) | After (7) | Change | Slope | Change × slope |
|---|---|---|---|---|---|
| 0 | 0 | 1 | +1 | −0.30 | −0.30 |
| 1 | 0 | 1 | +1 | +0.02 | +0.02 |
| 2 | 0 | 1 | +1 | −0.01 | −0.01 |
| 3 | 1 | 0 | −1 | +0.25 | −0.25 |
| | | | | Sum | −0.54 |

- Flipping this input bit would lower the loss by about 0.54.
- Weak slopes stay weak: bit 2 added only 0.01 to the sum.
- How far an input bit reaches depends on the numbers, not on its position. In 4 + 2 = 6, flipping bit 0 of the first number changes one output bit; in 5 + 3 = 8 it changes all four, because the carry chain breaks. So the reach is measured on each example.

Claude's question of 2026-12-03, whether this number replaces the expected result and the picked combination, is answered by the runs: it does, and the rule built on the expected result does not work.

## Background

Carried over from the removed `CHAT.md`, shortened. This is the part that was not about the old experiment.

### Why a calculator inside a network

The user's argument, with Claude's additions.

- A network approximates arithmetic. A built-in calculator would let it compute exactly.
- A tool call is expensive: the model writes the call as text, waits, then reads the result.
- A model has to decide to call a tool, and often does not, because its own arithmetic feels right. A built-in calculator is just there.
- The errors do not vanish, they move: from the computing to reading the operands and writing the result. Copying bits is much easier for a network than multiplying.

### Earlier work

Found by web search in the original chat (November 2026), except the last two.

| Work | What it is |
|---|---|
| [IGC, Integrated Gated Calculator](https://arxiv.org/abs/2501.00684) (2025) | A non-trainable calculator inside Llama 3.1 8B, behind a gate, trained with a helper loss. The closest to a built-in calculator. |
| [OccamLLM](https://arxiv.org/abs/2406.06576) (2024) | The model's inner values steer a separate symbolic model that does the arithmetic in one step. |
| [Goodfire, "A Geometric Calculator Inside a Neural Network"](https://www.goodfire.ai/research/a-geometric-calculator) (2026) | Llama 3.1 8B grew its own approximate addition: numbers on circles, added by rotation. |
| [Percepta, "Can LLMs Be Computers?"](https://app.daily.dev/posts/can-llms-be-computers--wuueagzci) (2026) | A small transformer whose weights are a WebAssembly interpreter. |
| [Differentiable logic gate networks](https://arxiv.org/abs/2210.08277) (2022) | Each node is a soft mix of logic gates during training and is frozen to one gate afterwards. |
| [Difference Target Propagation](https://arxiv.org/abs/1412.7525) (Lee, Zhang, Fischer, Bengio, 2015) | Each layer gets a target instead of a slope, passed backward through a learned reverse of the layer. The user's first rule is this idea with an exact reverse. Checked by web search, 2026-12-03. |
| Neural Arithmetic Logic Units (2018), Neural Turing Machine (2014), Differentiable Neural Computer (2016) | Arithmetic and memory built into networks. From Claude's memory, not checked. |

Nobody was found putting a calculator on every layer.

### Traps that still apply

- **Keep the inputs binary.** Decimal digits into a binary calculator would force the network to learn base conversion, which is itself arithmetic and hides the effect.
- **Do not test on bit patterns never seen in training.** Training on numbers below 128 and testing above fails with any design, because the top bit is never 1 in training. Hold out combinations instead: never show cases where both numbers are 128 or more, then test on exactly those.

### Larger ideas, parked

The user's, from the original chat.

- Several calculators chained across layers, for example for (a + b) × c.
- "Pick and compute": four numbers and an instruction saying which two to use.
- A result carried across tokens, and a small memory with exact addresses, once a sequence model is involved.
- Programmable gates, set in training or by the model at run time.
