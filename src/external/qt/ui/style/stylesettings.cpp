// SPDX-License-Identifier: BSD-3-Clause

#include "owl/external/qt/style/stylesettings.h"

#include <QJSEngine>
#include <QMetaEnum>
#include <algorithm>
#include <cmath>

namespace owl::external::qt::style {

StyleSettings* StyleSettings::instance() {
  static StyleSettings settings;
  return &settings;
}

StyleSettings* StyleSettings::create(QQmlEngine* /*qml*/, QJSEngine* /*js*/) {
  QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
  return instance();
}

void StyleSettings::setTheme(Theme theme) {
  if (theme == theme_ ||
      QMetaEnum::fromType<Theme>().valueToKey(theme) == nullptr) {
    return;
  }
  theme_ = theme;
  emit themeChanged();
  emit changed();
}

void StyleSettings::setGlass(bool glass) {
  if (glass == glass_) return;
  glass_ = glass;
  emit glassChanged();
  emit changed();
}

void StyleSettings::setGlassBlur(bool blur) {
  if (blur == glass_blur_) return;
  glass_blur_ = blur;
  emit glassBlurChanged();
  emit changed();
}

void StyleSettings::setGlassLight(bool light) {
  if (light == glass_light_) return;
  glass_light_ = light;
  emit glassLightChanged();
  emit changed();
}

void StyleSettings::setGlassTransparency(double transparency) {
  const double step =
      std::round(std::clamp(transparency, 0.0, kMaxTransparency) * 20) / 20;
  if (step == glass_transparency_) return;
  glass_transparency_ = step;
  emit glassTransparencyChanged();
  emit changed();
}

void StyleSettings::setScrollBar(bool shows) {
  if (shows == scroll_bar_) return;
  scroll_bar_ = shows;
  emit scrollBarChanged();
  emit changed();
}

}  // namespace owl::external::qt::style

#include "moc_stylesettings.cpp"  // IWYU pragma: keep
