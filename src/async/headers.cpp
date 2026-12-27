// SPDX-License-Identifier: BSD-3-Clause
// owl::async's locks checked when owl-stl itself is built; never linked.
#include <thread>

#include "owl/async/all_cores.h"  // IWYU pragma: keep
#include "owl/async/errand.h"     // IWYU pragma: keep
#include "owl/async/mutex.h"

#if defined(__linux__)
#include "owl/async/process.h"  // IWYU pragma: keep
#endif

namespace {

// A global lock with a name is ready before any code runs and can't throw
// there: vkl's crash report and log each have one.
static_assert(noexcept(owl::async::mutex<std::jthread>("a name")));
#ifndef __MINGW32__  // Its std::mutex is made while the program starts.
[[maybe_unused]] constinit owl::async::mutex<std::jthread> g_ready("a name");
#endif

}  // namespace
