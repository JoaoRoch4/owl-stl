// SPDX-License-Identifier: BSD-3-Clause
// owl::async::process (owl/async/process.h).
#include "owl/async/process.h"

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#include "owl/async/plainmutex.h"
#include "owl/async/registry.h"
#include "owl/async/threadsafety.h"

namespace owl::async {

namespace {

using Clock = std::chrono::steady_clock;

/** A process run_process() opened and still reads. */
struct Running {
  std::string id;
  std::string name;
  pid_t pid = 0;
  Clock::time_point started;
  /** cancel_process() or its thread's death killed it. */
  bool cancelled = false;
};

/** Every process run_process() opened. Never destroyed: a thread may end
 * after main(). */
struct Registry {
  detail::plain_mutex mutex;
  std::vector<Running> running OWL_GUARDED_BY(mutex);
  /** Ids cancelled while nothing ran with them: the next run of each opens
   * nothing. */
  std::vector<std::string> cancelled OWL_GUARDED_BY(mutex);
};

Registry& registry() {
  static Registry* const kept = std::make_unique<Registry>().release();
  return *kept;
}

/** The value of a "Key:   123 kB" line of /proc/<pid>/status, in kB; 0 when
 * the line is missing. */
std::int64_t status_field_kb(std::string_view text, std::string_view key) {
  while (!text.empty()) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    if (!line.starts_with(key)) continue;
    line.remove_prefix(key.size());
    const std::size_t digits = line.find_first_not_of(" \t");
    if (digits == std::string_view::npos) return 0;
    line.remove_prefix(digits);
    std::int64_t kb = 0;
    std::from_chars(line.data(), line.data() + line.size(), kb);
    return kb;
  }
  return 0;
}

/** A small file of /proc read whole; nothing when it is gone. */
std::optional<std::string> read_proc_file(const std::string& path) {
  const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) return std::nullopt;
  std::string text;
  std::array<char, 4096> buffer{};
  for (;;) {
    const ssize_t n = ::read(fd, buffer.data(), buffer.size());
    if (n > 0) {
      text.append(buffer.data(), static_cast<std::size_t>(n));
      continue;
    }
    if (n < 0 && errno == EINTR) continue;
    ::close(fd);
    if (n < 0) return std::nullopt;
    return text;
  }
}

/** The environment the child gets: this process's, with spec's entries over
 * it, or spec's alone. */
std::vector<std::string> child_environment(const process_spec& spec) {
  std::vector<std::string> env;
  if (!spec.clear_env) {
    const auto overridden = [&spec](std::string_view entry) {
      const std::string_view name = entry.substr(0, entry.find('='));
      return std::ranges::any_of(spec.env, [name](std::string_view own) {
        return own.substr(0, own.find('=')) == name;
      });
    };
    for (char** at = environ; at != nullptr && *at != nullptr; ++at) {
      if (!overridden(*at)) env.emplace_back(*at);
    }
  }
  env.insert(env.end(), spec.env.begin(), spec.env.end());
  return env;
}

/** The char* array posix_spawn takes, ending in nullptr; it points into
 * strings, which must outlive it. */
std::vector<char*> c_strings(std::vector<std::string>& strings) {
  std::vector<char*> pointers;
  pointers.reserve(strings.size() + 1);
  for (std::string& s : strings) pointers.push_back(s.data());
  pointers.push_back(nullptr);
  return pointers;
}

/** Closes a descriptor that may be -1. */
void close_fd(int& fd) {
  if (fd >= 0) ::close(fd);
  fd = -1;
}

/** Appends a line to a stream's whole text, '\n' between lines. */
void append_line(std::string& text, std::string_view line) {
  if (!text.empty()) text += '\n';
  text += line;
}

/** Kills the group of the running process with that pid, under the
 * registry's lock, so the pid can't have been reaped (and reused) yet. */
void kill_group(Registry& reg, pid_t pid) {
  const detail::plain_lock lock(reg.mutex);
  for (Running& r : reg.running) {
    if (r.pid != pid) continue;
    r.cancelled = true;
    ::kill(-pid, SIGKILL);
  }
}

/** posix_spawn's attributes and file actions, destroyed with it. */
class spawn_setup {
 public:
  spawn_setup(int null_fd, int out_fd, int err_fd) {
    posix_spawnattr_init(&attr_);
    posix_spawn_file_actions_init(&actions_);
    // Its own group, so a cancel reaches what it opens too (yt-dlp's
    // QuickJS); no signal blocked (an ART thread blocks some, and a child
    // inherits the mask) and every one back to its default.
    posix_spawnattr_setflags(&attr_, POSIX_SPAWN_SETPGROUP |
                                         POSIX_SPAWN_SETSIGMASK |
                                         POSIX_SPAWN_SETSIGDEF);
    posix_spawnattr_setpgroup(&attr_, 0);
    sigset_t none;
    sigemptyset(&none);
    posix_spawnattr_setsigmask(&attr_, &none);
    sigset_t all;
    sigfillset(&all);
    sigdelset(&all, SIGKILL);
    sigdelset(&all, SIGSTOP);
    posix_spawnattr_setsigdefault(&attr_, &all);
    posix_spawn_file_actions_adddup2(&actions_, null_fd, STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&actions_, out_fd, STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions_, err_fd, STDERR_FILENO);
  }
  ~spawn_setup() {
    posix_spawn_file_actions_destroy(&actions_);
    posix_spawnattr_destroy(&attr_);
  }
  spawn_setup(const spawn_setup&) = delete;
  spawn_setup& operator=(const spawn_setup&) = delete;

