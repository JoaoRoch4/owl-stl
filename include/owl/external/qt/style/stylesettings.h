// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_EXTERNAL_QT_STYLE_STYLESETTINGS_H
#define OWL_EXTERNAL_QT_STYLE_STYLESETTINGS_H

#include <qqmlregistration.h>

#include <QObject>

class QJSEngine;
class QQmlEngine;

namespace owl::external::qt::style {

/**
 * What the user chooses of the looks: the theme and the glass. Colors, the
 * windows, the texts and the lamp follow it as it changes. It keeps nothing
 * on disk: the app does, as it likes, writing the values here as it starts
 * and saving them as changed() says (the OwlView's Preferences did both until
 * this library, 2026-12-25).
 *
 * One for the whole app, on the GUI thread.
 */
class StyleSettings : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(Theme theme READ theme WRITE setTheme NOTIFY themeChanged FINAL)
  /** The windows as frosted glass, and what is behind them blurred. */
  Q_PROPERTY(bool glass READ glass WRITE setGlass NOTIFY glassChanged FINAL)
  Q_PROPERTY(bool glassBlur READ glassBlur WRITE setGlassBlur NOTIFY
                 glassBlurChanged FINAL)
  /** The lamp's light on the glass: its light, its sheen, its lit edges. */
  Q_PROPERTY(bool glassLight READ glassLight WRITE setGlassLight NOTIFY
                 glassLightChanged FINAL)
  /**
   * How much of what is behind shows through every glass panel, from 0 to
   * kMaxTransparency, in steps of 0.05.
   */
  Q_PROPERTY(double glassTransparency READ glassTransparency WRITE
                 setGlassTransparency NOTIFY glassTransparencyChanged FINAL)
  /** A bar at the right of the long lists (ListScrollBar). */
  Q_PROPERTY(bool scrollBar READ scrollBar WRITE setScrollBar NOTIFY
                 scrollBarChanged FINAL)

 public:
  /** The numbers are saved. */
  enum Theme {
    Dark,
    Light,
    System,
    /** The dark one with neon where the light is. */
    ViceCity,
    /**
     * The dark one with no colour: black, white and greys. Errors and
     * warnings keep theirs.
     */
    Monochrome,
  };
  Q_ENUM(Theme)

  /** Past it a panel's text is hard to read. */
  static constexpr double kMaxTransparency = 0.8;

  static StyleSettings* instance();
  /** The same one for every QML engine, and never the engine's to delete. */
  static StyleSettings* create(QQmlEngine* qml, QJSEngine* js);

  Theme theme() const { return theme_; }
  /** A number that names no theme changes nothing. */
  void setTheme(Theme theme);
  bool glass() const { return glass_; }
  void setGlass(bool glass);
  bool glassBlur() const { return glass_blur_; }
  void setGlassBlur(bool blur);
  bool glassLight() const { return glass_light_; }
  void setGlassLight(bool light);
  double glassTransparency() const { return glass_transparency_; }
  void setGlassTransparency(double transparency);
  bool scrollBar() const { return scroll_bar_; }
  void setScrollBar(bool shows);

 signals:
  void themeChanged();
  void glassChanged();
  void glassBlurChanged();
  void glassLightChanged();
  void glassTransparencyChanged();
  void scrollBarChanged();
  /** Any of them: time to save. After its own signal. */
  void changed();

 private:
  StyleSettings() = default;

  Theme theme_ = Dark;
  bool glass_ = true;
  bool glass_blur_ = true;
  bool glass_light_ = true;
  bool scroll_bar_ = false;
  double glass_transparency_ = 0.2;
};

}  // namespace owl::external::qt::style

#endif  // OWL_EXTERNAL_QT_STYLE_STYLESETTINGS_H
