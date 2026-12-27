// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/http.h"

namespace owl::external::qt::agent {

ParseState Parser::feed(QByteArrayView /*bytes*/) { return state_; }

ParseState Parser::refuse(ParseState state, const QString& why) {
  state_ = state;
  error_ = why;
  return state_;
}

ParseState Parser::readHead(qsizetype /*size*/) { return state_; }

QByteArray head(int /*status*/, QByteArrayView /*contentType*/,
                std::optional<qsizetype> /*length*/, QByteArrayView /*allow*/) {
  return {};
}

QByteArray jsonReply(int /*status*/, const QJsonObject& /*value*/) {
  return {};
}

}  // namespace owl::external::qt::agent
