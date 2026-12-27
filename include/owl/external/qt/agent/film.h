// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent's film: the window grabbed now (a shot) or every
// few hundred ms (a film), and the frames laid out in one picture.
#ifndef OWL_EXTERNAL_QT_AGENT_FILM_H
#define OWL_EXTERNAL_QT_AGENT_FILM_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QImage>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>
#include <QtGlobal>

namespace owl::external::qt::agent {

inline constexpr int kFilmFramesMin = 2;
inline constexpr int kFilmFramesMax = 16;
/** A film's frames when none are asked for. */
inline constexpr int kFilmFrames = 9;
inline constexpr int kEveryMinMs = 200;
inline constexpr int kEveryMaxMs = 2000;
/** The time between a film's frames when none is asked for. */
inline constexpr int kEveryMs = 400;

/** A grabbed frame, and when, in ms since the first. */
struct Frame {
  QImage image;
  qint64 atMs = 0;
};

/**
 * Grabs the window on the GUI thread: now, then every everyMs, never waiting
 * in between. Each image is scaled to the window's logical size.
 */
class Camera : public QObject {
  Q_OBJECT

 public:
  explicit Camera(QQuickWindow* window, QObject* parent = nullptr);

  /**
   * Starts frames grabs, every everyMs (take(1, 0) is a shot); false while
   * one runs, or with no window. A window that hides ends it with what it
   * has. Ends in taken().
   */
  bool take(int frames, int everyMs);

 signals:
  void taken(QList<owl::external::qt::agent::Frame> frames);

 private:
  void grab();
  void finish();

  QPointer<QQuickWindow> window_;
  QList<Frame> frames_;
  int wanted_ = 0;
  bool running_ = false;
  QElapsedTimer clock_;
  QTimer timer_;
};

/**
 * The frames in rows of at most 4, in order, each with its "+N.N s" since
 * the first drawn under it. Any thread.
 */
[[nodiscard]] QImage composeFilm(const QList<Frame>& frames);

/** The image as PNG. */
[[nodiscard]] QByteArray png(const QImage& image);

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_FILM_H
