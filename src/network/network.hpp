#pragma once

#include "network/network_error.hpp"
#include "network/network_layout.hpp"
#include "task/task.hpp"

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>

namespace nn {

class Network {
  Biases _biases;
  Weights _weights;
  Network() = default;

public:
  [[nodiscard]] static Network create(std::uint32_t seed);
  [[nodiscard]] static std::expected<Network, LoadError>
  load(const std::filesystem::path &path);
  [[nodiscard]] std::expected<void, SaveError>
  save(const std::filesystem::path &path) const;
  [[nodiscard]] Output infer(const Input &input) const;
  void train(const std::atomic_bool &finish_requested);
};

} // namespace nn
