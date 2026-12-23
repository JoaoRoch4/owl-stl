// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Errand: a thread born for a call that has to wait for an answer
// from outside, and gone as soon as it has it (the user, 2026-12-23: "Cria um
// wrapper na STL que cria uma thread bem rapidinho e já deleta, que é para
// ela atender essas chamadas de JNI"). A JNI call runs on the thread that
// makes it, and most of Android's answers come from another process: made on
// the GUI thread, the screen waits for that process too.
#ifndef OWL_ASYNC_ERRAND_H
#define OWL_ASYNC_ERRAND_H

#include <chrono>
#include <string_view>
#include <utility>

#include "owl/async/task.h"
#include "owl/async/worker.h"
#include "owl/attributes.h"

namespace owl::async {

/**
 * Sends work out on a thread of its own. The thread is born with the first
 * piece and ends right after the last one: a Worker that doesn't linger. Two
 * pieces of the same Errand never run together, and go in the order they were
 * sent, so asking to start something and then to stop it stays that way. Who
 * sends never waits, not even for the thread before.
 *
 * With Qt, run(errand, context, work, done) of owl/external/qt/async/async.h
 * brings the answer back to context's thread.
 *
 * RAII, as every thread here: the destructor waits for what was sent.
 * Declare it after what its work touches. Work that never returns can't be
 * killed; the watchdog names it.
 */
class Errand {
 public:
  /** name is the thread's, for the watchdog, the log and a debugger. */
  explicit Errand(std::string_view name)
      : worker_(name, std::chrono::milliseconds::zero()) {}

  /** Runs task on the errand's thread; nobody waits for it. */
  void send(Task task) { static_cast<void>(worker_.post(std::move(task))); }

  /** Whether its thread is alive now. */
  [[nodiscard]] bool running() const { return worker_.running(); }

  /** Until all that was sent so far is done: for a test, or an end. */
  void flush() { worker_.flush(); }

  /** Its queue, for what takes a Worker. */
  [[nodiscard]] Worker& worker() OWL_LIFETIMEBOUND { return worker_; }

 private:
  Worker worker_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_ERRAND_H
