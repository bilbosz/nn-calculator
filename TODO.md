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
- [x] Backward pass
- [ ] Verify the backward pass against numerically estimated gradients (switch the scalar to `double` for this)
- [x] Weight and bias update with a learning rate
- [x] Training loop: random input, true result, forward, backward, update
- [ ] Progress report: loss, bits correct, whole answers correct, per operator

## 8. Making it learn well

- [ ] Release build for speed
- [ ] The innermost loops over the weights: `zip` there stops GCC from vectorizing (measured 2026-12-02, about 3 times slower in Release); measure the real program and rewrite them with a single counter
- [ ] Experiment with the number and width of the in-between layers
- [ ] Experiment with the learning rate
- [ ] Activation as one struct holding both the function and its steepness, so the two are written and picked together (the user's idea, 2026-12-02); decide whether the steepness is computed from the value or the sum, and whether the choice is per network or per layer
- [ ] Compare how well each of the four operators is learned
- [ ] Save the trained network and load it back for use without training

## 9. The experiment: an exact calculator in a middle layer

Described in `EXPERIMENT.md`. Claude wrote and ran a reference implementation on 2026-12-04, in `experiment/`. The user has not built their own version, and sections 1–8 are not shaped for it.

### 9.1 Answered by the reference runs

- [x] The idea: a calculator in one middle layer, next to ordinary neurons, with no gate and no helper loss
- [x] What the calculator computes: multiplication only, 8 bits for each operand, 16 bits out (the user, 2026-12-04)
- [x] Backward rule: flip each calculator input bit and weigh the output changes with their slopes, keeping direction and strength. The only rule that both finds and keeps a working calculator
- [x] The expected result with a picked combination (the first rule): does not work
- [x] Direction against direction and strength: every direction-only rule failed
- [x] Logic gates (the Karnaugh question): no gain over flipping for hard bits, and less accurate
- [x] Which layer: the second of three in-between layers works; the third does not
- [x] How to measure: whole answers right per operator, and how often the calculator's output is exactly `a * b`
- [x] What it needs besides the rule: a starting wiring from the calculator's output to the answer, and multiplication trained first
- [x] Showing the calculator's inputs to the next layer beside its output (the user's question, 2026-12-04): does not help, and hurts when those inputs also take the ordinary slope
- [x] A calculator with eight commands, `+ − × / and or not off` (the user, 2026-12-04): the network does not learn to pick a command by itself; it keeps the right commands once a helper phase has taught them
- [x] Which form of `off` works best, ordinary neurons with the ordinary rule or a command like the others (the user's question, 2026-12-04): no difference to either result; only the ordinary-neurons form gets used as a switch
- [x] A more ambitious task with more than one calculator, compared with and without (the user's question, 2026-12-04): `a·x + b` with a multiplier and an adder in two layers. Nothing is learned from random weights (0.7% against 1.2% for the plain network); with the adder taught for the first 20,000 steps both calculators work in 8 of 8 runs
- [x] Whether the flip rule finds an adder: no, not even alone on `a + b`

### 9.2 Open

- [ ] Why two ordinary layers in front of the calculator fail
- [ ] The dead spot at 0 × 0: each input bit is tested alone; try flipping two bits together
- [ ] What the calculator is fed on add, xor and copy examples
- [ ] Whether the one-sided estimate is the reason the slope-based flip rule finds what the measured one does not
- [ ] A way to do without the starting wiring or without the multiplication-first phase
- [ ] The zeros of a polynomial (the user's suggestion); the first degree, `a·x = b`, needs a division
- [ ] Why the flip rule finds a multiplier and not an adder
- [ ] A chain that needs no helper phase at all
- [ ] Three or more calculators, two with commands, or the other order `(a + b)·x`
- [ ] How the network could find a command by itself: test all seven other commands in place of the three one flip away, other command codes, a shorter helper phase
- [ ] A task that needs the other commands (`−`, `/`, `and`, `not` are never the answer to the four operators)
- [ ] Decide whether the user builds their own version in `src/`
