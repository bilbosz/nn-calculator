# CHAT.md — Calculator module inside a neural network

Notes from a conversation with Claude (17–18 November 2026). Written as a hand-off so the
work can continue in Claude Code.

## How I want to work

- I want to build and play with this **myself**. Do not run the experiments for me or hand
  me finished results unless I ask.
- Start with **just the calculator** plus one or two tasks that do not need it. Add more
  later.
- Explanations and small examples are welcome. Full scripts only on request.

## The idea

Put a literal, exact calculator inside a neural network so it can "think in numbers"
instead of approximating arithmetic with fuzzy activations.

My sketch:

- One neuron acts as a **gate** that activates the calculator.
- Other neurons carry the **operands as binary numbers**.
- The **function** (which operation) is also encoded in binary.
- Backpropagation should punish using the calculator when the result is wrong.
- Originally: a calculator in **every** transformer layer.

## Prior art

Found by web search during the chat:

- **IGC — Integrated Gated Calculator** (Dietz & Klakow, Saarland University, Jan 2025).
  A calculator module inserted into Llama 3.1 8B, fine-tuned on synthetic data. Three
  parts: input mapping, a non-trainable calculator running on the GPU, output mapping.
  Runs in a single pass with no external tool and no intermediate tokens. Sits after one
  specific layer and fires on an anchor token, once per sample. About 17M parameters.
  Uses an auxiliary loss. Near-perfect on BigBench Arithmetic. Limitation: numbers have a
  fixed maximum length. This is the closest thing to my sketch.
- **OccamLLM** (MIT, NeurIPS 2024). The LLM's hidden states control a separate symbolic
  model (OccamNet) that does the arithmetic in one autoregressive step. The Llama 3
  version reached 100% on single operations (+, −, ×, ÷, sin, cos, log, exp, sqrt).
- **Goodfire, "A Geometric Calculator Inside a Neural Network"** (May 2026).
  Interpretability result: Llama 3.1 8B grew its own addition module in layer 18. It
  represents numbers on circles and adds by rotation. The same mechanism handles plain
  sums, weekdays and months. Models build their own approximate calculators.
- **Percepta, "Can LLMs Be Computers?"** (March 2026). A small standard transformer whose
  weights implement a WebAssembly interpreter, so compiled C programs execute inside the
  model for millions of steps without an external tool. Not a bolt-on module: the weights
  themselves are the computer.
- **Differentiable logic gate networks** (Petersen et al., NeurIPS 2022, plus follow-ups).
  Each node is a soft blend of logic gate types during training, then is frozen to its
  most likely gate. The hardened circuit maps directly to an FPGA or ASIC.

Mentioned from Claude's memory, not verified by search:

- **Neural Arithmetic Logic Units** (DeepMind, 2018): add/multiply primitives built into
  network layers, before LLMs.
- **Neural Turing Machine** (2014) and **Differentiable Neural Computer** (2016), both
  DeepMind: networks with addressable memory using soft addressing. Hard to train and
  scale; attention over the context took over the memory role.

Nobody was found putting a calculator in every layer.

## Is it viable?

Yes, in principle. The weak point is the training signal.

### The gradient wall

A real calculator is discrete. Flip one input bit and the output jumps, so there is no
slope telling the network which bit was wrong. Backprop cannot pass through it.

Consequence of "punish the gate when the result is wrong": the gate is the only neuron
that gets a usable signal, and what it learns is "do not use the calculator". Early in
training the operand bits are garbage, the calculator outputs noise, the gate shuts, and
it never reopens. This is the **gate collapse** to watch for.

### Fixes

1. **Supervise the inputs directly.** During training the correct operands and operation
   are known, so add an auxiliary loss on those bits. This is what IGC does.
2. **Straight-through estimator.** Treat rounding-to-bits as smooth on the backward pass.
   Crude but widely used. Note it only helps for the rounding step; it does not create a
   gradient through the calculator itself.
3. **Soften the calculator.** Treat bits as probabilities: AND = a·b, XOR = a + b − 2ab.
   A binary adder then becomes differentiable. Gradients get weak through long carry
   chains, and multiplication is worse.

### Errors do not vanish, they move

The calculator is exact, but the wiring around it is learned: pulling the right operands
out of the vectors, picking the operation, writing the result out. Errors move from the
computing to the reading and writing. Still a big improvement, because copying bits is
much easier for a network than multiplying.

### Every layer vs a few layers

Each calculator layer needs its own learned encoder and decoder between fuzzy vectors and
exact bits. Claude's guess: a few calculator layers at different depths capture most of
the benefit.

## Would big models benefit?

My argument: tool calls are expensive. The model has to generate the call as text, wait,
then read and use the result. A built-in calculator could make even big models compute
without errors, if they use it.

Claude's view:

- Agreed on cost, plus one more: a model must **decide** to call a tool and often does
  not, because its mental arithmetic feels right. A built-in calculator removes the
  decision; it is just available mid-thought.
- Why labs have not done it: a tool call is one general mechanism (arithmetic, code,
  search). A built-in calculator covers only arithmetic and means changing the
  architecture and retraining.
- Cheap when unused, because the gate stays shut.
- Untested at frontier scale. The convincing experiment would be whether the module
  improves multi-step word problems, not just bare sums.
- Best niche today: small, fast, on-device models where a tool call is costly.

## Extensions I proposed

