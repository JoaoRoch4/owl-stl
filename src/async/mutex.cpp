// SPDX-License-Identifier: BSD-3-Clause
// owl::async::mutex's wait as the watchdog names it (owl/async/mutex.h).
#include "owl/async/mutex.h"

#include <algorithm>
#include <array>
#include <string_view>

#include "owl/async/registry.h"

namespace owl::async::detail {

owl::async::detail::Work waiting_for(std::string_view name) {
  // On the stack: a wait must not allocate.
  constexpr std::string_view kPrefix = "waiting for ";
  std::array<char, owl::async::detail::Work::kNameSize> text{};
  const auto after = std::ranges::copy(kPrefix, text.begin()).out;
  name = name.substr(0, text.size() - kPrefix.size());
  std::ranges::copy(name, after);
  return {{text.data(), kPrefix.size() + name.size()}, owl::async::kWorkLimit};
}

}  // namespace owl::async::detail
