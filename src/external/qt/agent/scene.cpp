// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/scene.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QMetaObject>
#include <QRectF>
#include <QVariant>
#include <algorithm>
#include <functional>
#include <utility>

namespace owl::external::qt::agent {

namespace {

/**
 * The QML type an item is, as QML names it: the class without its
 * namespaces, without the _QML_ suffix of a QML file's type.
 */
QString typeOf(const QObject* object) {
  QString name = QString::fromLatin1(object->metaObject()->className());
  const qsizetype scope = name.lastIndexOf(QStringLiteral("::"));
  if (scope >= 0) name.remove(0, scope + 2);
  const qsizetype qml = name.indexOf(QStringLiteral("_QML"));
  if (qml > 0) name.truncate(qml);
  return name;
}

/** Accessible.name: the attached object is a child of its item. */
QString accessibleName(const QQuickItem* item) {
  for (const QObject* child : item->children()) {
    if (qstrcmp(child->metaObject()->className(), "QQuickAccessibleAttached") ==
        0) {
      return child->property("name").toString();
    }
  }
  return {};
}

QString keyOf(const QQuickItem* item) {
  const QVariant key = item->property(kKeyProperty);
  return key.typeId() == QMetaType::QString ? key.toString() : QString();
}

bool shows(const QQuickItem* item) {
  return item->isVisible() && item->opacity() > 0;
}

/** Whether pointer events stop at the item (a handler, a MouseArea…). */
bool takesInput(const QQuickItem* item) {
  if (item->acceptedMouseButtons() != Qt::NoButton ||
      item->acceptTouchEvents()) {
    return true;
  }
  return std::ranges::any_of(item->children(), [](const QObject* child) {
    return child->inherits("QQuickPointerHandler");
  });
}

/** visit(item, the part of it that can be seen, depth); false stops. */
using Visit = std::function<bool(QQuickItem*, const QRectF&, int)>;

/**
 * Every item that shows and lies at least partly in what can be seen (the
 * window, cut by every clipping ancestor), depth first. False once visit
 * stopped it.
 */
bool walk(QQuickItem* item, const QRectF& seen, int depth, const Visit& visit) {
  if (!shows(item)) return true;
  const QRectF rect = item->mapRectToScene(item->boundingRect());
  const QRectF part = rect.intersected(seen);
  if (!part.isEmpty() && !visit(item, part, depth)) return false;
  const QRectF inner = item->clip() ? part : seen;
  if (inner.isEmpty()) return true;
  for (QQuickItem* child : item->childItems()) {
    if (!walk(child, inner, depth + 1, visit)) return false;
  }
  return true;
}

QRectF windowRect(const QQuickWindow* window) {
  return {QPointF(0, 0), QSizeF(window->size())};
}

bool matches(const QQuickItem* item, const Selector& selector) {
  if (!selector.key.isEmpty() && keyOf(item) != selector.key) return false;
  if (!selector.objectName.isEmpty() &&
      item->objectName() != selector.objectName) {
    return false;
  }
  if (!selector.name.isEmpty() && accessibleName(item) != selector.name) {
    return false;
  }
  return selector.type.isEmpty() || typeOf(item) == selector.type;
}

/**
 * The topmost item under point that takes input, among item and its
 * children in paint order; deepest becomes the topmost item there at all.
 */
QQuickItem* topAt(QQuickItem* item, QPointF point, QQuickItem** deepest) {
  if (!shows(item)) return nullptr;
  const bool over = item->contains(item->mapFromScene(point));
  if (item->clip() && !over) return nullptr;
  QList<QQuickItem*> children = item->childItems();
  std::ranges::stable_sort(children, {}, &QQuickItem::z);
  for (auto it = children.crbegin(); it != children.crend(); ++it) {
    if (QQuickItem* found = topAt(*it, point, deepest)) return found;
  }
  if (!over) return nullptr;
  if (*deepest == nullptr) *deepest = item;
  return takesInput(item) ? item : nullptr;
}

}  // namespace

std::optional<Selector> selectorFrom(const QJsonObject& fields, QString* why) {
  Selector selector;
  const std::pair<QString, QString Selector::*> strings[] = {
      {QStringLiteral("key"), &Selector::key},
      {QStringLiteral("objectName"), &Selector::objectName},
      {QStringLiteral("name"), &Selector::name},
      {QStringLiteral("type"), &Selector::type}};
  for (const auto& [name, field] : strings) {
    const QJsonValue value = fields.value(name);
    if (value.isUndefined()) continue;
    if (!value.isString()) {
      *why = name + QStringLiteral(" isn't a string");
      return std::nullopt;
    }
    selector.*field = value.toString();
  }
  if (const QJsonValue index = fields.value(QStringLiteral("index"));
      !index.isUndefined()) {
    if (!index.isDouble() || index.toDouble() < 0 ||
        index.toDouble() != index.toInt()) {
      *why = QStringLiteral("index isn't a whole number from 0");
      return std::nullopt;
    }
    selector.index = index.toInt();
  }
  if (const QJsonValue at = fields.value(QStringLiteral("at"));
      !at.isUndefined()) {
    const QJsonArray pair = at.toArray();
    const auto fraction = [](const QJsonValue& value) {
      return value.isDouble() && value.toDouble() >= 0 && value.toDouble() <= 1;
    };
    if (pair.size() != 2 || !fraction(pair.at(0)) || !fraction(pair.at(1))) {
      *why = QStringLiteral("at isn't [fx, fy], each from 0 to 1");
      return std::nullopt;
    }
    selector.at = QPointF(pair.at(0).toDouble(), pair.at(1).toDouble());
  }
  const QJsonValue x = fields.value(QStringLiteral("x"));
  const QJsonValue y = fields.value(QStringLiteral("y"));
  if (!x.isUndefined() || !y.isUndefined()) {
    if (!x.isDouble() || !y.isDouble()) {
      *why = QStringLiteral("a point needs x and y, both numbers");
      return std::nullopt;
    }
    selector.point = QPointF(x.toDouble(), y.toDouble());
  }
  if (!selector.point && selector.key.isEmpty() &&
      selector.objectName.isEmpty() && selector.name.isEmpty() &&
      selector.type.isEmpty()) {
    *why = QStringLiteral("no target: key, objectName, name, type, or x and y");
    return std::nullopt;
  }
  return selector;
}

bool onScreen(const QQuickWindow* window) {
  return window != nullptr && window->isVisible() && window->isExposed() &&
         window->contentItem() != nullptr;
}

Lookup lookup(QQuickWindow* window, const Selector& selector) {
  Lookup result;
  if (!onScreen(window)) {
    result.kind = Lookup::kHidden;
    return result;
  }
  if (selector.point) {
    QQuickItem* hit = hitAt(window, *selector.point);
    if (hit == nullptr) return result;
    result.kind = Lookup::kFound;
    result.item = hit;
    result.point = *selector.point;
    return result;
  }
  QList<QQuickItem*> found;
  QList<QRectF> parts;
  walk(window->contentItem(), windowRect(window), 0,
       [&](QQuickItem* item, const QRectF& part, int) {
         if (matches(item, selector)) {
           found.append(item);
           parts.append(part);
         }
         return true;
       });
  qsizetype chosen = 0;
  if (selector.index >= 0) {
    if (selector.index >= found.size()) return result;
    chosen = selector.index;
  } else if (found.size() > 1) {
    result.kind = Lookup::kAmbiguous;
    result.matches = found;
    return result;
  } else if (found.isEmpty()) {
    return result;
  }
  const QRectF part = parts.at(chosen);
  result.kind = Lookup::kFound;
  result.item = found.at(chosen);
  result.point = QPointF(part.x() + part.width() * selector.at.x(),
                         part.y() + part.height() * selector.at.y());
  return result;
}

QQuickItem* hitAt(QQuickWindow* window, QPointF point) {
  if (window == nullptr || window->contentItem() == nullptr ||
      !windowRect(window).contains(point)) {
    return nullptr;
  }
  QQuickItem* deepest = nullptr;
  QQuickItem* top = topAt(window->contentItem(), point, &deepest);
  return top != nullptr ? top : deepest;
}

QJsonObject describe(const QQuickItem* item) {
  if (item == nullptr) return {};
  const QRectF rect = item->mapRectToScene(item->boundingRect());
  QJsonObject entry{{QStringLiteral("type"), typeOf(item)},
                    {QStringLiteral("x"), rect.x()},
                    {QStringLiteral("y"), rect.y()},
                    {QStringLiteral("w"), rect.width()},
                    {QStringLiteral("h"), rect.height()}};
  const auto add = [&entry](const QString& name, const QString& value) {
    if (!value.isEmpty()) entry.insert(name, value);
  };
  add(QStringLiteral("objectName"), item->objectName());
  add(QStringLiteral("key"), keyOf(item));
  add(QStringLiteral("name"), accessibleName(item));
  if (const QVariant text = item->property("text");
      text.typeId() == QMetaType::QString) {
    add(QStringLiteral("text"), text.toString());
  }
  return entry;
}

QJsonObject treeOf(QQuickWindow* window) {
  if (!onScreen(window)) return QJsonObject{{QStringLiteral("hidden"), true}};
  QJsonArray items;
  bool truncated = false;
  walk(window->contentItem(), windowRect(window), 0,
       [&](QQuickItem* item, const QRectF&, int depth) {
         if (items.size() >= kMaxItems) {
           truncated = true;
           return false;
         }
         QJsonObject entry = describe(item);
         entry.insert(QStringLiteral("depth"), depth);
         items.append(entry);
         return true;
       });
  return QJsonObject{{QStringLiteral("items"), items},
                     {QStringLiteral("truncated"), truncated}};
}

}  // namespace owl::external::qt::agent
