// SPDX-License-Identifier: BSD-3-Clause
// The Agent's routes, private to owl::qt-agent: every request but the log's,
// answered on the GUI thread. An action (tap, hold, drag, scroll, wait) runs
// the finger, then waits for the screen to settle, then replies.
#ifndef OWL_EXTERNAL_QT_AGENT_ROUTES_H
#define OWL_EXTERNAL_QT_AGENT_ROUTES_H

#include <QByteArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QtGlobal>
#include <functional>
#include <optional>

#include "owl/async/errand.h"
#include "owl/external/qt/agent/alarm.h"
#include "owl/external/qt/agent/appside.h"
#include "owl/external/qt/agent/film.h"
#include "owl/external/qt/agent/finger.h"
#include "owl/external/qt/agent/http.h"
#include "owl/external/qt/agent/scene.h"
#include "owl/external/qt/agent/settle.h"

namespace owl::external::qt::agent::detail {

/** Sends a reply's bytes to a connection; called on the GUI thread. */
using Reply = std::function<void(quint64 id, const QByteArray& bytes)>;

/** GUI thread only. */
class Routes {
 public:
  Routes(QQuickWindow* window, AppSide* app, Reply reply);
  ~Routes();
  Routes(const Routes&) = delete;
  Routes& operator=(const Routes&) = delete;

  /** A whole, authorized request under kPrefix. */
  void handle(quint64 id, const Request& request);
  /** The client of id left: its action ends without a reply. */
  void left(quint64 id);

 private:
  /** The action under way: one at a time. */
  struct Action {
    quint64 id = 0;
    QList<Stroke> strokes;         /**< Still to make. */
    QPointer<QQuickItem> target;   /**< What the wait watches. */
    QJsonObject before;            /**< describe(target) at the start. */
    std::optional<QJsonValue> hit; /**< The first stroke's. */
    qint64 mark = 0;               /**< The alarm's, at the start. */
    int wait_ms = kMaxWaitMs;
    bool settling = false;
    bool left = false;
  };

  void state(quint64 id);
  void tree(quint64 id);
  void find(quint64 id, const Request& request);
  void act(quint64 id, const QByteArray& kind, const QJsonObject& body);
  void lease(quint64 id, const QJsonObject& body);
  void picture(quint64 id, const Request& request, bool film);
  void commands(quint64 id);
  void command(quint64 id, const QJsonObject& body);
  void system(quint64 id, const QString& name);

  /** Replies to a lookup that found nothing, or too much; true if found. */
  bool found(quint64 id, const Lookup& lookup);
  void nextStroke();
  void strokeDone(const QJsonObject& result);
  void settled(const QJsonObject& result);
  void taken(const QList<Frame>& frames);
  /** Back on the GUI thread, from an errand. */
  void replyLater(quint64 id, QByteArray bytes);

  QPointer<QQuickWindow> window_;
  AppSide* const app_;
  const Reply reply_;
  QObject context_; /**< The GUI side's: parent of the parts below. */
  Finger* finger_;
  Settle* settle_;
  Alarm* alarm_;
  Camera* camera_;
  std::optional<Action> action_;
  quint64 picture_id_ = 0;
  bool picture_is_film_ = false;
  // Last: they join first, while what their tasks touch still lives.
  owl::async::Errand film_{"agent-film"};
  owl::async::Errand report_{"agent-report"};
};

}  // namespace owl::external::qt::agent::detail

#endif  // OWL_EXTERNAL_QT_AGENT_ROUTES_H
