// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/agent.h"

#include <QEventLoop>
#include <QHostAddress>
#include <QMessageLogger>
#include <QMetaObject>
#include <QPointer>
#include <QRandomGenerator>
#include <QThread>
#include <array>
#include <utility>

#include "owl/external/qt/async/thread.h"
#include "routes.h"
#include "server.h"

namespace owl::external::qt::agent {

namespace {

/** The token's random bytes: 64 hex digits. */
constexpr int kTokenBytes = 32;

/** "agent: on" and "agent: off", and nothing else: never where or token. */
void say(const char* text) {
  QMessageLogger(nullptr, 0, nullptr, "owl.agent").info("%s", text);
}

QByteArray newToken() {
  std::array<quint32, kTokenBytes / 4> words{};
  QRandomGenerator::system()->fillRange(words.data(),
                                        static_cast<qsizetype>(words.size()));
  QByteArray bytes(kTokenBytes, Qt::Uninitialized);
  for (std::size_t i = 0; i < words.size(); ++i) {
    for (std::size_t b = 0; b < 4; ++b) {
      bytes[static_cast<qsizetype>(i * 4 + b)] =
          static_cast<char>((words.at(i) >> (8 * b)) & 0xFF);
    }
  }
  return bytes.toHex();
}

/** 127.x.y.z, each from 1 to 254: another app can't guess it. */
QString newHost() {
  QRandomGenerator* random = QRandomGenerator::system();
  return QStringLiteral("127.%1.%2.%3")
      .arg(random->bounded(1, 255))
      .arg(random->bounded(1, 255))
      .arg(random->bounded(1, 255));
}

}  // namespace

class Agent::Impl {
 public:
  Impl(QQuickWindow* window, AppSide* app, owl::external::qt::log::Ring* ring)
      : ring_(ring),
        routes_(window, app, [this](quint64 id, const QByteArray& bytes) {
          reply(id, bytes);
        }) {}

  ~Impl() { stop(); }

  bool start(Options options) {
    stop();
    const QByteArray token = newToken();
    const QString host =
        options.loopback ? QStringLiteral("127.0.0.1") : newHost();
    // Both called on agent-net; both post to the GUI thread's context_.
    auto forward = [this](quint64 id, const Request& request) {
      QMetaObject::invokeMethod(
          &context_, [this, id, request] { routes_.handle(id, request); },
          Qt::QueuedConnection);
    };
    auto left = [this](quint64 id) {
      QMetaObject::invokeMethod(
          &context_, [this, id] { routes_.left(id); }, Qt::QueuedConnection);
    };
    server_ = std::make_unique<detail::Server>(token, ring_, std::move(forward),
                                               std::move(left));
    detail::Server* server = server_.get();
    net_ = owl::async::thread<QThread>::create("agent-net", [server] {
      QEventLoop().exec();
      server->finish();
    });
    server_->moveToThread(net_.get());
    net_->start();
    bool listening = false;
    quint16 port = 0;
    QString why;
    QMetaObject::invokeMethod(
        server,
        [&] { listening = server->listen(QHostAddress(host), &port, &why); },
        Qt::BlockingQueuedConnection);
    if (!listening) {
      stop();
      error_ = why;
      return false;
    }
    error_.clear();
    where_ = host + u':' + QString::number(port) + QStringLiteral(" token=") +
             QString::fromLatin1(token);
    say("agent: on");
    return true;
  }

  /** True if it was on. */
  bool stop() {
    if (!net_) return false;
    // Only a start() that listened said "agent: on".
    const bool was_on = !where_.isEmpty();
    // Its loop ends, then the server closes its sockets on agent-net.
    net_->ask_to_die();
    net_.reset();
    server_.reset();
    where_.clear();
    if (was_on) say("agent: off");
    return true;
  }

  [[nodiscard]] bool running() const { return net_ != nullptr; }
  [[nodiscard]] QString where() const { return where_; }
  [[nodiscard]] QString error() const { return error_; }

 private:
  /** GUI thread: to the server's thread, if it is still on. */
  void reply(quint64 id, const QByteArray& bytes) {
    detail::Server* server = server_.get();
    if (server == nullptr) return;
    QMetaObject::invokeMethod(
        server, [server, id, bytes] { server->answer(id, bytes); },
        Qt::QueuedConnection);
  }

  owl::external::qt::log::Ring* const ring_;
  detail::Routes routes_;
  /** The GUI thread's anchor for what agent-net posts; gone before routes_. */
  QObject context_;
  std::unique_ptr<detail::Server> server_;
  std::unique_ptr<owl::async::thread<QThread>> net_;
  QString where_;
  QString error_;
};

Agent::Agent(QQuickWindow* window, AppSide* app,
             owl::external::qt::log::Ring* ring, QObject* parent)
    : QObject(parent), impl_(std::make_unique<Impl>(window, app, ring)) {}

Agent::~Agent() = default;

bool Agent::start(Options options) {
  const bool started = impl_->start(options);
  emit whereChanged();
  return started;
}

void Agent::stop() {
  if (impl_->stop()) emit whereChanged();
}

bool Agent::running() const { return impl_->running(); }

QString Agent::where() const { return impl_->where(); }

QString Agent::error() const { return impl_->error(); }

}  // namespace owl::external::qt::agent
