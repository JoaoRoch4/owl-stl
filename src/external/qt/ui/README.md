# Owl.Style and Owl.Controls

The looks and the generic windows and controls of the
[OwlView](https://github.com/JoaoRoch4/OwlView), as two QML modules for any Qt
Quick app: the player, [Owl 3D](https://github.com/JoaoRoch4/owl3d), a
terminal, an IDE. Nothing here knows about media, files or an app's settings.

| Module | CMake | What it is |
|---|---|---|
| `Owl.Style` | `owl::qt-style` | How things look and move: colours and themes, texts, the glass and its light, shadows, durations. No visible item. |
| `Owl.Controls` | `owl::qt-controls` | What draws it: windows, dialogs, menus, tabs, buttons, settings rows. |

Qt 6.9 or newer (`SafeArea`, `RectangularShadow`); built and tried with 6.12.1.

## In an app

The modules compile with the app, from this repository's source, because moc and
the QML compiler must be the app's own Qt:

```cmake
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Svg
    ShaderTools LinguistTools)
qt_standard_project_setup(REQUIRES 6.12)

set(OWL_QT ON CACHE BOOL "" FORCE)
set(OWL_QT_UI ON CACHE BOOL "" FORCE)
include(FetchContent)
FetchContent_Declare(owlstl
    GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
    GIT_TAG <commit>
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(owlstl)

qt_add_executable(app main.cpp)
qt_add_qml_module(app URI App QML_FILES Main.qml
    DEPENDENCIES TARGET owl-qt-controls TARGET owl-qt-style)
owl_link_ui(app)   # both modules and their plugins
```

```qml
import QtQuick
import Owl.Controls
import Owl.Style

AppWindow {
    title: "App"

    BackScope {
        anchors.fill: parent
        canGoBack: settings.visible
        onGoBack: settings.visible = false

        CircleButton {
            source: Qt.resolvedUrl("icons/settings.svg")
            onClicked: settings.visible = true
        }

        TabWindow {
            id: settings

            anchors.fill: parent
            visible: false
            title: qsTr("Settings")
            tabs: AppTabs { id: tabs }   // the app's Tabs, in C++
            onBackTapped: settings.visible = false

            AppearanceSettings {
                width: parent.width
                visible: tabs.current === "appearance"
            }
        }
    }
}
```

In `main()`, before the engine:

- `QQuickStyle::setStyle("Material")`: the controls are Material's, restyled.
- The library's words: `translator.load(QLocale(), "owlui", "_", ":/i18n")`
  (English, and Brazilian Portuguese in `controls/i18n/`).

[Owl 3D](https://github.com/JoaoRoch4/owl3d) is a small whole app made of this.

## What an app gives it

- **Its choices.** `StyleSettings::instance()` holds the theme and the glass, and
  starts at the defaults each run. The app sets what it had saved, and saves
  again on `changed()`, off the GUI thread (Owl 3D's `KeptLooks`).
- **Its tabs.** Derive from `Tabs` in C++ and answer `entriesNow()`; `TabWindow`,
  `TextTabs` and `IconTabs` show them.
- **Its information.** Derive from `Info` and answer `gather()`; `InfoDialog` and
  `InfoSections` show the sections. One that reads files returns true from
  `gathersOffThread()`, and `gather()` then runs on a worker thread.
- **Its icons.** Any SVG painted white; `Icon`, `HeaderButton` and `CircleButton`
  paint it in the theme's ink.
- **Its sounds and its vibration.** `Cues::told` says when a switch was turned;
  what plays then is the app's.

## Glass over a scene

`GlassSurface` blurs its `backdrop`, an item it draws a second time, into a
texture. Over something drawn anew each frame (a video, a `QSGRenderNode`), leave
`TabWindow.backdrop`, `AppDialog.backdrop`, `SmoothCombo.backdrop` and
`SettingsCombo.backdrop` null: the glass stays, without the
blur.

## What is in Owl.Controls

| Folder | Types |
|---|---|
| `windows/` | `AppWindow`, `AppDialog`, `ConfirmDialog`, `InfoDialog`, `InfoSections`, `TabWindow`, `Toast`, `BackScope` |
| `widgets/` | `CircleButton`, `HeaderButton`, `DialogButton`, `Icon`, `ShadowedIcon`, `DrawnText`, `TextTabs`, `IconTabs`, `CustomSlider`, `OutlinedField`, `SearchBox`, `SmoothMenu`, `SmoothCombo`, `SlidingPanel`, `EdgeDrag`, `ListScrollBar`, `ScrollEnds`, `ScrollTop`, `TopRest` |
| `settings/` | `SettingsToggle`, `SettingsChoice`, `SettingsCombo`, `SettingsOption`, `SectionLabel`, `AppearanceSettings` |
| `look/` | `GlassSurface`, `GroundLight`, `EdgeGlow`, `EasedShade`, `BarShadow`, `ShadowCast` |
| C++ | `Tabs`, `Info`, `Clipboard`, `Haptics`, `Keyboard`, `HitTest`, `Cues` |

## Adding to it

- Only what a second app would use, and nothing that names an app's own type.
- C++ decides, QML shows: a number that is a choice (a size, a duration, how much
  glass) goes to `Owl.Style`.
- A file that uses a type of another folder imports `Owl.Controls` itself; there
  is no `qmldir` per folder, and `owl-qt-controls_qmllint` says when it is missing.
- New words: `ninja update_translations`, then translate
  `controls/i18n/owlui_pt_BR.ts`.
- Check: `ninja owl-qt-style_qmllint owl-qt-controls_qmllint`. The one note that
  may stay is "can be shadowed".

Icons from [SVG Repo](https://www.svgrepo.com): Phosphor Duotone, MIT (`NOTICE`).
