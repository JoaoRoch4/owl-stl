// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/film.h"

namespace owl::external::qt::agent {

Camera::Camera(QQuickWindow* window, QObject* parent)
    : QObject(parent), window_(window) {}

bool Camera::take(int /*frames*/, int /*everyMs*/) { return false; }

void Camera::grab() {}

void Camera::finish() {}

QImage composeFilm(const QList<Frame>& /*frames*/) { return {}; }

QByteArray png(const QImage& /*image*/) { return {}; }

}  // namespace owl::external::qt::agent
