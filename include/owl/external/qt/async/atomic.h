// SPDX-License-Identifier: BSD-3-Clause
// owl::async::atomic<QThread, Value>: Qt's atomics under owl/async/atomic.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_ATOMIC_H
#define OWL_EXTERNAL_QT_ASYNC_ATOMIC_H

#include <QAtomicInteger>
#include <QAtomicPointer>
#include <QThread>
#include <concepts>
#include <type_traits>

#include "owl/async/atomic.h"

namespace owl::async {

namespace detail {
/** Qt's atomic with std::atomic's names, over Base. */
template <typename Base, typename Value>
class QtAtomic : public Base {
 public:
  QtAtomic() noexcept : Base(Value{}) {}
  // NOLINTNEXTLINE(google-explicit-constructor)
  QtAtomic(Value value) noexcept : Base(value) {}

  Value load() const noexcept { return this->loadAcquire(); }
  void store(Value value) noexcept { this->storeRelease(value); }
  Value exchange(Value value) noexcept {
    return this->fetchAndStoreOrdered(value);
  }
  /** wanted if it still held expected; else expected becomes what it held. */
  bool compare_exchange_strong(Value& expected, Value wanted) noexcept {
    return this->testAndSetOrdered(expected, wanted, expected);
  }
};
}  // namespace detail

/** What Qt has an atomic for: an integer (QAtomicInteger). */
template <typename Value>
concept QtAtomicInteger = std::integral<Value> && !std::same_as<Value, bool>;

template <QtAtomicInteger Value>
class atomic<QThread, Value>
    : public detail::QtAtomic<QAtomicInteger<Value>, Value> {
 public:
  using detail::QtAtomic<QAtomicInteger<Value>, Value>::QtAtomic;
  /** store(), as std::atomic's. */
  Value operator=(Value value) noexcept {
    this->store(value);
    return value;
  }
};

/** A pointer (QAtomicPointer); never what it points at. */
template <typename Object>
class atomic<QThread, Object*>
    : public detail::QtAtomic<QAtomicPointer<Object>, Object*> {
 public:
  using detail::QtAtomic<QAtomicPointer<Object>, Object*>::QtAtomic;
  /** store(), as std::atomic's. */
  Object* operator=(Object* value) noexcept {
    this->store(value);
    return value;
  }
};

/** What Qt has none for (a bool, an enum, a double): the standard's. */
template <AtomicValue Value>
  requires(!QtAtomicInteger<Value> && !std::is_pointer_v<Value>)
class atomic<QThread, Value> : public atomic<std::jthread, Value> {
 public:
  using atomic<std::jthread, Value>::atomic;
  /** store(), as std::atomic's. */
  Value operator=(Value value) noexcept {
    this->store(value);
    return value;
  }
};

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_ATOMIC_H
