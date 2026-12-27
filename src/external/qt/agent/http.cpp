// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/http.h"

#include <QJsonDocument>
#include <QList>

namespace owl::external::qt::agent {

namespace {

/** RFC 7230's tchar: what a method or a header's name is made of. */
bool isTokenChar(char c) {
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
      (c >= '0' && c <= '9')) {
    return true;
  }
  return QByteArrayView("!#$%&'*+-.^_`|~").contains(c);
}

bool isToken(QByteArrayView text) {
  if (text.isEmpty()) return false;
  for (const char c : text) {
    if (!isTokenChar(c)) return false;
  }
  return true;
}

/**
 * A Content-Length: digits only. Past kMaxBody it stops counting and says
 * too large, so 13 digits never overflow.
 */
std::optional<qsizetype> lengthOf(QByteArrayView value, bool* tooLarge) {
  if (value.isEmpty()) return std::nullopt;
  qsizetype length = 0;
  for (const char c : value) {
    if (c < '0' || c > '9') return std::nullopt;
    if (length <= kMaxBody) length = length * 10 + (c - '0');
  }
  *tooLarge = length > kMaxBody;
  return length;
}

QByteArray reasonOf(int status) {
  switch (status) {
    case 200:
      return "OK";
    case 400:
      return "Bad Request";
    case 401:
      return "Unauthorized";
    case 404:
      return "Not Found";
    case 405:
      return "Method Not Allowed";
    case 409:
      return "Conflict";
    case 413:
      return "Content Too Large";
    case 431:
      return "Request Header Fields Too Large";
    case 500:
      return "Internal Server Error";
    case 503:
      return "Service Unavailable";
    default:
      return "Unknown";
  }
}

const QString kHeadTooLarge = QStringLiteral("the head is over 8 KiB");

}  // namespace

ParseState Parser::feed(QByteArrayView bytes) {
  if (state_ != ParseState::kIncomplete) return state_;
  buffer_.append(bytes);
  if (body_start_ < 0) {
    // The head ends at the first blank line, CRLF or LF alone.
    const qsizetype crlf = buffer_.indexOf("\r\n\r\n");
    const qsizetype lf = buffer_.indexOf("\n\n");
    qsizetype end = -1;
    qsizetype size = 0;
    if (crlf >= 0 && (lf < 0 || crlf < lf)) {
      end = crlf;
      size = crlf + 4;
    } else if (lf >= 0) {
      end = lf;
      size = lf + 2;
    }
    if (end < 0) {
      if (buffer_.size() > kMaxHead) {
        return refuse(ParseState::kTooLarge, kHeadTooLarge);
      }
      return state_;
    }
    if (size > kMaxHead) return refuse(ParseState::kTooLarge, kHeadTooLarge);
    if (const ParseState read = readHead(end);
        read != ParseState::kIncomplete) {
      return read;
    }
    body_start_ = size;
  }
  if (buffer_.size() - body_start_ < body_size_) return state_;
  request_.body = buffer_.sliced(body_start_, body_size_);
  buffer_.clear();
  state_ = ParseState::kComplete;
  return state_;
}

ParseState Parser::refuse(ParseState state, const QString& why) {
  state_ = state;
  error_ = why;
  buffer_.clear();
  return state_;
}

ParseState Parser::readHead(qsizetype size) {
  QList<QByteArray> lines = buffer_.first(size).split('\n');
  for (QByteArray& line : lines) {
    if (line.endsWith('\r')) line.chop(1);
  }
  const QList<QByteArray> parts = lines.constFirst().split(' ');
  if (parts.size() != 3) {
    return refuse(ParseState::kBad,
                  QStringLiteral("the request line isn't three parts"));
  }
  if (!isToken(parts.at(0))) {
    return refuse(ParseState::kBad, QStringLiteral("the method isn't a token"));
  }
  if (!parts.at(1).startsWith('/')) {
    return refuse(ParseState::kBad,
                  QStringLiteral("the target doesn't start with /"));
  }
  if (parts.at(2) != "HTTP/1.1" && parts.at(2) != "HTTP/1.0") {
    return refuse(ParseState::kBad, QStringLiteral("not HTTP/1.0 or 1.1"));
  }
  request_.method = parts.at(0);
  QByteArray target = parts.at(1);
  if (const qsizetype hash = target.indexOf('#'); hash >= 0) {
    target.truncate(hash);
  }
  if (const qsizetype mark = target.indexOf('?'); mark >= 0) {
    request_.query = target.mid(mark + 1);
    target.truncate(mark);
  }
  request_.path = target;

  bool has_length = false;
  bool has_authorization = false;
  for (qsizetype i = 1; i < lines.size(); ++i) {
    const QByteArray& line = lines.at(i);
    if (line.isEmpty()) continue;
    if (line.startsWith(' ') || line.startsWith('\t')) {
      return refuse(ParseState::kBad, QStringLiteral("a folded header line"));
    }
    const qsizetype colon = line.indexOf(':');
    if (colon <= 0 || !isToken(QByteArrayView(line).first(colon))) {
      return refuse(ParseState::kBad,
                    QStringLiteral("a header line without a name"));
    }
    const QByteArray name = line.first(colon).toLower();
    const QByteArray value = line.mid(colon + 1).trimmed();
    if (name == "transfer-encoding") {
      return refuse(ParseState::kBad,
                    QStringLiteral("Transfer-Encoding isn't taken"));
    }
    if (name == "content-length") {
      if (has_length) {
        return refuse(ParseState::kBad,
                      QStringLiteral("more than one Content-Length"));
      }
      has_length = true;
      bool too_large = false;
      const std::optional<qsizetype> length = lengthOf(value, &too_large);
      if (!length) {
        return refuse(ParseState::kBad,
                      QStringLiteral("Content-Length isn't a number"));
      }
      if (too_large) {
        return refuse(ParseState::kTooLarge,
                      QStringLiteral("the body is over 64 KiB"));
      }
      body_size_ = *length;
    } else if (name == "authorization") {
      if (has_authorization) {
        return refuse(ParseState::kBad,
                      QStringLiteral("more than one Authorization"));
      }
      has_authorization = true;
      request_.authorization = value;
    }
  }
  return ParseState::kIncomplete;
}

QByteArray head(int status, QByteArrayView contentType,
                std::optional<qsizetype> length, QByteArrayView allow) {
  QByteArray text = "HTTP/1.1 " + QByteArray::number(status) + ' ' +
                    reasonOf(status) + "\r\nContent-Type: ";
  text.append(contentType);
  text += "\r\n";
  if (length) {
    text += "Content-Length: " + QByteArray::number(*length) + "\r\n";
  }
  text +=
      "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
      "Connection: close\r\n";
  if (!allow.isEmpty()) {
    text += "Allow: ";
    text.append(allow);
    text += "\r\n";
  }
  text += "\r\n";
  return text;
}

QByteArray jsonReply(int status, const QJsonObject& value) {
  QJsonObject body;
  if (status < 400) {
    body = value;
    body.insert(QStringLiteral("ok"), true);
  } else {
    body.insert(QStringLiteral("error"), value.value(QStringLiteral("error")));
    body.insert(QStringLiteral("ok"), false);
  }
  const QByteArray json = QJsonDocument(body).toJson(QJsonDocument::Compact);
  return head(status, "application/json", json.size()) + json;
}

}  // namespace owl::external::qt::agent
