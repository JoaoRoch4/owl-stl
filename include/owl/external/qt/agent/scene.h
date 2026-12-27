// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent's view of the scene: what an agent names
// (Selector), the item it means at this moment (lookup), the item a point
// lands on (hitAt), and the items on screen (treeOf). GUI thread only.
#ifndef OWL_EXTERNAL_QT_AGENT_SCENE_H
#define OWL_EXTERNAL_QT_AGENT_SCENE_H

#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <optional>

namespace owl::external::qt::agent {

/**
 * The property an app declares on what has no stable name (a list's
 * delegates): `property string agentKey: model.source`. Never display text,
 * so it holds in a privacy mode that shows names as emoji.
 */
inline constexpr char kKeyProperty[] = "agentKey";
/** The tree's cap. */
inline constexpr int kMaxItems = 2000;

/**
 * What an agent names: the fields it gives must all match (key, objectName,
 * the accessible name, the QML type), or a point in the window's logical
 * units. at is the point inside the item, as fractions of its size.
 */
struct Selector {
  QString key;
  QString objectName;
  QString name;
  QString type;
  int index = -1; /**< The n-th match, in tree order; -1 for "only one". */
  QPointF at{0.5, 0.5};
  std::optional<QPointF> point;
};

/**
 * A selector out of a request's fields: key, objectName, name, type, index,
 * at ([fx, fy], each 0 to 1), or x and y. Nothing at all, a half point or an
 * out-of-range at is std::nullopt, and why says what.
 */
[[nodiscard]] std::optional<Selector> selectorFrom(const QJsonObject& fields,
                                                   QString* why);

/** What a selector means now. */
struct Lookup {
  enum Kind { kFound, kMissing, kAmbiguous, kHidden };
  Kind kind = kMissing;
  QPointer<QQuickItem> item;  /**< kFound: the item (a point's: the hit). */
  QPointF point;              /**< kFound: where to touch, scene units. */
  QList<QQuickItem*> matches; /**< kAmbiguous: every match, in tree order. */
};

/** Whether the window is on screen (exposed, with content). */
[[nodiscard]] bool onScreen(const QQuickWindow* window);

/**
 * The item a selector names: visible ones only, in tree order. kHidden when
 * the window isn't on screen; kAmbiguous for more than one match without an
 * index.
 */
[[nodiscard]] Lookup lookup(QQuickWindow* window, const Selector& selector);

/**
 * The topmost visible item at a point (scene units) that takes pointer
 * input, or the deepest one there if none does; nullptr off the window.
 */
[[nodiscard]] QQuickItem* hitAt(QQuickWindow* window, QPointF point);

/**
 * {type, objectName, key, name, text, x, y, w, h}, the empty strings left
 * out, the rectangle in scene units.
 */
[[nodiscard]] QJsonObject describe(const QQuickItem* item);

/**
 * {items: [describe() and depth], truncated}, at most kMaxItems, depth
 * first; {hidden: true} when the window isn't on screen.
 */
[[nodiscard]] QJsonObject treeOf(QQuickWindow* window);

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_SCENE_H
