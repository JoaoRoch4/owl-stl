// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent::Agent: how an agent drives a Qt Quick app. An
// HTTP server on a random loopback address, port and token, with routes to
// see the window (tree, find, shot, film), act on it like a finger (tap,
// hold, drag, scroll, wait, each answered once the screen is still), read
// the log and run the app's commands (AppSide). The user, 2026-12-27: "vai
// ter que fazer uma api de interacao de agente na stl"; the design is
// owl-stl's docs/superpowers/specs/2026-12-27-owl-agent-design.md.
#ifndef OWL_EXTERNAL_QT_AGENT_AGENT_H
#define OWL_EXTERNAL_QT_AGENT_AGENT_H

#include <QObject>
#include <QQuickWindow>
#include <QString>
#include <memory>

#include "owl/external/qt/agent/appside.h"
#include "owl/external/qt/log/ring.h"

namespace owl::external::qt::agent {

/** How an Agent starts. */
struct AgentOptions {
  /** 127.0.0.1 instead of a random 127.x.y.z (for tests). */
  bool loopback = false;
};

/**
 * The agent of one window. Lives on the GUI thread; its server, on
 * agent-net. Off until start().
 */
class Agent : public QObject {
  Q_OBJECT

 public:
  using Options = AgentOptions;

  /** app and ring may be nullptr: no app's part, no log. */
  Agent(QQuickWindow* window, AppSide* app, owl::external::qt::log::Ring* ring,
        QObject* parent = nullptr);
  ~Agent() override;
  Agent(const Agent&) = delete;
  Agent& operator=(const Agent&) = delete;

  /**
   * Listens on a new address, port and token (each start draws new ones);
   * false, with error(), when it can't.
   */
  bool start(Options options = {});
  /** Closes the server and every connection; where() becomes empty. */
  void stop();
  [[nodiscard]] bool running() const;
  /** "<ip>:<port> token=<token>", or empty when off. Never logged. */
  [[nodiscard]] QString where() const;
  /** Why the last start() failed; empty otherwise. */
  [[nodiscard]] QString error() const;

 signals:
  void whereChanged();

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_AGENT_H
