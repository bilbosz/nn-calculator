# EXPERIMENT.md: an exact calculator in a middle layer

Notes on the secondary experiment: the idea, what Claude's reference runs showed, and what is still open.

- **State:** a reference implementation exists in `experiment/`, written and run by Claude on 2026-12-04 at the user's request. The user has not built their own version.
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

### The starting wiring

An option, `--calculator-to-answer W`. Before training, the weight from calculator output bit j to answer bit j is set to `W`, and the bias of that answer neuron to `−W / 2`. With a layer in between, the bit is carried through neuron j of that layer in the same way. Every other weight is random as usual.

- It is a starting point, not a training signal. Training may change these weights like any others.
- It tells the network where the calculator's result belongs. It does not tell it what to feed in.

### Multiplication first

An option, `--first-operators '*' --first-steps N`. For the first `N` steps every example is a multiplication. After that all four operators are drawn as usual.

## Results

The tables are from `experiment/results/`, made by the job files in `experiment/jobs/`. Details such as single bits or single operators come from the full output of the runs, which is not stored; running a job file again gives the same numbers.

- **"Calculator right"** means its output is exactly `a * b` on at least 99.9% of all 65,536 multiply examples.
- **Percentages** are means over the seeds.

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

### What has to be given

- **The starting wiring.** Without it, nothing ties the calculator's output to the answer. The network then uses the output as odd features, and the slopes it sends back lead nowhere near `a` and `b`.
- **Multiplication first.** It is a schedule of the examples, not a helper loss: nothing tells the network what to feed the calculator.
- Both are less than the helper loss of the dropped `CHAT.md` idea, but they are more than "by itself".

## Not tested

- More than one calculator, or one on every layer.
- Operations other than multiplication.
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
