// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::QtBridge: Qt's own messages (and QML's console.*)
// into the logger, for what the app doesn't write itself. The app's own
// code logs through the Logger's templates, never qDebug() and the others.
#ifndef OWL_EXTERNAL_QT_LOG_BRIDGE_H
#define OWL_EXTERNAL_QT_LOG_BRIDGE_H

#include <QString>
#include <QtLogging>

#include "owl/attributes.h"
#include "owl/external/qt/log/logger.h"
#include "owl/hdelegate.h"
#include "owl/log/level.h"

namespace owl::external::qt::log {

/** The level of a Qt message: critical and fatal are errors. */
constexpr owl::log::Level levelOf(QtMsgType type) {
  switch (type) {
    case QtDebugMsg:
      return owl::log::Level::kDebug;
    case QtInfoMsg:
      return owl::log::Level::kInfo;
    case QtWarningMsg:
      return owl::log::Level::kWarning;
    case QtCriticalMsg:
    case QtFatalMsg:
      return owl::log::Level::kError;
  }
  return owl::log::Level::kError;
}

/**
 * While it lives, every Qt message goes to the handler installed before it
 * (logcat on Android: always, at any level) and then to the logger, with
 * Qt's category ("default" left empty). One at a time: Qt takes a plain
 * function as its handler, so the installed bridge is the one static
 * pointer, a demand of Qt's API.
 */
class QtBridge {
 public:
  /**
   * Installs it. before_fatal runs before a fatal message returns to Qt,
   * which then ends the app (the app flushes its log file there).
   */
  explicit QtBridge(const Logger& log OWL_LIFETIMEBOUND,
                    HDelegate<void()> before_fatal = {});

  /** Gives Qt its handler back. */
  ~QtBridge();

  QtBridge(const QtBridge&) = delete;
  QtBridge& operator=(const QtBridge&) = delete;

 private:
  static QtBridge*& installed();

  static void handle(QtMsgType type, const QMessageLogContext& context,
                     const QString& text);

  const Logger& log_;
  HDelegate<void()> before_fatal_;
  QtMessageHandler earlier_ = nullptr;
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_BRIDGE_H
