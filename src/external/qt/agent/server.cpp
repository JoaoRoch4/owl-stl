// SPDX-License-Identifier: BSD-3-Clause
#include "server.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>
#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>

#include "owl/log/level.h"

namespace owl::external::qt::agent::detail {

namespace {

/** Time for a client to send a whole request. */
constexpr int kRequestMs = 10000;
/** Connections at once; more are closed at once. */
constexpr std::size_t kMaxConnections = 32;
/** How often a stream looks for new lines. */
constexpr int kStreamMs = 250;

std::atomic<quint64> last_id{0};

QString textOf(const owl::external::qt::log::Record& record) {
  const std::string_view level = owl::log::name_of(record.level);
  return record.time.toString(QStringLiteral("HH:mm:ss.zzz")) + u' ' +
         QString::fromLatin1(level.data(),
                             static_cast<qsizetype>(level.size())) +
         u' ' + record.category + QStringLiteral(": ") + record.message;
}

qint64 sinceOf(const Request& request) {
  return QUrlQuery(QString::fromLatin1(request.query))
      .queryItemValue(QStringLiteral("since"))
      .toLongLong();
}

QByteArray error(int status, const QString& why) {
  return jsonReply(status, QJsonObject{{QStringLiteral("error"), why}});
}

}  // namespace

quint64 nextId() { return ++last_id; }

Server::Server(QByteArray token, owl::external::qt::log::Ring* ring,
               Forward forward, Left left)
    : expected_("Bearer " + token),
      ring_(ring),
      forward_(std::move(forward)),
      left_(std::move(left)) {}

Server::~Server() = default;

bool Server::listen(const QHostAddress& host, quint16* port, QString* why) {
  auto server = std::make_unique<QTcpServer>();
  // The loopback only: nothing on the network reaches it.
  if (!server->listen(host, 0)) {
    *why = server->errorString();
    return false;
  }
  *port = server->serverPort();
  server_ = std::move(server);
  connect(server_.get(), &QTcpServer::newConnection, this, &Server::accept);
  return true;
}

void Server::finish() {
  // The sockets are the server's children: each one's destroyed() tells the
  // GUI that a handed request's client left.
  for (auto& [id, connection] : connections_) {
    if (connection.socket != nullptr) connection.socket->abort();
  }
  server_.reset();
}

void Server::accept() {
  while (QTcpSocket* socket = server_->nextPendingConnection()) {
    if (connections_.size() >= kMaxConnections) {
      socket->abort();
      socket->deleteLater();
      continue;
    }
    serve(socket);
  }
}

void Server::serve(QTcpSocket* socket) {
  const quint64 id = nextId();
  auto* deadline = new QTimer(socket);
  deadline->setSingleShot(true);
  connect(deadline, &QTimer::timeout, socket, [socket] { socket->abort(); });
  deadline->start(kRequestMs);
  connections_.emplace(id, Connection{socket, Parser(), deadline, false});
  connect(socket, &QObject::destroyed, this, [this, id] {
    const auto it = connections_.find(id);
    if (it == connections_.end()) return;
    const bool handed = it->second.handed;
    connections_.erase(it);
    if (handed) left_(id);
  });
  connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
  connect(socket, &QTcpSocket::readyRead, this, [this, id] { read(id); });
}

void Server::read(quint64 id) {
  const auto it = connections_.find(id);
  if (it == connections_.end() || it->second.socket == nullptr) return;
  Connection& connection = it->second;
  const QByteArray bytes = connection.socket->readAll();
  if (connection.parser.state() != ParseState::kIncomplete) return;
  switch (connection.parser.feed(bytes)) {
    case ParseState::kIncomplete:
      return;
    case ParseState::kBad:
      answer(id, error(400, connection.parser.error()));
      return;
    case ParseState::kTooLarge:
      answer(id, error(413, connection.parser.error()));
      return;
    case ParseState::kComplete:
      connection.deadline->stop();
      route(id, connection);
      return;
  }
}

void Server::route(quint64 id, Connection& connection) {
  const Request& request = connection.parser.request();
  if (!authorized(request.authorization)) {
    answer(id, error(401, QStringLiteral("no token, or not this one")));
    return;
  }
  if (!request.path.startsWith(kPrefix)) {
    answer(id, error(404, QStringLiteral("no such route")));
    return;
  }
  const QByteArray name = request.path.mid(qstrlen(kPrefix));
  if (name == "log" || name == "stream") {
    if (request.method != "GET") {
      const QByteArray body =
          QJsonDocument(
              QJsonObject{{QStringLiteral("error"), QStringLiteral("GET only")},
                          {QStringLiteral("ok"), false}})
              .toJson(QJsonDocument::Compact);
      answer(id, head(405, "application/json", body.size(), "GET") + body);
      return;
    }
    if (ring_ == nullptr) {
      answer(id, error(404, QStringLiteral("no log")));
      return;
    }
    if (name == "log") {
      log(id, request);
    } else {
      stream(id, request);
    }
    return;
  }
  connection.handed = true;
  forward_(id, request);
}

void Server::log(quint64 id, const Request& request) {
  QJsonArray lines;
  for (const auto& line : ring_->since(sinceOf(request))) {
    lines.append(QJsonObject{
        {QStringLiteral("seq"), line.seq},
        {QStringLiteral("time"), line.record.time.toString(Qt::ISODateWithMs)},
        {QStringLiteral("text"), textOf(line.record)}});
  }
  answer(id,
         jsonReply(200, QJsonObject{{QStringLiteral("lines"), lines},
                                    {QStringLiteral("last"), ring_->last()}}));
}

void Server::stream(quint64 id, const Request& request) {
  QTcpSocket* socket = connections_.at(id).socket;
  socket->write(head(200, "text/plain; charset=utf-8", std::nullopt));
  auto seen = std::make_shared<qint64>(
      std::clamp<qint64>(sinceOf(request), 0, ring_->last()));
  const auto pull = [this, socket, seen] {
    const auto lines = ring_->since(*seen);
    if (lines.isEmpty()) return;
    QByteArray text;
    if (const qint64 gone = lines.constFirst().seq - *seen - 1; gone > 0) {
      text += "(" + QByteArray::number(gone) + " lines gone)\n";
    }
    for (const auto& line : lines) text += textOf(line.record).toUtf8() + '\n';
    *seen = lines.constLast().seq;
    socket->write(text);
  };
  pull();
  auto* timer = new QTimer(socket);
  connect(timer, &QTimer::timeout, socket, pull);
  timer->start(kStreamMs);
}

void Server::answer(quint64 id, const QByteArray& bytes) {
  const auto it = connections_.find(id);
  if (it == connections_.end() || it->second.socket == nullptr) return;
  it->second.handed = false;
  it->second.deadline->stop();
  QTcpSocket* socket = it->second.socket;
  socket->write(bytes);
  // Closes once the bytes are out.
  socket->disconnectFromHost();
}

bool Server::authorized(const QByteArray& authorization) const {
  // In constant time: how long a wrong token took says nothing of it.
  const qsizetype size = std::max(authorization.size(), expected_.size());
  unsigned char diff = authorization.size() == expected_.size() ? 0 : 1;
  for (qsizetype i = 0; i < size; ++i) {
    const auto a = static_cast<unsigned char>(
        i < authorization.size() ? authorization.at(i) : 0);
    const auto b =
        static_cast<unsigned char>(i < expected_.size() ? expected_.at(i) : 0);
    diff |= static_cast<unsigned char>(a ^ b);
  }
  return diff == 0;
}

}  // namespace owl::external::qt::agent::detail
