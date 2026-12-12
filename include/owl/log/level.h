// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_LOG_LEVEL_H
#define OWL_LOG_LEVEL_H

#include <cstdint>
#include <optional>
#include <string_view>

/**
 * owl::log's levels and the app's build (the user, 2026-12-12: "crie a
 * biblioteca owl::log sem macros static e pode ser deslogada e ajustada a
 * verbose em runtime e saber se o app é debug ou realese", "e colorido").
 */
namespace owl::log {

/** How much a message matters, from the chattiest to the gravest. */
enum class Level : std::uint8_t {
  kTrace,   /**< Step by step, for chasing one bug. */
  kDebug,   /**< What a developer wants while building the app. */
  kInfo,    /**< What happened, for anyone reading the log. */
  kWarning, /**< Something went wrong and the app went on. */
  kError,   /**< Something failed. */
};

/** How the app was built. */
enum class Build : std::uint8_t {
  kDebug,   /**< Without NDEBUG: CMake's Debug, asserts on. */
  kRelease, /**< With NDEBUG: Release, RelWithDebInfo, MinSizeRel. */
};

/**
 * The build of the file that includes this header: owl is headers only, so
 * this is the app's build, not owl's. Not inline on purpose: each file has
 * its own (internal linkage), so two files built differently don't break
 * the one-definition rule. Read by #ifdef, the one preprocessor test here:
 * NDEBUG is how C++ says a build is a release one.
 */
#ifdef NDEBUG
constexpr Build kBuild = Build::kRelease;
#else
constexpr Build kBuild = Build::kDebug;
#endif

/** Whether build is a debug one. */
constexpr bool is_debug(Build build) { return build == Build::kDebug; }

/** The level a logger starts at: debug's chatter only in a debug build. */
constexpr Level default_level(Build build) {
  return is_debug(build) ? Level::kDebug : Level::kInfo;
}

/** A level's name, as a log line and level_from() spell it. */
constexpr std::string_view name_of(Level level) {
  switch (level) {
    case Level::kTrace:
      return "trace";
    case Level::kDebug:
      return "debug";
    case Level::kInfo:
      return "info";
    case Level::kWarning:
      return "warning";
    case Level::kError:
      return "error";
  }
  return "?";
}

/** A build's name: "debug" or "release". */
constexpr std::string_view name_of(Build build) {
  return is_debug(build) ? "debug" : "release";
}

/**
 * The level a name gives, for a setting read at run time (an option, an
 * environment variable): the names of name_of(), and "warn"; nullopt for
 * any other, so the app keeps its level.
 */
constexpr std::optional<Level> level_from(std::string_view name) {
  for (const Level level : {Level::kTrace, Level::kDebug, Level::kInfo,
                            Level::kWarning, Level::kError}) {
    if (name == name_of(level)) return level;
  }
  if (name == "warn") return Level::kWarning;
  return std::nullopt;
}

}  // namespace owl::log

#endif  // OWL_LOG_LEVEL_H
