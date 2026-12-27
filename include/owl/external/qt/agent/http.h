// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent's HTTP framing: a request read out of the bytes a
// socket gives, within the limits, and the head of a response. Ported from
// the OwlView's protocol (src/ts/bridge.mts), whose rules it keeps.
#ifndef OWL_EXTERNAL_QT_AGENT_HTTP_H
#define OWL_EXTERNAL_QT_AGENT_HTTP_H

#include <QByteArray>
#include <QByteArrayView>
#include <QJsonObject>
#include <QString>
#include <QtGlobal>
#include <optional>

namespace owl::external::qt::agent {

/** Where a request stands; once past kIncomplete it stays. */
enum class ParseState { kIncomplete, kComplete, kBad, kTooLarge };

/** The head's cap, its blank line included. */
inline constexpr qsizetype kMaxHead = 8 * 1024;
/** The body's cap. */
inline constexpr qsizetype kMaxBody = 64 * 1024;

/** A request as the parser read it. */
struct Request {
  QByteArray method;        /**< "GET", "POST"… */
  QByteArray path;          /**< Before the '?' or '#'. */
  QByteArray query;         /**< Between the '?' and the '#'. */
  QByteArray body;          /**< Content-Length bytes; empty without one. */
  QByteArray authorization; /**< The header's value, blanks trimmed. */
};

/**
 * Reads one request out of the bytes as they come. HTTP/1.0 and 1.1, a body
 * only by Content-Length (Transfer-Encoding is refused), at most one
 * Content-Length and one Authorization.
 */
class Parser {
 public:
  /** Takes the next bytes; once past kIncomplete, the state stays. */
  ParseState feed(QByteArrayView bytes);
  /** What was read; whole once complete. */
  [[nodiscard]] const Request& request() const { return request_; }
  /** Why it is bad or too large, in English; empty otherwise. */
  [[nodiscard]] QString error() const { return error_; }
  [[nodiscard]] ParseState state() const { return state_; }

 private:
  ParseState refuse(ParseState state, const QString& why);
  ParseState readHead(qsizetype size);

  ParseState state_ = ParseState::kIncomplete;
  QByteArray buffer_;
  Request request_;
  QString error_;
  qsizetype body_start_ = -1; /**< Where the body begins; -1 before the head. */
  qsizetype body_size_ = 0;
};

/**
 * A response's head: the status line, Content-Type, Content-Length when
 * given (none for a body that ends when the connection closes),
 * Cache-Control: no-store, X-Content-Type-Options: nosniff, Connection:
 * close, Allow when given, and the blank line. Never a CORS header.
 */
[[nodiscard]] QByteArray head(int status, QByteArrayView contentType,
                              std::optional<qsizetype> length,
                              QByteArrayView allow = {});

/**
 * A whole JSON response: under 400, value with "ok": true; from 400 on,
 * {"error": value's error, "ok": false}.
 */
[[nodiscard]] QByteArray jsonReply(int status, const QJsonObject& value);

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_HTTP_H
