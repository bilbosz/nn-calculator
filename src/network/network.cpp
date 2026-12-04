#include "network/network.hpp"
#include "network/network_error.hpp"
#include "network/network_layout.hpp"
#include "task/task.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <fstream>
#include <functional>
#include <ios>
#include <limits>
#include <random>
#include <ranges>
#include <span>
#include <string>
#include <utility>

namespace nn {

constexpr Scalar WEIGHT_LOW = -0.5f;
constexpr Scalar WEIGHT_HIGH = 0.5f;
constexpr Scalar NEURON_LOW = 0.0f;
constexpr Scalar NEURON_HIGH = 1.0f;
constexpr Scalar NEURON_THRESHOLD = 0.5f;
constexpr Scalar LEARNING_RATE = 0.1f;

Network Network::create(std::uint32_t seed) {
  Network network;

  network._biases.values.fill(0.0f);

  auto rng = std::mt19937(seed);
  auto weights_distribution =
      std::uniform_real_distribution<Scalar>(WEIGHT_LOW, WEIGHT_HIGH);
  std::ranges::generate(network._weights.values, [&] {
    return weights_distribution(rng);
  });

  return network;
}

std::expected<Network, LoadError>
Network::load(const std::filesystem::path &path) {
  auto input_stream = std::ifstream(path, std::ios_base::binary);
  if (!input_stream) {
    return std::unexpected(CannotOpenError{path});
  }

  auto scalar_size = 0uz;
  input_stream.read(reinterpret_cast<char *>(&scalar_size),
                    sizeof(scalar_size));
  if (!input_stream) {
    return std::unexpected(CannotReadError{path, "scalar size"});
  }
  if (scalar_size != sizeof(Scalar)) {
    return std::unexpected(
        ScalarSizeMismatchError{path, sizeof(Scalar), scalar_size});
  }

  auto layers_number = 0uz;
  input_stream.read(reinterpret_cast<char *>(&layers_number),
                    sizeof(layers_number));
  if (!input_stream) {
    return std::unexpected(CannotReadError{path, "number of layers"});
  }
  if (layers_number != NEURON_LAYER_SIZES.size()) {
    return std::unexpected(LayerCountMismatchError{
        path, NEURON_LAYER_SIZES.size(), layers_number});
  }

  for (auto layer = 0uz; layer < NEURON_LAYER_SIZES.size(); ++layer) {
    auto layer_size = 0uz;
    input_stream.read(reinterpret_cast<char *>(&layer_size),
                      sizeof(layer_size));
    if (!input_stream) {
      return std::unexpected(CannotReadError{path, "layer sizes"});
    }
    if (layer_size != NEURON_LAYER_SIZES[layer]) {
      return std::unexpected(LayerSizeMismatchError{
          path, layer, NEURON_LAYER_SIZES[layer], layer_size});
    }
  }

  Network network;

  input_stream.read(reinterpret_cast<char *>(network._biases.values.data()),
                    static_cast<std::streamsize>(network._biases.values.size() *
                                                 sizeof(Scalar)));
  if (!input_stream) {
    return std::unexpected(CannotReadError{path, "biases"});
  }

  input_stream.read(reinterpret_cast<char *>(network._weights.values.data()),
                    static_cast<std::streamsize>(
                        network._weights.values.size() * sizeof(Scalar)));
  if (!input_stream) {
    return std::unexpected(CannotReadError{path, "weights"});
  }

  if (input_stream.peek() != std::ifstream::traits_type::eof()) {
    return std::unexpected(TrailingDataError{path});
  }

  return network;
}

std::expected<void, SaveError>
Network::save(const std::filesystem::path &path) const {
  auto output_stream = std::ofstream(path, std::ios_base::binary);
  if (!output_stream) {
    return std::unexpected(CannotOpenError{path});
  }

  auto scalar_size = sizeof(Scalar);
  output_stream.write(reinterpret_cast<const char *>(&scalar_size),
                      sizeof(scalar_size));

  auto layers_number = NEURON_LAYER_SIZES.size();
  output_stream.write(reinterpret_cast<const char *>(&layers_number),
                      sizeof(layers_number));

  for (auto layer_size : NEURON_LAYER_SIZES) {
    output_stream.write(reinterpret_cast<const char *>(&layer_size),
                        sizeof(layer_size));
  }

  auto biases = this->_biases.values.data();
  output_stream.write(
      reinterpret_cast<const char *>(biases),
      static_cast<std::streamsize>(this->_biases.values.size() * scalar_size));

  auto weights = this->_weights.values.data();
  output_stream.write(
      reinterpret_cast<const char *>(weights),
      static_cast<std::streamsize>(this->_weights.values.size() * scalar_size));

  output_stream.close();
  if (!output_stream) {
    return std::unexpected(CannotWriteError{path});
  }

  return {};
}

static void init_input_neurons(const LayerSpan<Neurons &> input_layer_neurons,
                               const Input &input) {
  static_assert(std::numeric_limits<std::uint32_t>::digits >= INPUT_BITS);
  const std::uint32_t input_bits =
      (static_cast<std::uint32_t>(std::to_underlying(input.op))
       << 2 * OPERAND_BITS) |
      static_cast<std::uint32_t>(input.b) << OPERAND_BITS |
      static_cast<std::uint32_t>(input.a);
  for (auto [index, neuron] :
       std::ranges::views::enumerate(input_layer_neurons)) {
    neuron = NEURON_LOW + (NEURON_HIGH - NEURON_LOW) *
                              static_cast<Scalar>((input_bits >> index) & 1);
  }
}

static Scalar sigmoid(Scalar x) {
  return 1.0f / (1.0f + std::exp(-x));
}

static Scalar
calculate_neuron_forward(const LayerSpan<const Neurons &> prev_layer_neurons,
                         Scalar bias,
                         const LayerSpan<const Weights &> weights) {
  Scalar weighted_sum = std::ranges::fold_left(
      std::views::zip_transform(std::multiplies{}, prev_layer_neurons, weights),
      bias, std::plus{});
  auto activation = sigmoid(weighted_sum);
  return activation;
}

static Output read_output_from_neurons(
    const LayerSpan<const Neurons &> output_layer_neurons) {
  static_assert(std::numeric_limits<std::uint32_t>::digits >= OUTPUT_BITS);
  auto output = Output{};
  for (auto [index, neuron] :
       std::ranges::views::enumerate(output_layer_neurons)) {
    if (neuron >= NEURON_THRESHOLD) {
      output.result |= static_cast<Result>(1u << index);
    }
  }
  return output;
}

static void forward_pass(const Input &input,
                         const Layers<Neurons &> &neuron_layers,
                         const Layers<const Biases &> &bias_layers,
                         const Layers<const Weights &> &weight_layers) {
  init_input_neurons(neuron_layers.front(), input);
  for (auto [neuron_layer_pair, weight_layer, bias_layer] : std::views::zip(
           neuron_layers | std::views::pairwise, weight_layers, bias_layers)) {
    auto [prev_layer_neurons, cur_layer_neurons] = neuron_layer_pair;
    for (auto [cur_neuron, bias, weights] : std::views::zip(
             cur_layer_neurons, bias_layer,
             weight_layer | std::views::chunk(prev_layer_neurons.size()))) {
      cur_neuron = calculate_neuron_forward(prev_layer_neurons, bias, weights);
    }
  }
}

[[maybe_unused]] static Scalar
get_loss(const LayerSpan<const Slopes &> output_slope_layer) {
  return 0.5f * std::ranges::fold_left(
                    output_slope_layer, 0.0f,
                    [](const Scalar &sum, const Scalar &cur) -> Scalar {
                      return sum + cur * cur;
                    });
}

static Scalar get_steepness(Scalar neuron) {
  return (1.0f - neuron) * neuron;
}

static void init_output_slopes(const Output &expected_output,
                               const Layers<const Neurons &> &neuron_layers,
                               const Layers<Slopes &> &slope_layers) {
  const auto slopes_view = std::ranges::views::zip_transform(
      [&](const std::size_t index, const Scalar neuron) -> Scalar {
        auto target =
            NEURON_LOW + (NEURON_HIGH - NEURON_LOW) *
                             static_cast<Scalar>((static_cast<std::uint32_t>(
                                                      expected_output.result) >>
                                                  index) &
                                                 1u);
        return neuron - target;
      },
      std::ranges::views::iota(0uz), neuron_layers.back());
  std::ranges::copy(slopes_view, slope_layers.back().begin());
}

static void init_slopes(const Output &expected_output,
                        const Layers<const Neurons &> &neuron_layers,
                        const Layers<Slopes &> &slope_layers) {
  for (auto slope_layer :
       slope_layers | std::ranges::views::take(slope_layers.size() - 1uz)) {
    std::ranges::fill(slope_layer, 0.0f);
  }
  init_output_slopes(expected_output, neuron_layers, slope_layers);
}

static void backward_pass(const Output &expected_output,
                          const Layers<const Neurons &> &neuron_layers,
                          const Layers<Biases &> &bias_layers,
                          const Layers<Weights &> &weight_layers,
                          const Layers<Slopes &> &slope_layers) {
  init_slopes(expected_output, neuron_layers, slope_layers);
  for (auto layer_index :
       std::ranges::views::iota(0uz, neuron_layers.size() - 1uz) |
           std::ranges::views::reverse) {
    auto receiver_layer = neuron_layers[layer_index + 1uz];
    auto sender_layer = neuron_layers[layer_index];
    auto bias_layer = bias_layers[layer_index];
    auto weight_layer = weight_layers[layer_index];
    auto slope_layer = slope_layers[layer_index];

    for (auto receiver_index = 0uz; receiver_index < receiver_layer.size();
         ++receiver_index) {
      auto slope_per_sum = slope_layer[receiver_index] *
                           get_steepness(receiver_layer[receiver_index]);
      bias_layer[receiver_index] -= slope_per_sum * LEARNING_RATE;
      for (auto sender_index = 0uz; sender_index < sender_layer.size();
           ++sender_index) {
        auto slope_of_weight = slope_per_sum * sender_layer[sender_index];
        auto &weight =
            weight_layer[receiver_index * sender_layer.size() + sender_index];
        if (layer_index > 0uz) {
          slope_layers[layer_index - 1uz][sender_index] +=
              slope_per_sum * weight;
        }
        weight -= slope_of_weight * LEARNING_RATE;
      }
    }
  }
}

Output Network::infer(const Input &input) const {
  auto neurons = Neurons{};

  auto neuron_layers = neurons.create_layers();
  auto bias_layers = _biases.create_layers();
  auto weight_layers = _weights.create_layers();

  forward_pass(input, neuron_layers, bias_layers, weight_layers);
  return read_output_from_neurons(neuron_layers.back());
}

void Network::train(const std::atomic_bool &finish_requested) {
  auto neurons = Neurons{};
  Slopes slopes;

  auto neuron_layers = neurons.create_layers();
  auto bias_layers = _biases.create_layers();
  auto weight_layers = _weights.create_layers();
  auto slope_layers = slopes.create_layers();

  auto neuron_layers_read_only = std::as_const(neurons).create_layers();
  auto bias_layers_read_only = std::as_const(_biases).create_layers();
  auto weight_layers_read_only = std::as_const(_weights).create_layers();

  while (!finish_requested) {
    auto input = generate_input();
    forward_pass(input, neuron_layers, bias_layers_read_only,
                 weight_layers_read_only);
    auto expected_output = calculate_output(input);
    backward_pass(expected_output, neuron_layers_read_only, bias_layers,
                  weight_layers, slope_layers);
  }
}

std::string to_string(const CannotOpenError &error) {
  return std::format("cannot open '{}'", error.path.string());
}

std::string to_string(const CannotWriteError &error) {
  return std::format("cannot write to '{}'", error.path.string());
}

std::string to_string(const CannotReadError &error) {
  return std::format("'{}' ends before the {} could be read",
                     error.path.string(), error.what);
}

std::string to_string(const ScalarSizeMismatchError &error) {
  return std::format(
      "'{}' stores values of {} bytes, this program uses {} bytes",
      error.path.string(), error.got, error.expected);
}

std::string to_string(const LayerCountMismatchError &error) {
  return std::format("'{}' has {} layers, this program has {}",
                     error.path.string(), error.got, error.expected);
}

std::string to_string(const LayerSizeMismatchError &error) {
  return std::format("'{}' has {} neurons in layer {}, this program has {}",
                     error.path.string(), error.got, error.layer,
                     error.expected);
}

std::string to_string(const TrailingDataError &error) {
  return std::format("'{}' has extra data after the weights",
                     error.path.string());
}

} // namespace nn
