// SPDX-License-Identifier: BSD-3-Clause
// Every owl::log header, compiled once on its own: each must build without
// the others before it, and clangd takes its flags from this file. The
// static_asserts pin the names and the levels a build starts at.
#include "owl/log/format.h"
#include "owl/log/level.h"
#include "owl/log/logger.h"

namespace {

namespace log = owl::log;

// The names, both ways; "warn" too, and nothing for an unknown one.
static_assert(log::name_of(log::Level::kTrace) == "trace");
static_assert(log::name_of(log::Level::kWarning) == "warning");
static_assert(log::level_from("error") == log::Level::kError);
static_assert(log::level_from("warn") == log::Level::kWarning);
static_assert(!log::level_from("loud").has_value());
static_assert(!log::level_from("").has_value());

// A debug build starts at debug, a release one at info.
static_assert(log::default_level(log::Build::kDebug) == log::Level::kDebug);
static_assert(log::default_level(log::Build::kRelease) == log::Level::kInfo);
static_assert(log::name_of(log::Build::kRelease) == "release");

// The levels in order, so "at or above" is a comparison.
static_assert(log::Level::kTrace < log::Level::kError);

// A path's file.
static_assert(log::base_name("/a/b/c.cpp") == "c.cpp");
static_assert(log::base_name("c.cpp") == "c.cpp");
static_assert(log::base_name("a\\b.cpp") == "b.cpp");

// The level and the settings change at run time, so they are atomics that
// never lock.
static_assert(std::atomic<log::Level>::is_always_lock_free);

}  // namespace
