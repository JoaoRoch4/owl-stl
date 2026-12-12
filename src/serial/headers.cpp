// SPDX-License-Identifier: BSD-3-Clause

// Every owl::serial header compiled on its own (and clangd's flags for
// them), with a struct through each template: built only when owl-stl is
// the project being built (OWL_SERIAL).

#include "owl/serial/chrono.h"
#include "owl/serial/serial.h"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace {

struct Probe {
  std::string name;
  std::optional<int> count;
  std::vector<std::string> tags;
  std::chrono::system_clock::time_point when;
};

[[maybe_unused]] void instantiate() {
  const Probe probe;
  const std::vector<std::byte> bytes = owl::serial::toBytes(probe);
  static_cast<void>(owl::serial::fromBytes<Probe>(bytes));
  static_cast<void>(owl::serial::toText(probe));
  static_cast<void>(owl::serial::save("probe.bin", probe));
  static_cast<void>(owl::serial::load<Probe>("probe.bin"));
}

}  // namespace