  [[nodiscard]] const posix_spawnattr_t* attr() const { return &attr_; }
  [[nodiscard]] const posix_spawn_file_actions_t* actions() const {
    return &actions_;
  }

 private:
  posix_spawnattr_t attr_{};
  posix_spawn_file_actions_t actions_{};
};

using text_handler = std::function<void(std::string_view)>;

}  // namespace

void line_splitter::feed(std::string_view chunk, const text_handler& line) {
  while (!chunk.empty()) {
    const std::size_t end = chunk.find_first_of("\r\n");
    if (end == std::string_view::npos) {
      pending_.append(chunk);
      return;
    }
    pending_.append(chunk.substr(0, end));
    chunk.remove_prefix(end + 1);
    if (pending_.empty()) continue;
    if (line) line(pending_);
    pending_.clear();
  }
}

void line_splitter::finish(const text_handler& line) {
  if (pending_.empty()) return;
  if (line) line(pending_);
  pending_.clear();
}

std::int64_t status_memory_bytes(std::string_view proc_status) {
  return (status_field_kb(proc_status, "RssAnon:") +
          status_field_kb(proc_status, "VmSwap:")) *
         1024;
}

std::optional<int> stat_process_group(std::string_view proc_stat) {
  const std::size_t close = proc_stat.rfind(')');
  if (close == std::string_view::npos) return std::nullopt;
  std::string_view rest = proc_stat.substr(close + 1);
  // After the name: the state, the parent, then the group.
  for (int field = 0;; ++field) {
    const std::size_t start = rest.find_first_not_of(' ');
    if (start == std::string_view::npos) return std::nullopt;
    rest.remove_prefix(start);
    const std::string_view word = rest.substr(0, rest.find(' '));
    if (field == 2) {
      int group = 0;
      const auto [end, error] =
          std::from_chars(word.data(), word.data() + word.size(), group);
      if (error != std::errc{} || end != word.data() + word.size()) {
        return std::nullopt;
      }
      return group;
    }
    rest.remove_prefix(word.size());
  }
}

