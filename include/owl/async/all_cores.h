// SPDX-License-Identifier: BSD-3-Clause
// owl::async::onAllCores: the same work for each of many things, on every core.
#ifndef OWL_ASYNC_ALL_CORES_H
#define OWL_ASYNC_ALL_CORES_H

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <string_view>
#include <thread>
#include <vector>

#include "owl/async/thread.h"

namespace owl::async {

/** work(i) for each i under count, in threads of that name; returns once all of
 * it is done. */
template <typename Work>
void onAllCores(std::string_view name, std::size_t count, const Work& work) {
  std::atomic<std::size_t> next = 0;
  std::vector<thread<std::jthread>> threads;
  for (unsigned i = 0; i < std::max(1U, std::thread::hardware_concurrency());
       ++i) {
    threads.push_back(thread<std::jthread>::create(name, [&] {
      for (std::size_t mine = next++; mine < count; mine = next++) work(mine);
    }));
  }
}

}  // namespace owl::async

#endif  // OWL_ASYNC_ALL_CORES_H
