// SPDX-License-Identifier: BSD-3-Clause
// owl::async::process: a program opened in a process group of its own, its
// output read line by line, the whole group killed on a cancel, and the
// group's memory read from /proc (the user, 2026-12-27: "e queria na stl a
// biblioteca de criar processos"; "a e b em owl::async::process"). The
// OwlView opens gallery-dl and yt-dlp (and the QuickJS yt-dlp opens) by it.
//
// Linux and Android only: posix_spawn (Android's since API 28), never fork,
// never waitpid(-1) nor a SIGCHLD handler (an Android app's java.lang.Process
// reaper lives in the same process). A cancel is SIGKILL to the whole group.
#ifndef OWL_ASYNC_PROCESS_H
#define OWL_ASYNC_PROCESS_H

#if !defined(__linux__)
#error "owl::async::process needs Linux or Android"
#endif

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace owl::async {

/**
 * Cuts text into lines as it comes, in pieces of any size. A line ends at
 * '\n' or at '\r' (yt-dlp writes its progress with '\r' alone); empty lines
 * are dropped, so "\r\n" ends one line. Not thread-safe: one per stream.
 */
class line_splitter {
 public:
  /** Adds a piece of text; line is called with each line it completes, with
   * no terminator. */
  void feed(std::string_view chunk,
            const std::function<void(std::string_view)>& line);
  /** The text is over: what is left, if anything, is the last line. */
  void finish(const std::function<void(std::string_view)>& line);

 private:
  std::string pending_;
};

/** A process's memory from the text of its /proc/<pid>/status: (RssAnon +
 * VmSwap) in bytes, what it holds and nobody else could give back. A field
 * that is missing counts 0. */
[[nodiscard]] std::int64_t status_memory_bytes(std::string_view proc_status);

/** A process's group (the 5th field, pgrp) from the text of its
 * /proc/<pid>/stat, counted after the last ')' since the name may hold
 * spaces and parentheses; nothing when the text isn't one. */
[[nodiscard]] std::optional<int> stat_process_group(std::string_view proc_stat);

/** Which of the child's outputs a line came from. */
enum class stream { out, err };

/** What run_process() opens. */
struct process_spec {
  /** What cancel_process() names; empty, nothing can cancel it. */
  std::string id;
  /** Its name in processes() ("yt-dlp", "gallery-dl"). */
  std::string name;
  /** With a '/', the file itself; without, looked up in PATH. */
  std::string program;
  /** The arguments after the program's name. */
  std::vector<std::string> args;
  /** "NAME=value" entries put over this process's environment, each one in
   * place of the variable of that name (what Java's
   * ProcessBuilder.environment() does: Android's Python needs the
   * ANDROID_ROOT, ANDROID_DATA and APEX roots the app already has). */
  std::vector<std::string> env;
  /** The child starts with no variable but env's. */
  bool clear_env = false;
  /** The child's stderr goes to the stdout pipe, its lines with stream::out.
   */
  bool merge_err = false;
};

/** How a run ended. */
struct process_result {
  /** The exit status; -1 when it didn't open or a signal ended it. */
  int exit_code = -1;
  /** The signal that ended it, or 0. */
  int signal = 0;
  /** cancel_process() (or the thread asked to die) ended it, or kept it from
   * opening. */
  bool cancelled = false;
  /** The whole stdout: its lines joined by '\n', with no terminator. */
  std::string out;
  /** The whole stderr, the same way; empty with merge_err. */
  std::string err;
  /** Why posix_spawn failed (strerror); empty when the program opened. */
  std::string spawn_error;
};

/** Called with each line of the child's output, on run_process()'s thread.
 */
using line_handler = std::function<void(stream, std::string_view line)>;

/**
 * Opens spec's program in a process group of its own, with stdin from
 * /dev/null, and waits for it: the lines of its stdout and stderr go to lines
 * as they come, and the result has them all. Blocks the calling thread until
 * the program and everything holding its pipes ends; on an owl::async thread
 * it beats its heartbeat every second, and kills the group when the thread is
 * asked to die.
 */
process_result run_process(const process_spec& spec,
                           const line_handler& lines = {});

/**
 * Kills (SIGKILL) the whole group of the running process with that id, from
 * any thread. With none running, the id is kept, and the next run_process()
 * with it opens nothing and comes back cancelled: a cancel that comes before
 * the program opens isn't lost. So a caller cancels once per run.
 */
void cancel_process(const std::string& id);

/** A process run_process() opened that is still running. */
struct process_info {
  std::string id;
  std::string name;
  int pid = 0;
  /** Since it opened. */
  std::chrono::milliseconds alive{0};
  /** status_memory_bytes() summed over every process of its group, read in
   * this call; 0 when its /proc is gone. */
  std::int64_t memory_bytes = 0;
};

/** The processes run_process() opened that are running, the oldest first. */
[[nodiscard]] std::vector<process_info> processes();

}  // namespace owl::async

#endif  // OWL_ASYNC_PROCESS_H
