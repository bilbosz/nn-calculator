#pragma once

namespace nn {

enum class ExitCode {
  SUCCESS = 0,
  UNKNOWN = 1,
  USAGE_ERROR = 2,
  SAVE_FAILED = 3,
  LOAD_FAILED = 4,
};

} // namespace nn
