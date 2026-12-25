// SPDX-License-Identifier: BSD-3-Clause

#include "owl/external/qt/controls/tabs.h"

#include <QCoreApplication>
#include <QEvent>

namespace owl::external::qt::controls {

Tabs::Tabs(QObject* parent) : QObject(parent) {
  // A language switch: the titles again (eventFilter).
  if (QCoreApplication* app = QCoreApplication::instance()) {
    app->installEventFilter(this);
  }
}

Tabs::~Tabs() = default;

void Tabs::setCurrent(const QString& key) {
  if (key == current_ || indexOf(key) < 0) return;
  current_ = key;
  emit currentChanged();
  emit currentIndexChanged();
}

QString Tabs::first() const {
  return entries_.isEmpty() ? QString() : entries_.constFirst().key;
}

void Tabs::tap(const QString& key) {
  if (indexOf(key) < 0) return;
  if (key == current_) {
    emit reselected(key);
  } else {
    setCurrent(key);
  }
}

void Tabs::refresh() {
  const int index = currentIndex();
  entries_ = entriesNow();
  emit entriesChanged();
  if (indexOf(current_) < 0 && whenMissing() == Missing::First) {
    current_ = first();
    emit currentChanged();
    emit currentIndexChanged();
  } else if (currentIndex() != index) {
    emit currentIndexChanged();
  }
}

void Tabs::adopt(const QString& key) {
  if (key == current_) return;
  current_ = key;
  emit currentChanged();
  emit currentIndexChanged();
}

bool Tabs::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::LanguageChange) refresh();
  return QObject::eventFilter(watched, event);
}

int Tabs::indexOf(const QString& key) const {
  for (qsizetype i = 0; i < entries_.size(); ++i) {
    if (entries_.at(i).key == key) return static_cast<int>(i);
  }
  return -1;
}

}  // namespace owl::external::qt::controls

#include "moc_tabs.cpp"  // IWYU pragma: keep
