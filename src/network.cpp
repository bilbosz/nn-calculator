#include "network.hpp"
#include "network_error.hpp"
#include "task.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <format>
#include <fstream>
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

using NeuronLayers = std::array<std::span<Scalar>, NEURON_LAYER_OFFSETS.size()>;

Network Network::create(std::uint32_t seed) {
  Network network;

  network._biases.fill(0.0f);

  auto rng = std::mt19937(seed);
  auto weights_distribution =
      std::uniform_real_distribution<Scalar>(WEIGHT_LOW, WEIGHT_HIGH);
  std::ranges::generate(network._weights,
                        [&] { return weights_distribution(rng); });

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
  if (layers_number != LAYER_SIZES.size()) {
    return std::unexpected(
        LayerCountMismatchError{path, LAYER_SIZES.size(), layers_number});
  }

  for (auto layer = 0uz; layer < LAYER_SIZES.size(); ++layer) {
    auto layer_size = 0uz;
    input_stream.read(reinterpret_cast<char *>(&layer_size),
                      sizeof(layer_size));
    if (!input_stream) {
      return std::unexpected(CannotReadError{path, "layer sizes"});
    }
    if (layer_size != LAYER_SIZES[layer]) {
      return std::unexpected(
          LayerSizeMismatchError{path, layer, LAYER_SIZES[layer], layer_size});
    }
  }

  Network network;

  input_stream.read(
      reinterpret_cast<char *>(network._biases.data()),
      static_cast<std::streamsize>(network._biases.size() * sizeof(Scalar)));
  if (!input_stream) {
    return std::unexpected(CannotReadError{path, "biases"});
  }

  input_stream.read(
      reinterpret_cast<char *>(network._weights.data()),
      static_cast<std::streamsize>(network._weights.size() * sizeof(Scalar)));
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

  auto layers_number = LAYER_SIZES.size();
  output_stream.write(reinterpret_cast<const char *>(&layers_number),
                      sizeof(layers_number));

  for (auto layer_size : LAYER_SIZES) {
    output_stream.write(reinterpret_cast<const char *>(&layer_size),
                        sizeof(layer_size));
  }

  auto biases = this->_biases.data();
  output_stream.write(
      reinterpret_cast<const char *>(biases),
      static_cast<std::streamsize>(this->_biases.size() * scalar_size));

  auto weights = this->_weights.data();
  output_stream.write(
      reinterpret_cast<const char *>(weights),
      static_cast<std::streamsize>(this->_weights.size() * scalar_size));

  output_stream.close();
  if (!output_stream) {
    return std::unexpected(CannotWriteError{path});
  }

  return {};
}

static NeuronLayers create_neuron_layers(Neurons &neurons) {
  auto neuron_layers = NeuronLayers{};
  std::ranges::copy(
      NEURON_LAYER_OFFSETS |
          std::views::transform([&neurons](const SpanIndex indices) {
            return std::span{neurons.begin() + indices.first,
                             neurons.begin() + indices.second};
          }),
      neuron_layers.begin());
  return neuron_layers;
}

static void init_input_neurons(std::span<Scalar> input_layer_neurons,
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

[[nodiscard]] Output Network::infer(const Input &input) const {
  auto neurons = Neurons{};
  auto neuron_layers = create_neuron_layers(neurons);

  init_input_neurons(neuron_layers[0], input);

  return calculate_output(input);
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
