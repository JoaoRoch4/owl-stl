// SPDX-License-Identifier: BSD-3-Clause
#include "routes.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMetaObject>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>
#include <utility>

#include "server.h"

namespace owl::external::qt::agent::detail {

namespace {

/** A hold's length when none is given. */
constexpr int kHoldMs = 800;
/** A drag's length when none is given. */
constexpr int kDragMs = 300;
/** The most strokes one scroll makes. */
constexpr int kMaxScrollStrokes = 20;
/** The most matches an ambiguous reply lists. */
constexpr qsizetype kMaxMatches = 20;

#ifdef Q_OS_LINUX
constexpr char kProcStatus[] = "/proc/self/status";
#else
constexpr char kProcStatus[] = "";
#endif

QByteArray fail(int status, const QString& why) {
  return jsonReply(status, QJsonObject{{QStringLiteral("error"), why}});
}

/** A reply that keeps every field, also from 400 on. */
QByteArray fullReply(int status, QJsonObject value) {
  value.insert(QStringLiteral("ok"), status < 400);
  const QByteArray json = QJsonDocument(value).toJson(QJsonDocument::Compact);
  return head(status, "application/json", json.size()) + json;
}

QByteArray onlyMethods(const char* allow) {
  const QByteArray body =
      QJsonDocument(QJsonObject{{QStringLiteral("error"),
                                 QStringLiteral("not with this method")},
                                {QStringLiteral("ok"), false}})
          .toJson(QJsonDocument::Compact);
  return head(405, "application/json", body.size(), allow) + body;
}

/** A figure in kB from /proc/self/status (`<name>:`); 0 off Linux. */
int procKb(const QByteArray& name) {
  QFile status(QString::fromLatin1(kProcStatus));
  if (!status.open(QIODevice::ReadOnly)) return 0;
  for (const QByteArray& line : status.readAll().split('\n')) {
    if (line.startsWith(name + ':')) {
      return line.mid(name.size() + 1).trimmed().split(' ').value(0).toInt();
    }
  }
  return 0;
}

std::optional<QJsonObject> bodyOf(const Request& request) {
  if (request.body.trimmed().isEmpty()) return QJsonObject{};
  QJsonParseError error{};
  const QJsonDocument document = QJsonDocument::fromJson(request.body, &error);
  if (error.error != QJsonParseError::NoError || !document.isObject()) {
    return std::nullopt;
  }
  return document.object();
}

/** A number field, or fallback when absent; std::nullopt when not one. */
std::optional<double> numberOf(const QJsonObject& body, const QString& name,
                               double fallback) {
  const QJsonValue value = body.value(name);
  if (value.isUndefined()) return fallback;
  if (!value.isDouble()) return std::nullopt;
  return value.toDouble();
}

/** A query item as an int in [low, high], fallback when absent. */
std::optional<int> intItem(const QUrlQuery& query, const QString& name,
                           int fallback, int low, int high) {
  if (!query.hasQueryItem(name)) return fallback;
  bool ok = false;
  const int value = query.queryItemValue(name).toInt(&ok);
  if (!ok || value < low || value > high) return std::nullopt;
  return value;
}

/** The selector's fields out of a query (find?key=…&index=1&at=0.5,0.2). */
QJsonObject fieldsOf(const QUrlQuery& query) {
  QJsonObject fields;
  for (const char* name : {"key", "objectName", "name", "type"}) {
    const QString key = QString::fromLatin1(name);
    if (query.hasQueryItem(key)) {
      fields.insert(key, query.queryItemValue(key, QUrl::FullyDecoded));
    }
  }
  for (const char* name : {"index", "x", "y"}) {
    const QString key = QString::fromLatin1(name);
    if (!query.hasQueryItem(key)) continue;
    const QString text = query.queryItemValue(key);
    bool ok = false;
    const double value = text.toDouble(&ok);
    fields.insert(key, ok ? QJsonValue(value) : QJsonValue(text));
  }
  if (query.hasQueryItem(QStringLiteral("at"))) {
    QJsonArray at;
    for (const QString& part :
         query.queryItemValue(QStringLiteral("at")).split(u',')) {
      bool ok = false;
      const double value = part.toDouble(&ok);
      at.append(ok ? QJsonValue(value) : QJsonValue(part));
    }
    fields.insert(QStringLiteral("at"), at);
  }
  return fields;
}

}  // namespace

Routes::Routes(QQuickWindow* window, AppSide* app, Reply reply)
    : window_(window),
      app_(app),
      reply_(std::move(reply)),
      finger_(new Finger(window, &context_)),
      settle_(new Settle(window, &context_)),
      alarm_(new Alarm(window, finger_->device(), &context_)),
      camera_(new Camera(window, &context_)) {
  QObject::connect(finger_, &Finger::done, &context_,
                   [this](const QJsonObject& result) { strokeDone(result); });
  QObject::connect(settle_, &Settle::settled, &context_,
                   [this](const QJsonObject& result) { settled(result); });
  QObject::connect(camera_, &Camera::taken, &context_,
                   [this](const QList<Frame>& frames) { taken(frames); });
}

Routes::~Routes() {
  film_.flush();
  report_.flush();
}

void Routes::handle(quint64 id, const Request& request) {
  const QByteArray name = request.path.mid(qstrlen(kPrefix));
  const bool get = request.method == "GET";
  const bool post = request.method == "POST";
  const auto getOnly = [&](auto&& route) {
    if (get) {
      route();
    } else {
      reply_(id, onlyMethods("GET"));
    }
  };
  if (name == "state") return getOnly([&] { state(id); });
  if (name == "tree") return getOnly([&] { tree(id); });
  if (name == "find") return getOnly([&] { find(id, request); });
  if (name == "shot") return getOnly([&] { picture(id, request, false); });
  if (name == "film") return getOnly([&] { picture(id, request, true); });
  if (name == "help") return getOnly([&] { commands(id); });
  if (name.startsWith("system/")) {
    return getOnly(
        [&] { system(id, QString::fromUtf8(name.mid(qstrlen("system/")))); });
  }
  const bool action = name == "tap" || name == "hold" || name == "drag" ||
                      name == "scroll" || name == "wait";
  if (name == "command" && get) return commands(id);
  if (action || name == "lease" || name == "command") {
    if (!post) {
      reply_(id, onlyMethods(name == "command" ? "GET, POST" : "POST"));
      return;
    }
    const std::optional<QJsonObject> body = bodyOf(request);
    if (!body) {
      reply_(id, fail(400, QStringLiteral("the body isn't a JSON object")));
    } else if (name == "lease") {
      lease(id, *body);
    } else if (name == "command") {
      command(id, *body);
    } else {
      act(id, name, *body);
    }
    return;
  }
  reply_(id, fail(404, QStringLiteral("no such route")));
}

void Routes::left(quint64 id) {
  if (!action_ || action_->id != id) return;
  action_->left = true;
  if (action_->settling) {
    settle_->cancel();
    action_.reset();
  }
  // In a stroke: the finger ends it, and then nextStroke() ends the action.
}

void Routes::state(quint64 id) {
  const bool shown = onScreen(window_);
  const QJsonObject screen{
      {QStringLiteral("onScreen"), shown},
      {QStringLiteral("width"), window_ != nullptr ? window_->width() : 0},
      {QStringLiteral("height"), window_ != nullptr ? window_->height() : 0},
      {QStringLiteral("dpr"),
       window_ != nullptr ? window_->devicePixelRatio() : 1.0}};
  const QJsonObject memory{{QStringLiteral("rssKb"), procKb("VmRSS")},
                           {QStringLiteral("swapKb"), procKb("VmSwap")}};
  reply_(id, jsonReply(200,
                       QJsonObject{
                           {QStringLiteral("screen"), screen},
                           {QStringLiteral("memory"), memory},
                           {QStringLiteral("busy"), action_.has_value()},
                           {QStringLiteral("userTouchedMsAgo"),
                            alarm_->lastRealMsAgo()},
                           {QStringLiteral("app"),
                            app_ != nullptr ? app_->state() : QJsonObject()}}));
}

void Routes::tree(quint64 id) {
  if (!onScreen(window_)) {
    reply_(id, fail(409, QStringLiteral("hidden")));
    return;
  }
  reply_(id, jsonReply(200, treeOf(window_)));
}

bool Routes::found(quint64 id, const Lookup& lookup) {
  switch (lookup.kind) {
    case Lookup::kFound:
      return true;
    case Lookup::kMissing:
      reply_(id, fail(404, QStringLiteral("no item matches")));
      return false;
    case Lookup::kHidden:
      reply_(id, fail(409, QStringLiteral("hidden")));
      return false;
    case Lookup::kAmbiguous: {
      QJsonArray matches;
      for (const QQuickItem* item :
           lookup.matches.first(std::min(kMaxMatches, lookup.matches.size()))) {
        matches.append(describe(item));
      }
      reply_(id, fullReply(
                     409, QJsonObject{{QStringLiteral("error"),
                                       QStringLiteral("%1 items match: give an "
                                                      "index")
                                           .arg(lookup.matches.size())},
                                      {QStringLiteral("matches"), matches}}));
      return false;
    }
  }
  return false;
}

void Routes::find(quint64 id, const Request& request) {
  QString why;
  const std::optional<Selector> selector = selectorFrom(
      fieldsOf(QUrlQuery(QString::fromLatin1(request.query))), &why);
  if (!selector) {
    reply_(id, fail(400, why));
    return;
  }
  const Lookup result = lookup(window_, *selector);
  if (!found(id, result)) return;
  reply_(id, jsonReply(200, QJsonObject{{QStringLiteral("x"), result.point.x()},
                                        {QStringLiteral("y"), result.point.y()},
                                        {QStringLiteral("item"),
                                         describe(result.item)}}));
}

void Routes::act(quint64 id, const QByteArray& kind, const QJsonObject& body) {
  if (action_) {
    reply_(id, fail(409, QStringLiteral("busy")));
    return;
  }
  if (!onScreen(window_)) {
    reply_(id, fail(409, QStringLiteral("hidden")));
    return;
  }
  const auto bad = [this, id](const QString& why) {
    reply_(id, fail(400, why));
  };
  const auto msOf = [&body](int fallback) -> std::optional<int> {
    const std::optional<double> ms =
        numberOf(body, QStringLiteral("ms"), fallback);
    if (!ms || *ms < 1 || *ms > kMaxWaitMs) return std::nullopt;
    return static_cast<int>(*ms);
  };
  const auto target = [&](const QJsonObject& fields) -> std::optional<Lookup> {
    QString why;
    const std::optional<Selector> selector = selectorFrom(fields, &why);
    if (!selector) {
      bad(why);
      return std::nullopt;
    }
    Lookup result = lookup(window_, *selector);
    if (!found(id, result)) return std::nullopt;
    return result;
  };
  const QString target_key = QStringLiteral("target");
  const QJsonObject fields =
      body.contains(target_key) ? body.value(target_key).toObject() : body;

  Action action;
  action.id = id;
  action.mark = alarm_->mark();
  if (kind == "tap" || kind == "hold") {
    const std::optional<int> ms = kind == "tap" ? kTapMs : msOf(kHoldMs);
    if (!ms) return bad(QStringLiteral("ms isn't from 1 to 10000"));
    const std::optional<Lookup> at = target(fields);
    if (!at) return;
    action.strokes.append(Stroke{at->point, at->point, *ms});
    action.target = at->item;
  } else if (kind == "drag") {
    const std::optional<int> ms = msOf(kDragMs);
    if (!ms) return bad(QStringLiteral("ms isn't from 1 to 10000"));
    QPointF from;
    QPointF to;
    if (body.contains(QStringLiteral("x1"))) {
      const auto x1 = numberOf(body, QStringLiteral("x1"), NAN);
      const auto y1 = numberOf(body, QStringLiteral("y1"), NAN);
      const auto x2 = numberOf(body, QStringLiteral("x2"), NAN);
      const auto y2 = numberOf(body, QStringLiteral("y2"), NAN);
      if (!x1 || !y1 || !x2 || !y2 || std::isnan(*x1) || std::isnan(*y1) ||
          std::isnan(*x2) || std::isnan(*y2)) {
        return bad(QStringLiteral("a drag needs x1, y1, x2 and y2"));
      }
      from = QPointF(*x1, *y1);
      to = QPointF(*x2, *y2);
    } else {
      const std::optional<Lookup> at =
          target(body.value(QStringLiteral("from")).toObject());
      if (!at) return;
      const auto dx = numberOf(body, QStringLiteral("dx"), 0);
      const auto dy = numberOf(body, QStringLiteral("dy"), 0);
      if (!dx || !dy) return bad(QStringLiteral("dx and dy are numbers"));
      from = at->point;
      to = from + QPointF(*dx, *dy);
    }
    action.strokes.append(Stroke{from, to, *ms});
    QQuickItem* under = hitAt(window_, from);
    QQuickItem* list = flickableOf(under);
    action.target = list != nullptr ? list : under;
  } else if (kind == "scroll") {
    const std::optional<Lookup> at = target(fields);
    if (!at) return;
    QQuickItem* list = flickableOf(at->item);
    if (list == nullptr) return bad(QStringLiteral("not in a Flickable"));
    const auto pages = numberOf(body, QStringLiteral("pages"), 0);
    const auto dp = numberOf(body, QStringLiteral("dp"), 0);
    if (!pages || !dp || (*pages == 0 && *dp == 0)) {
      return bad(QStringLiteral("a scroll needs pages or dp"));
    }
    const bool fling = body.value(QStringLiteral("fling")).toBool();
    const double height = list->height();
    double left = *pages != 0 ? *pages * height : *dp;
    const double most = std::max(1.0, height * 0.8);
    while (std::abs(left) >= 1 && action.strokes.size() < kMaxScrollStrokes) {
      const double piece = std::clamp(left, -most, most);
      if (const std::optional<Stroke> stroke =
              scrollStroke(list, 0, piece, fling)) {
        action.strokes.append(*stroke);
      }
      left -= piece;
    }
    action.target = list;
  } else {  // wait
    const std::optional<int> ms = msOf(kMaxWaitMs);
    if (!ms) return bad(QStringLiteral("ms isn't from 1 to 10000"));
    action.wait_ms = *ms;
    if (body.contains(target_key)) {
      const std::optional<Lookup> at = target(fields);
      if (!at) return;
      action.target = at->item;
    }
  }
  action.before = describe(action.target);
  action_ = std::move(action);
  nextStroke();
}

void Routes::nextStroke() {
  if (!action_) return;
  if (action_->left) {
    action_.reset();
    return;
  }
  if (!action_->strokes.isEmpty()) {
    if (!finger_->stroke(action_->strokes.takeFirst())) {
      const quint64 id = action_->id;
      action_.reset();
      reply_(id, fail(409, QStringLiteral("busy")));
    }
    return;
  }
  action_->settling = true;
  settle_->watch(action_->target, action_->wait_ms);
}

void Routes::strokeDone(const QJsonObject& result) {
  if (!action_ || action_->settling) return;
  if (!action_->hit) action_->hit = result.value(QStringLiteral("hit"));
  nextStroke();
}

void Routes::settled(const QJsonObject& result) {
  if (!action_ || !action_->settling) return;
  QJsonObject value = result;
  if (action_->hit) value.insert(QStringLiteral("hit"), *action_->hit);
  if (!action_->before.isEmpty()) {
    value.insert(QStringLiteral("before"), action_->before);
  }
  value.insert(QStringLiteral("userTouched"),
               alarm_->touchedSince(action_->mark));
  const quint64 id = action_->id;
  action_.reset();
  reply_(id, jsonReply(200, value));
}

void Routes::lease(quint64 id, const QJsonObject& body) {
  const QJsonValue ms = body.value(QStringLiteral("ms"));
  if (!ms.isDouble() || ms.toDouble() < 0) {
    reply_(id, fail(400, QStringLiteral("lease needs ms")));
    return;
  }
  const int wanted = static_cast<int>(std::min<double>(ms.toDouble(), 1e9));
  alarm_->lease(wanted);
  reply_(id, jsonReply(200, QJsonObject{{QStringLiteral("leaseMs"),
                                         std::min(wanted, kMaxLeaseMs)}}));
}

void Routes::picture(quint64 id, const Request& request, bool film) {
  if (!onScreen(window_)) {
    reply_(id, fail(409, QStringLiteral("hidden")));
    return;
  }
  if (picture_id_ != 0) {
    reply_(id, fail(409, QStringLiteral("busy")));
    return;
  }
  int frames = 1;
  int every = 0;
  if (film) {
    const QUrlQuery query(QString::fromLatin1(request.query));
    const std::optional<int> count =
        intItem(query, QStringLiteral("frames"), kFilmFrames, kFilmFramesMin,
                kFilmFramesMax);
    const std::optional<int> gap = intItem(query, QStringLiteral("every"),
                                           kEveryMs, kEveryMinMs, kEveryMaxMs);
    if (!count || !gap) {
      reply_(id, fail(400, QStringLiteral("frames is 2 to 16, every is 200 "
                                          "to 2000 ms")));
      return;
    }
    frames = *count;
    every = *gap;
  }
  picture_id_ = id;
  picture_is_film_ = film;
  if (!camera_->take(frames, every)) {
    picture_id_ = 0;
    reply_(id, fail(409, QStringLiteral("busy")));
  }
}

void Routes::taken(const QList<Frame>& frames) {
  const quint64 id = std::exchange(picture_id_, 0);
  if (id == 0) return;
  if (frames.isEmpty()) {
    reply_(id, fail(409, QStringLiteral("hidden")));
    return;
  }
  // PNG is slow: on agent-film, never on the GUI thread.
  film_.send([this, id, film = picture_is_film_, frames] {
    const QImage image = film ? composeFilm(frames) : frames.constFirst().image;
    replyLater(id, head(200, "image/png", std::nullopt) + png(image));
  });
}

void Routes::commands(quint64 id) {
  QJsonArray list;
  if (app_ != nullptr) {
    for (const CommandHelp& command : app_->commands()) {
      list.append(QJsonObject{{QStringLiteral("name"), command.name},
                              {QStringLiteral("help"), command.help}});
    }
  }
  reply_(id, jsonReply(200, QJsonObject{{QStringLiteral("commands"), list}}));
}

void Routes::command(quint64 id, const QJsonObject& body) {
  const QString name = body.value(QStringLiteral("name")).toString();
  const bool listed =
      app_ != nullptr &&
      std::ranges::any_of(app_->commands(), [&name](const CommandHelp& c) {
        return c.name == name;
      });
  if (!listed) {
    reply_(id, fail(404, QStringLiteral("no such command")));
    return;
  }
  const QJsonObject result =
      app_->command(name, body.value(QStringLiteral("args")).toObject());
  reply_(id, result.contains(QStringLiteral("error")) ? jsonReply(400, result)
                                                      : jsonReply(200, result));
}

void Routes::system(quint64 id, const QString& name) {
  if (app_ == nullptr || !app_->reports().contains(name)) {
    reply_(id, fail(404, QStringLiteral("no such report")));
    return;
  }
  if (const QString missing = app_->reportsMissing(); !missing.isEmpty()) {
    reply_(id, fail(503, missing));
    return;
  }
  // The system may take its time: never on the GUI thread.
  report_.send([this, id, name] {
    const QByteArray text = app_->report(name);
    replyLater(id, head(200, "text/plain; charset=utf-8", text.size()) + text);
  });
}

void Routes::replyLater(quint64 id, QByteArray bytes) {
  QMetaObject::invokeMethod(
      &context_, [this, id, bytes = std::move(bytes)] { reply_(id, bytes); },
      Qt::QueuedConnection);
}

}  // namespace owl::external::qt::agent::detail