process_result run_process(const process_spec& spec,
                           const line_handler& lines) {
  process_result result;
  Registry& reg = registry();

  std::array<int, 2> out_pipe{-1, -1};
  std::array<int, 2> err_pipe{-1, -1};
  int null_fd = -1;
  const auto close_all = [&] {
    for (int& fd : out_pipe) close_fd(fd);
    for (int& fd : err_pipe) close_fd(fd);
    close_fd(null_fd);
  };
  if (::pipe2(out_pipe.data(), O_CLOEXEC) != 0 ||
      (!spec.merge_err && ::pipe2(err_pipe.data(), O_CLOEXEC) != 0) ||
      (null_fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC)) < 0) {
    result.spawn_error = std::strerror(errno);
    close_all();
    return result;
  }

  std::vector<std::string> args;
  args.reserve(spec.args.size() + 1);
  args.push_back(spec.program);
  args.insert(args.end(), spec.args.begin(), spec.args.end());
  std::vector<std::string> env = child_environment(spec);
  const std::vector<char*> argv = c_strings(args);
  const std::vector<char*> envp = c_strings(env);

  pid_t pid = 0;
  {
    const spawn_setup setup(null_fd, out_pipe[1],
                            spec.merge_err ? out_pipe[1] : err_pipe[1]);
    // The check of a cancel that came first and the registration share the
    // lock: a cancel either keeps it from opening or finds it running.
    const detail::plain_lock lock(reg.mutex);
    if (!spec.id.empty()) {
      const auto kept = std::ranges::find(reg.cancelled, spec.id);
      if (kept != reg.cancelled.end()) {
        reg.cancelled.erase(kept);
        result.cancelled = true;
        close_all();
        return result;
      }
    }
    const bool path = spec.program.find('/') != std::string::npos;
    const int error =
        path ? ::posix_spawn(&pid, spec.program.c_str(), setup.actions(),
                             setup.attr(), argv.data(), envp.data())
             : ::posix_spawnp(&pid, spec.program.c_str(), setup.actions(),
                              setup.attr(), argv.data(), envp.data());
    if (error != 0) {
      result.spawn_error = std::strerror(error);
      close_all();
      return result;
    }
    reg.running.push_back({.id = spec.id,
                           .name = spec.name,
                           .pid = pid,
                           .started = Clock::now(),
                           .cancelled = false});
  }
  // The child's ends: once it and what it opens end, the pipes end.
  close_fd(out_pipe[1]);
  close_fd(err_pipe[1]);
  close_fd(null_fd);

  std::string out_text;
  std::string err_text;
  const text_handler on_out = [&](std::string_view line) {
    append_line(out_text, line);
    if (lines) lines(stream::out, line);
  };
  const text_handler on_err = [&](std::string_view line) {
    append_line(err_text, line);
    if (lines) lines(stream::err, line);
  };
  std::array<line_splitter, 2> splitters;
  const std::array<const text_handler*, 2> handlers{&on_out, &on_err};
  std::array<pollfd, 2> fds{
      {{.fd = out_pipe[0], .events = POLLIN, .revents = 0},
       {.fd = err_pipe[0], .events = POLLIN, .revents = 0}}};
  out_pipe[0] = -1;
  err_pipe[0] = -1;
  const auto end_stream = [&](std::size_t i) {
    splitters.at(i).finish(*handlers.at(i));
    close_fd(fds.at(i).fd);
  };
  bool killed = false;
  std::array<char, 4096> buffer{};
  while (fds[0].fd >= 0 || fds[1].fd >= 0) {
    const int ready = ::poll(fds.data(), fds.size(), 1000);
    heartbeat();
    if (!killed && asked_to_die()) {
      kill_group(reg, pid);
      killed = true;
    }
    if (ready < 0) {
      if (errno == EINTR) continue;
      // poll() itself broke: nothing more can be read, so the group goes.
      kill_group(reg, pid);
      for (std::size_t i = 0; i < fds.size(); ++i) end_stream(i);
      break;
    }
    for (std::size_t i = 0; i < fds.size(); ++i) {
      const pollfd& p = fds.at(i);
      if (p.fd < 0 || p.revents == 0) continue;
      const ssize_t n = ::read(p.fd, buffer.data(), buffer.size());
      if (n > 0) {
        splitters.at(i).feed(
            std::string_view(buffer.data(), static_cast<std::size_t>(n)),
            *handlers.at(i));
      } else if (n == 0 || (errno != EINTR && errno != EAGAIN)) {
        end_stream(i);
      }
    }
  }

  // Out of the registry before it is reaped: a late cancel can't reach a
  // group whose number another process got.
  {
    const detail::plain_lock lock(reg.mutex);
    const auto mine = std::ranges::find(reg.running, pid, &Running::pid);
    if (mine != reg.running.end()) {
      result.cancelled = mine->cancelled;
      reg.running.erase(mine);
    }
  }
  int status = 0;
  while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
  }
  if (WIFEXITED(status)) result.exit_code = WEXITSTATUS(status);
  if (WIFSIGNALED(status)) result.signal = WTERMSIG(status);
  result.out = std::move(out_text);
  result.err = std::move(err_text);
  return result;
}

void cancel_process(const std::string& id) {
  if (id.empty()) return;
  Registry& reg = registry();
  const detail::plain_lock lock(reg.mutex);
  bool running = false;
  for (Running& r : reg.running) {
    if (r.id != id) continue;
    running = true;
    r.cancelled = true;
    ::kill(-r.pid, SIGKILL);
  }
  if (!running && std::ranges::find(reg.cancelled, id) == reg.cancelled.end()) {
    reg.cancelled.push_back(id);
  }
}

std::vector<process_info> processes() {
  Registry& reg = registry();
  std::vector<Running> running;
  {
    const detail::plain_lock lock(reg.mutex);
    running = reg.running;
  }
  if (running.empty()) return {};

  // Each group's memory: every process of /proc whose group is one of ours.
  // Any of them may end while it is read; it then counts nothing.
  std::unordered_map<int, std::int64_t> memory;
  for (const Running& r : running) memory.emplace(r.pid, 0);
  if (DIR* const dir = ::opendir("/proc")) {
    while (const dirent* const entry = ::readdir(dir)) {
      const std::string_view name = entry->d_name;
      const bool is_pid =
          !name.empty() && std::ranges::all_of(name, [](char c) {
            return c >= '0' && c <= '9';
          });
      if (!is_pid) continue;
      const std::string base = "/proc/" + std::string(name);
      const std::optional<std::string> stat = read_proc_file(base + "/stat");
      if (!stat) continue;
      const std::optional<int> group = stat_process_group(*stat);
      if (!group) continue;
      const auto ours = memory.find(*group);
      if (ours == memory.end()) continue;
      if (const std::optional<std::string> status =
              read_proc_file(base + "/status")) {
        ours->second += status_memory_bytes(*status);
      }
    }
    ::closedir(dir);
  }

  const Clock::time_point now = Clock::now();
  std::vector<process_info> infos;
  infos.reserve(running.size());
  for (const Running& r : running) {
    infos.push_back(
        {.id = r.id,
         .name = r.name,
         .pid = r.pid,
         .alive = std::chrono::duration_cast<std::chrono::milliseconds>(
             now - r.started),
         .memory_bytes = memory.at(r.pid)});
  }
  return infos;
}

}  // namespace owl::async
