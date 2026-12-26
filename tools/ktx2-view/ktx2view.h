// SPDX-License-Identifier: BSD-3-Clause
// owl-ktx2-view's picture: a KTX2 file on the screen, one level and one
// channel of it at a time.
#ifndef KTX2VIEW_H
#define KTX2VIEW_H

#include <qqmlregistration.h>

#include <QImage>
#include <QList>
#include <QPointF>
#include <QQuickItem>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "owl/async/worker.h"

/**
 * The files given to it, one shown at a time (the user, 2026-12-26: "cria um
 * executavel que mostra o ktx2 em uma janela qml", "Da stl mesmo"). They are
 * read by owl::texture on a thread of their own, down to plain pixels: any
 * GPU shows them, whatever it samples. Enlarged, each texel is a square: what
 * the compression did to them can be seen.
 */
class Ktx2View : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  /** The files' paths, and which of them shows. */
  Q_PROPERTY(
      QStringList files READ files WRITE setFiles NOTIFY filesChanged FINAL)
  Q_PROPERTY(
      int current READ current WRITE setCurrent NOTIFY currentChanged FINAL)
  /** The file's name, and what it holds; or why it can't be shown. */
  Q_PROPERTY(QString name READ name NOTIFY currentChanged FINAL)
  Q_PROPERTY(QString details READ details NOTIFY loaded FINAL)
  Q_PROPERTY(QString error READ error NOTIFY loaded FINAL)
  /** How many levels it has, and which shows: 0 is the largest. */
  Q_PROPERTY(int levels READ levels NOTIFY loaded FINAL)
  Q_PROPERTY(int level READ level WRITE setLevel NOTIFY levelChanged FINAL)
  Q_PROPERTY(QString levelSize READ levelSize NOTIFY levelChanged FINAL)
  /** The names of what can show, all of the colour or one channel of it. */
  Q_PROPERTY(QStringList channels READ channels CONSTANT FINAL)
  Q_PROPERTY(
      int channel READ channel WRITE setChannel NOTIFY channelChanged FINAL)

 public:
  explicit Ktx2View(QQuickItem* parent = nullptr);

  QStringList files() const { return files_; }
  void setFiles(const QStringList& files);
  int current() const { return current_; }
  /** Past the last comes the first, and before it the last. */
  void setCurrent(int current);
  QString name() const;
  QString details() const { return shown_.details; }
  QString error() const { return shown_.error; }
  int levels() const { return static_cast<int>(shown_.levels.size()); }
  int level() const { return level_; }
  void setLevel(int level);
  QString levelSize() const;
  static QStringList channels();
  int channel() const { return channel_; }
  void setChannel(int channel);

  /** Files dropped on the window, in the place of those there were. */
  Q_INVOKABLE void open(const QList<QUrl>& files);
  /** by times as large, at staying where it is. */
  Q_INVOKABLE void zoomBy(qreal by, QPointF at);
  Q_INVOKABLE void moveBy(qreal x, qreal y);
  /** The whole of it in the window. */
  Q_INVOKABLE void fit();

 signals:
  void filesChanged();
  void currentChanged();
  void loaded();
  void levelChanged();
  void channelChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& now, const QRectF& before) override;

 private:
  struct Loaded {
    QList<QImage> levels;
    QString details;
    QString error;
  };
  static Loaded load(const QString& path);
  void reload();
  /** The level, or the channel of it, as it is drawn. */
  void paintOver();
  /** Where the picture is, whole, in the item. */
  QRectF place() const;

  QStringList files_;
  int current_ = 0;
  Loaded shown_;
  int level_ = 0;
  int channel_ = 0;
  QImage picture_;
  bool stale_ = false; /**< The texture isn't picture_ yet. */
  qreal zoom_ = 1;     /**< Of what fits the window. */
  QPointF moved_;
  /** Last: it waits for the reading before the rest goes. */
  owl::async::Worker reader_;
};

#endif  // KTX2VIEW_H