- **Carry the result across tokens.** The module holds a result and attention tells later
  tokens it is there. Claude: this fits transformers as they are. Later tokens can attend
  to the internal states of earlier positions, so writing the result into the stream where
  the module fired is enough. No new mechanism needed.
- **Small internal addressable memory.** Same mechanism with exact binary addresses.
  Cleaner at runtime than the soft addressing of NTM/DNC, but brings back the gradient
  wall, with the same fixes.
- **Programmable FPGA-like gates.** Two versions: learned at training time (differentiable
  logic gate networks) or configured at runtime by the model (closest: Percepta).

Claude's caution: training gets harder as the module gets more general. A calculator has
a few operations and known correct operands to supervise. A runtime-configured circuit has
a huge space of settings, a wrong one gives no hint, and there is no "correct circuit"
label. At that point the model is writing a program, which token output already does.
Suggested sweet spot: a small set of fixed, exact primitives (arithmetic, compare, memory
read/write) that can be chained across layers and tokens.

## The experiment to build first

Attach the calculator to the simplest possible network. Two tasks need it, two do not.

### Task

Input: two 8-bit numbers `a` and `b`, plus a 2-bit instruction (18 input bits).
Output: 16 bits.

| Instruction | Meaning              | Calculator needed? |
|-------------|----------------------|--------------------|
| 00          | a + b                | yes                |
| 01          | a × b                | yes                |
| 10          | a XOR b (bit by bit) | no                 |
| 11          | copy a               | no                 |

Data is generated randomly on the fly. No dataset needed.

### Calculator

- Hard-coded, exact, no trainable parameters.
- Knows only add and multiply, so its function code is **one bit**.
- Takes two 8-bit operands, returns 16 bits (255 × 255 fits in 16 bits).
- No gradient passes through it.

### Network

- One hidden layer reads the 18 input bits.
- Four heads come off it:
  - operand bits (16)
  - function bit (1)
  - gate (1)
  - the network's own guess (16)
- Operand and function bits are thresholded to 0/1 before entering the calculator.
- Output = gate × calculator result + (1 − gate) × own guess.

### Losses

- **Main loss:** output bits against the correct answer.
- **Auxiliary loss:** operand bits and function bit against the true ones, applied only on
  add and multiply examples.
- **Gate:** no label of its own. It learns only from the main loss.

### How "copy a" works

The network does it alone through the guess head, with the gate near 0.

- Target: low 8 output bits equal `a`'s bits, high 8 bits are zero.
- Each output bit must be on exactly when the matching bit of `a` is on and the
  instruction is 11. One hidden neuron can detect that:
  `h = ReLU(a_i + instr_0 + instr_1 − 2)`, which is 1 only when all three are 1.
  Eight such neurons cover the copy. Training finds something equivalent on its own.
- The instruction bits matter because the same guess head must output XOR for
  instruction 10.
- Meanwhile the calculator still runs on whatever the operand heads emit, but its result
  is multiplied by a gate near 0.
- **Shortcut the network may find:** copy as a + 0 through the calculator. The auxiliary
  loss does not constrain the operand heads on copy examples, so this is possible. Not a
  bug. The gate value on copy examples shows which solution it chose.
- Copy is a sanity check: if it fails, the problem is in the plumbing.

### Things to try

1. **Gate per instruction.** Should approach 1 for add and multiply, 0 for XOR and copy.
2. **Remove the auxiliary loss.** Does the gate shut everywhere (gate collapse)?
3. **Rarer calculator use.** Make add and multiply only 10% of examples. Does the gate
   still learn to open?
4. **Fewer hidden units.** Shrink the layer until multiplication fails without the
   calculator but works with it.
5. **Baseline.** Same network with no calculator. How bad is multiplication?

### Traps

- **Keep inputs binary at first.** Feeding decimal digits into a binary calculator forces
  the network to learn base conversion, which is itself arithmetic and hides the effect.
- **Do not test on unseen bit patterns.** An earlier suggestion was to train on numbers
  below 128 and test above. That fails even with the calculator: the top bit is never 1
  in training, so the network never learns to pass it through. Hold out **combinations**
  instead, for example never show cases where both numbers are 128 or more, then test on
  exactly those.

### Not decided yet

Bit order (LSB or MSB first), hidden layer size, optimizer and learning rate, batch size,
framework details. PyTorch was assumed but nothing has been written or run.

## Later steps (parked)

- **"Pick and compute".** Four 8-bit numbers plus a one-hot instruction such as "add 1st
  and 3rd", "multiply 2nd and 4th", "copy 2nd". The network must also learn which
  operands to route into the calculator.
- **Chaining.** A second calculator layer, trained on (a + b) × c, with the first result
  carried forward. A small version of the "several layers" idea.
- **Decimal input** with a decimal-digit calculator, once the binary version works.
- **Memory module** and **result carried across tokens**, once a sequence model is
  involved.

## Sources

- IGC: https://arxiv.org/abs/2501.00684
- OccamLLM: https://arxiv.org/abs/2406.06576 (code: https://github.com/druidowm/OccamLLM)
- Goodfire, geometric calculator: https://www.goodfire.ai/research/a-geometric-calculator
- Percepta, "Can LLMs Be Computers?" (summary): https://app.daily.dev/posts/can-llms-be-computers--wuueagzci
- Deep Differentiable Logic Gate Networks: https://arxiv.org/abs/2210.08277
- Convolutional Differentiable Logic Gate Networks: https://arxiv.org/abs/2411.04732
- Scalable Interconnect Learning in Boolean Networks: https://arxiv.org/abs/2507.02585
