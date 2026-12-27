// SPDX-License-Identifier: BSD-3-Clause
// The Agent's server, private to owl::qt-agent: lives on agent-net, owns
// the sockets, reads each request, checks the token, serves the log there,
// and hands every other request to the GUI thread.
#ifndef OWL_EXTERNAL_QT_AGENT_SERVER_H
#define OWL_EXTERNAL_QT_AGENT_SERVER_H

#include <QByteArray>
#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QtGlobal>
#include <functional>
#include <map>
#include <memory>

#include "owl/external/qt/agent/http.h"
#include "owl/external/qt/log/ring.h"

namespace owl::external::qt::agent::detail {

/** A whole request, handed to the GUI thread with its connection's id. */
using Forward = std::function<void(quint64 id, const Request& request)>;
/** The client of a handed request left before its reply. */
using Left = std::function<void(quint64 id)>;

/** The routes' prefix, kept from the OwlView's debug bridge. */
inline constexpr char kPrefix[] = "/debug/";

/**
 * Made on the GUI thread, then moved to agent-net, where every member
 * function but the constructor runs.
 */
class Server : public QObject {
 public:
  /** forward and left are called on agent-net. ring may be nullptr. */
  Server(QByteArray token, owl::external::qt::log::Ring* ring, Forward forward,
         Left left);
  ~Server() override;
  Server(const Server&) = delete;
  Server& operator=(const Server&) = delete;

  /** Listens on host, any free port; false with why. */
  bool listen(const QHostAddress& host, quint16* port, QString* why);
  /** Writes a reply and closes; dropped when the client is gone. */
  void answer(quint64 id, const QByteArray& bytes);
  /** Closes the server and every connection. */
  void finish();

 private:
  struct Connection {
    QPointer<QTcpSocket> socket;
    Parser parser;
    QTimer* deadline = nullptr; /**< The socket's child. */
    bool handed = false;        /**< Given to the GUI, no reply yet. */
  };

  void accept();
  void serve(QTcpSocket* socket);
  void read(quint64 id);
  void route(quint64 id, Connection& connection);
  void log(quint64 id, const Request& request);
  void stream(quint64 id, const Request& request);
  [[nodiscard]] bool authorized(const QByteArray& authorization) const;

  const QByteArray expected_; /**< "Bearer <token>". */
  owl::external::qt::log::Ring* const ring_;
  const Forward forward_;
  const Left left_;
  std::unique_ptr<QTcpServer> server_;
  std::map<quint64, Connection> connections_;
};

/** Every connection's id, across every Server: a stale reply finds none. */
[[nodiscard]] quint64 nextId();

}  // namespace owl::external::qt::agent::detail

#endif  // OWL_EXTERNAL_QT_AGENT_SERVER_H
