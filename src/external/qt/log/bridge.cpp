// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::QtBridge (owl/external/qt/log/bridge.h).
#include "owl/external/qt/log/bridge.h"

#include <QString>
#include <QtLogging>
#include <cstring>
#include <source_location>
#include <string_view>

#include "owl/external/qt/log/logger.h"
#include "owl/hdelegate.h"

namespace owl::external::qt::log {

QtBridge::QtBridge(const Logger& log, HDelegate<void()> before_fatal)
    : log_(log), before_fatal_(before_fatal) {
  installed() = this;
  earlier_ = qInstallMessageHandler(&QtBridge::handle);
}

QtBridge::~QtBridge() {
  qInstallMessageHandler(earlier_);
  installed() = nullptr;
}

QtBridge*& QtBridge::installed() {
  static QtBridge* bridge = nullptr;
  return bridge;
}

void QtBridge::handle(QtMsgType type, const QMessageLogContext& context,
                      const QString& text) {
  QtBridge* const self = installed();
  if (self == nullptr) return;
  if (self->earlier_ != nullptr) self->earlier_(type, context, text);
  // A line from inside a sink only reaches the handler before.
  if (!detail::in_sink()) {
    const char* const name = context.category;
    const std::string_view category =
        name == nullptr || std::strcmp(name, "default") == 0
            ? std::string_view()
            : std::string_view(name);
    self->log_.forward(category, levelOf(type), text, std::source_location());
  }
  if (type == QtFatalMsg && self->before_fatal_) self->before_fatal_();
}

}  // namespace owl::external::qt::log
