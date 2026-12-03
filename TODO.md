# TODO

Big things still to do, in the order we plan to do them. Tick items off as they land.

## 1. Task data (no network involved)

- [x] `Operator` enum, readable when printed
- [x] `Input` and `Output` structs
- [x] Random input generator with a fixed seed
- [x] True result for an input (`calculate_output`)
- [x] Print an example with its expected result
- [ ] Check a few results by hand, including the extremes (255 + 255, 255 * 255)

## 2. Network storage

- [x] One alias for the scalar type (`float`), used for neuron values, weights and biases
- [x] The list of layer sizes as the single source; every count derived from it
- [x] `Network` class holding two flat arrays: biases and weights
- [x] Check the derived counts at compile time (18, 64, 64, 16 → 6,272 weights, 144 biases)
- [x] Generate an initial network: small random weights, zero biases (`Network::create`)
- [x] A separate random generator for the network, with its own seed
- [x] Decide where neuron values live (working memory, not part of the network) and derive their count
- [ ] Index calculation (layer, neuron, incoming connection → array position) in one place
- [ ] Check a generated network: every weight inside the chosen range, biases zero, same seed gives the same weights

## 3. Save and load

- [x] Binary file, header first:
  - [x] `sizeof` the scalar type
  - [x] number of layers, then neurons per layer
  - [x] all header integers as native `std::size_t`
- [x] Body: all biases, then all weights, as raw arrays
- [x] Save reports a failed open and a failed write as separate errors
- [x] Load refuses a file whose scalar size, layer count or layer sizes don't match the program
- [x] Load checks that every read delivered the bytes it asked for
- [x] Load refuses a file with extra data after the weights
- [x] Every error has a readable message (`to_string`), printed by `main` with its own exit code
- [ ] Test: generate, save, load into a second network, compare every value for exact equality

## 4. Command line

- [x] One class per command, each parsing its own arguments; `main` dispatches through a `std::variant` and `std::visit`
- [x] Commands: `help [command]`, `new <out> [--seed N]`, `train <in> [out]`, `infer <in>`
- [x] No command: print usage and the list of commands
- [x] `new`: parse `<out>` and `--seed N`, with a message for every usage error
- [x] `new`: `run` creates the network (random seed unless `--seed` is given) and saves it; an existing output file is overwritten
- [x] `train`: parse `<in>` and the optional `<out>` (saved back to `<in>` when missing), with a message for every usage error
- [x] `train`: first Ctrl+C stops after the current step and saves; second Ctrl+C quits at once
- [ ] Save through a temporary file and `rename`, so a crash never leaves a half-written network
- [x] `infer`: parse `<in>`, with a message for every usage error
- [x] `infer`: one `a b op` per line from stdin (op: `+` `*` `^` `=`), the answer on stdout; EOF exits with 0
- [x] A usage-error exit code
- [ ] `eval <in>`: bits correct and whole answers correct, per operator
- [ ] Unit tests as a separate executable, run with `ctest`

## 5. Input and output conversion

- [x] `Input` → 18 neuron values (`a`, `b`, `op`; lowest bit first; 0.0 or 1.0)
- [ ] `Output` → 16 target values, same convention
- [x] 16 neuron values → `Output` (a value of 0.5 or more is a 1 bit)
- [ ] Test without a network: encode then decode every 16-bit value and get it back

## 6. Forward pass

- [x] Lesson: what one neuron computes, and the activation function
- [x] Calculate each layer from the one before it
- [x] Replace the `run_network` stub with the real calculation
- [ ] Test against a tiny network worked out by hand
- [ ] Measure the untrained network: bits correct and whole answers correct

## 7. Training

- [x] Lesson: the loss, a single number for how wrong an answer is
- [x] Lesson: backpropagation, how each weight contributed to the loss
- [ ] Compile-time check (`static_assert`) that the steepness function is the slope of `sigmoid`, by comparing it with a numerically estimated slope
- [ ] Backward pass
- [ ] Verify the backward pass against numerically estimated gradients (switch the scalar to `double` for this)
- [ ] Weight and bias update with a learning rate
- [ ] Training loop: random input, true result, forward, backward, update
- [ ] Progress report: loss, bits correct, whole answers correct, per operator

## 8. Making it learn well

- [ ] Release build for speed
- [ ] The innermost loops over the weights: `zip` there stops GCC from vectorizing (measured 2026-12-02, about 3 times slower in Release); measure the real program and rewrite them with a single counter
- [ ] Experiment with the number and width of the in-between layers
- [ ] Experiment with the learning rate
- [ ] Activation as one struct holding both the function and its steepness, so the two are written and picked together (the user's idea, 2026-12-02); decide whether the steepness is computed from the value or the sum, and whether the choice is per network or per layer
- [ ] Compare how well each of the four operators is learned
- [ ] Save the trained network and load it back for use without training

## 9. A secondary experiment (reference only, not a plan)

Not a current concern, and sections 1–8 are not shaped for it. The items below are one idea, an exact calculator inside the network, described in `CHAT.md`. The experiment will probably be different, so they are kept to refer to, not to work through.

### 9.1 The calculator module

- [ ] Hard-coded, exact, no trainable values: two 8-bit operands and one function bit (add or multiply) in, 16 bits out
- [ ] Test it against `calculate_output` for add and multiply

### 9.2 The network around it

- [ ] One in-between layer reading the 18 input bits
- [ ] Four heads on top of it: operand bits (16), function bit (1), gate (1), the network's own guess (16)
- [ ] Operand and function bits thresholded to 0 or 1 before they enter the calculator
- [ ] Output = gate × calculator result + (1 − gate) × own guess
- [ ] No gradient passes through the calculator

### 9.3 Losses

- [ ] Main loss: output bits against the true result
- [ ] Auxiliary loss: operand bits and function bit against the true ones, on add and multiply examples only
- [ ] Gate has no target of its own; it learns only from the main loss
- [ ] Lesson: how the gradient flows through the gate mix, and why it stops at the calculator

### 9.4 Things to try

- [ ] Gate value per operator: near 1 for add and multiply, near 0 for xor and copy?
- [ ] Remove the auxiliary loss: does the gate shut everywhere (gate collapse)?
- [ ] Make add and multiply only 10% of the examples: does the gate still learn to open?
- [ ] Shrink the in-between layer until multiply fails without the calculator but works with it
- [ ] On copy examples, check the gate to see whether the network copies by itself or uses a + 0 through the calculator
- [ ] Hold out combinations (for example both numbers 128 or more), train without them, test on exactly those

### 9.5 Parked for later

- [ ] "Pick and compute": four numbers and an instruction saying which two to use
- [ ] Chaining: a second calculator layer, trained on (a + b) × c
- [ ] Decimal input with a decimal calculator
- [ ] Memory module, and a result carried across tokens, once a sequence model is involved
