// SPDX-License-Identifier: BSD-3-Clause
// owl::async::process (owl/async/process.h).
#include "owl/async/process.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace owl::async {

void line_splitter::feed(
    std::string_view /*chunk*/,
    const std::function<void(std::string_view)>& /*line*/) {}

void line_splitter::finish(
    const std::function<void(std::string_view)>& /*line*/) {}

std::int64_t status_memory_bytes(std::string_view /*proc_status*/) { return 0; }

std::optional<int> stat_process_group(std::string_view /*proc_stat*/) {
  return std::nullopt;
}

process_result run_process(const process_spec& /*spec*/,
                           const line_handler& /*lines*/) {
  return {};
}

void cancel_process(const std::string& /*id*/) {}

std::vector<process_info> processes() { return {}; }

}  // namespace owl::async
