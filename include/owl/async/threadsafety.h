// SPDX-License-Identifier: BSD-3-Clause
// Clang's thread-safety attributes, as macros (from the OwlView's
// src/core/threadsafety.h, the user, 2026-12-04: "analisa e aplica os
// atributos"): with -Werror=thread-safety, a member declared
// OWL_GUARDED_BY(mutex_) and touched without that lock doesn't compile. Empty
// for another compiler and for moc.
#ifndef OWL_ASYNC_THREADSAFETY_H
#define OWL_ASYNC_THREADSAFETY_H

#if defined(__clang__) && !defined(Q_MOC_RUN)
#define OWL_THREAD_ATTRIBUTE(x) __attribute__((x))
#else
#define OWL_THREAD_ATTRIBUTE(x)
#endif

/** A type that is a lock (owl::async::mutex). */
#define OWL_CAPABILITY(x) OWL_THREAD_ATTRIBUTE(capability(x))
/** A type that holds a lock for its lifetime (owl::async::lock). */
#define OWL_SCOPED_CAPABILITY OWL_THREAD_ATTRIBUTE(scoped_lockable)
/** A member or global read and written only with lock x held. */
#define OWL_GUARDED_BY(x) OWL_THREAD_ATTRIBUTE(guarded_by(x))
/** A pointer whose pointee is read and written only with lock x held. */
#define OWL_PT_GUARDED_BY(x) OWL_THREAD_ATTRIBUTE(pt_guarded_by(x))
/** A function its caller calls with these locks held. */
#define OWL_REQUIRES(...) OWL_THREAD_ATTRIBUTE(requires_capability(__VA_ARGS__))
/** A function that takes these locks itself: its caller must not hold them. */
#define OWL_EXCLUDES(...) OWL_THREAD_ATTRIBUTE(locks_excluded(__VA_ARGS__))
/** A function that returns with these locks (or this) held. */
#define OWL_ACQUIRE(...) OWL_THREAD_ATTRIBUTE(acquire_capability(__VA_ARGS__))
/** A function that takes the lock when it returns the first argument. */
#define OWL_TRY_ACQUIRE(...) \
  OWL_THREAD_ATTRIBUTE(try_acquire_capability(__VA_ARGS__))
/** A function that returns with these locks (or this) released. */
#define OWL_RELEASE(...) OWL_THREAD_ATTRIBUTE(release_capability(__VA_ARGS__))
/** As OWL_REQUIRES, held at least for reading (owl::async::shared_lock). */
#define OWL_REQUIRES_SHARED(...) \
  OWL_THREAD_ATTRIBUTE(requires_shared_capability(__VA_ARGS__))
/** As OWL_ACQUIRE, for reading. */
#define OWL_ACQUIRE_SHARED(...) \
  OWL_THREAD_ATTRIBUTE(acquire_shared_capability(__VA_ARGS__))
/** As OWL_TRY_ACQUIRE, for reading. */
#define OWL_TRY_ACQUIRE_SHARED(...) \
  OWL_THREAD_ATTRIBUTE(try_acquire_shared_capability(__VA_ARGS__))
/** As OWL_RELEASE, of a lock held for reading. */
#define OWL_RELEASE_SHARED(...) \
  OWL_THREAD_ATTRIBUTE(release_shared_capability(__VA_ARGS__))
/** A function the analysis skips: say why next to it. */
#define OWL_NO_THREAD_SAFETY_ANALYSIS \
  OWL_THREAD_ATTRIBUTE(no_thread_safety_analysis)

#endif  // OWL_ASYNC_THREADSAFETY_H
