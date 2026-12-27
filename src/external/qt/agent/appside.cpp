// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/appside.h"

namespace owl::external::qt::agent {

AppSide::~AppSide() = default;

QJsonObject AppSide::state() const { return {}; }

QList<CommandHelp> AppSide::commands() const { return {}; }

QJsonObject AppSide::command(const QString& name, const QJsonObject& /*args*/) {
  return QJsonObject{
      {QStringLiteral("error"), QStringLiteral("no command ") + name}};
}

QStringList AppSide::reports() const { return {}; }

QString AppSide::reportsMissing() const { return {}; }

QByteArray AppSide::report(const QString& /*name*/) { return {}; }

}  // namespace owl::external::qt::agent
