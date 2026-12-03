# EXPERIMENT.md: an exact calculator in a middle layer

Notes on the secondary experiment, so that the idea and the state of the discussion are not lost.

- **State:** in design since 2026-12-03. Nothing is built.
- **Decided:** only what this file marks as decided. The rest is the discussion so far.
- **Replaces:** the earlier idea in `CHAT.md` (a gate, four heads and a helper loss). The user dropped it as not interesting on 2026-12-03. That file is still in git history, last in commit `289d100`.

## The idea

The user's, 2026-12-03.

- **Where:** a hard-coded, exact calculator sits in one middle layer of the network. The same layer also has ordinary neurons.
- **How many:** the first thought was a calculator on every layer. One in the middle is enough to start with.
- **Size:** it can be small, "just a couple of bits on some layer".
- **Inputs:** some neurons feed the calculator. Their values have to become bits on the way in.
- **Outputs:** the calculator's output bits are read by the next layer through ordinary weights, like any neuron value.
- **No gate, no helper loss:** the network uses the calculator by itself. Nothing tells it when to use it or what to put in.
- **What plays the gate's role (Claude's remark):** the weights that leave the calculator's output bits. Weights near zero mean "not used".

The forward pass is the easy part. The backward pass is the experiment: the calculator has no slope, so ordinary backpropagation stops at it.

## The plain network to compare against

The state on 2026-12-03.

| | |
|---|---|
| Layers | 18, 64, 64, 16 |
| Activation | sigmoid |
| Learning rate | 0.1 |
| Examples per step | 1 |

The user's result after training:

| Operator | Learned |
|---|---|
| add | well |
| xor | well |
| copy `a` | well |
| multiply | only the outermost answer bits |

Why multiply fails in the middle (the user's reason, with Claude's detail):

- **Lowest bit:** it is just `a0 AND b0`.
- **Highest bits:** they are mostly decided by the top bits of `a` and `b`, the rough size of the product.
- **Middle bits:** each gets a contribution from every input bit, plus the carries from all the columns below.

These are observations, not measured numbers. `eval` (section 4 of `TODO.md`) is not written yet, and the experiment needs its numbers to compare against.

## The backward pass

### What arrives at the calculator

- The calculator's output bits are in the middle of the network. Ordinary layers lie between them and the answer.
- So the backward pass brings them what it brings any middle neuron: a slope, made from the next layer's slopes and weights.
- A slope has a direction and a strength. Negative means "the loss goes down if this value is higher".
- It is not a target. Nothing arrives that says "this bit should be 1" or "the result should be 12".

On the output layer this is different. There the target comes from outside the network (`calculate_output`), and the slope is `neuron - target`.

### First rule: an expected result and a picked combination

The user's first version.

1. Read the expected result at the calculator's output.
2. Pick one combination of inputs that gives this result. That combination is the target of the calculator's input neurons.
3. Slope of each input neuron = `neuron - target`, the same formula as on the output layer.
4. From there back to the network's input, the backward pass is the ordinary one.

Step 3 is fine. The trouble is step 1.

### The trouble: a bit has no room for strength

Say the calculator computed 5 + 3 = 8. Take four output bits, lowest first, with these slopes from the next layer:

| Output bit | Value now | Slope | Wants | Expected bit |
|---|---|---|---|---|
| 0 | 0 | −0.30 | higher | 1 |
| 1 | 0 | +0.02 | lower | 0 |
| 2 | 0 | −0.01 | higher | 1 |
| 3 | 1 | +0.25 | lower | 0 |

- Read by direction alone, the expected result is 1 + 4 = 5.
- The slope on bit 2 is −0.01, which means "I hardly care". Without that bit the expected result is 1.
- So a slope of almost nothing moves the expected result from 1 to 5, and the combination picked for 5 shares nothing with the one for 1.
- At the start of training it is worse. The next layer's weights are random, so all the slopes are small and random, and the expected result is close to a random number. The user's words: the network "would flip too much at first".

### Current rule: blame each input bit by flipping it

The user's idea, 2026-12-03: work out how much each calculator input bit affects the output, and divide the blame between the input bits. Claude made it concrete as below.

For each calculator input bit:

1. Flip that one bit and run the calculator again.
2. For each output bit, note the change: +1, −1 or 0.
3. Multiply each change by the slope of that output bit, and add them up.

The sum is the blame of that input bit: about how much the loss would move if the bit were flipped.

The same example, flipping bit 0 of the first number (5 becomes 4, the result becomes 7):

| Output bit | Before (8) | After (7) | Change | Slope | Change × slope |
|---|---|---|---|---|---|
| 0 | 0 | 1 | +1 | −0.30 | −0.30 |
| 1 | 0 | 1 | +1 | +0.02 | +0.02 |
| 2 | 0 | 1 | +1 | −0.01 | −0.01 |
| 3 | 1 | 0 | −1 | +0.25 | −0.25 |
| | | | | Sum | −0.54 |

Flipping this input bit would lower the loss by about 0.54.

- **Weak slopes stay weak:** bit 2, with its −0.01, added only 0.01 to the sum. Nothing is rounded to "should be 1".
- **One number per input bit:** flipping bit 1 of the first number instead (5 becomes 7, the result becomes 10) changes only output bit 1. Its sum is +0.02, so that flip would make things slightly worse.
- **Cost:** one extra calculator run per input bit.
- **Same idea as a numerically estimated slope** (section 7 of `TODO.md`): change one value a little and see how the loss moves. For a bit, the smallest change is a flip.

How far an input bit reaches depends on the numbers, not on its position:

| Before | Flip bit 0 of the first number | Output bits that change |
|---|---|---|
| 4 + 2 = 6 | 5 + 2 = 7 | bit 0 only |
| 5 + 3 = 8 | 4 + 3 = 7 | all four, because the carry chain breaks |

This is why the reach is measured on each example and not read from a fixed table.

### Where the discussion stopped

Claude's last question, not answered yet:

> With one number per calculator input bit that says how the loss moves when that bit changes, do you still need the expected result and the picked combination, or can this number do their job?

## Open questions

Raised in the discussion:

- Does the blame from flipping replace the first rule (the expected result and the picked combination)?
- Each input bit is tested alone. What does that miss when several bits would have to change together?
- Does it start to learn at all from random weights? Claude cannot tell in advance, which is what makes this worth trying.

Not discussed yet (Claude's list):

- How the blame of an input bit becomes the slope of the neuron behind it, given that the neuron holds a value such as 0.75 and the calculator sees a bit.
- What the calculator computes, and how many bits go in and come out.
- Which layer it sits in, and how many ordinary neurons are beside it.
- How to measure the result against the plain network.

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
| [Difference Target Propagation](https://arxiv.org/abs/1412.7525) (Lee, Zhang, Fischer, Bengio, 2015) | Each layer gets a target instead of a slope, passed backward through a learned reverse of the layer. The first rule above is this idea with an exact reverse. Checked by web search, 2026-12-03. |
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
