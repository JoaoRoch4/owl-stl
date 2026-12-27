// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent::AppSide: what of the agent's routes is the app's
// own (its state, its commands, its system reports). The library knows
// nothing of a player or an editor: the app derives this, and the Agent
// calls it.
#ifndef OWL_EXTERNAL_QT_AGENT_APPSIDE_H
#define OWL_EXTERNAL_QT_AGENT_APPSIDE_H

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace owl::external::qt::agent {

/** A command's name and its one help line. */
struct CommandHelp {
  QString name;
  QString help;
};

/**
 * The app's part of the agent. Every function but report() is called on the
 * GUI thread. The defaults have nothing: no state of the app's, no
 * commands, no reports.
 */
class AppSide {
 public:
  AppSide() = default;
  virtual ~AppSide();
  AppSide(const AppSide&) = delete;
  AppSide& operator=(const AppSide&) = delete;

  /** The app's part of GET state, put under "app". */
  [[nodiscard]] virtual QJsonObject state() const;

  /** The commands POST command runs, with their help (GET command). */
  [[nodiscard]] virtual QList<CommandHelp> commands() const;

  /**
   * Runs a command commands() lists (no other name reaches it): {done: true}
   * with an optional text, or {error}.
   */
  virtual QJsonObject command(const QString& name, const QJsonObject& args);

  /** The system reports GET system/<name> gives: a fixed list. */
  [[nodiscard]] virtual QStringList reports() const;

  /** Why no report can be had now (503); empty when they can. */
  [[nodiscard]] virtual QString reportsMissing() const;

  /**
   * A listed report's text. Called off the GUI thread (agent-report), and
   * may block while the system answers.
   */
  virtual QByteArray report(const QString& name);
};

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_APPSIDE_H
