// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Owl.Controls
import Owl.Style

// Settings → Appearance (the user's request, 2026-11-20): the Vulkanic
// Ashes glass on the rail, Home's top line and the drawers, and the blur of
// what is behind it (GlassSurface). The blur costs the GPU a pass a frame,
// so it has a switch of its own; with the glass off it is off and out of
// reach, its own choice kept for when the glass comes back. How much shows
// through the glass is a slider, the same for every panel (2026-11-23).
ColumnLayout {
    id: root

    // Off in an app that has none: a blur behind its panels, long lists.
    property bool offersBlur: true
    property bool offersScrollBar: true

    spacing: 2

    // One of the themes, chosen with a tap; the one in use filled.
    component ThemeChoice: AbstractButton {
        id: choice

        property int theme: StyleSettings.Dark
        readonly property bool chosen: StyleSettings.theme === choice.theme

        Layout.fillWidth: true
        implicitHeight: 40
        Accessible.role: Accessible.RadioButton
        Accessible.name: choice.text
        Accessible.checked: choice.chosen
        onClicked: StyleSettings.theme = choice.theme

        background: Rectangle {
            radius: 6
            color: choice.chosen ? Colors.activeColor
                 : choice.down ? Colors.pressedColor : "transparent"
            border.width: 1
            // ash-500: the palette's hairlines and borders.
            border.color: choice.chosen ? Colors.activeColor : Colors.ash500
        }

        contentItem: Label {
            text: choice.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: SmallText.color
            font: SmallText.font
            elide: Text.ElideRight
        }
    }

    // The theme (Colors): the dark half, the light one, the dark one in neon
    // or in greys, or the system's (the user's requests of 2026-11-23, "cria
    // um modo claro", and 2026-12-23).
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.bottomMargin: 8
        spacing: 8

        Label {
            text: qsTr("Theme")
            color: BodyText.color
            font: BodyText.font
        }

        // Two a row on the phone upright, the last alone; all in one row where
        // they fit.
        GridLayout {
            id: themes

            Layout.fillWidth: true
            columns: root.width >= 560 ? 5 : 2
            uniformCellWidths: true
            columnSpacing: 6
            rowSpacing: 6

            ThemeChoice {
                objectName: "themeDark"
                theme: StyleSettings.Dark
                text: qsTr("Dark")
            }

            ThemeChoice {
                objectName: "themeLight"
                theme: StyleSettings.Light
                text: qsTr("Light")
            }

            // The dark one in neon (the user, 2026-12-23: "Deixa como um
            // tema").
            ThemeChoice {
                objectName: "themeViceCity"
                theme: StyleSettings.ViceCity
                text: qsTr("Vice City")
            }

            // No colour at all (the user, 2026-12-23: "tambem um tema
            // monocromatico preto e branco e cinza").
            ThemeChoice {
                objectName: "themeMonochrome"
                theme: StyleSettings.Monochrome
                text: qsTr("Monochrome")
            }

            ThemeChoice {
                objectName: "themeSystem"
                Layout.columnSpan: themes.columns === 2 ? 2 : 1
                theme: StyleSettings.System
                text: qsTr("As the system")
            }
        }
    }

    // AutorTodo: "scrollbar opcional".
    SettingsToggle {
        objectName: "scrollBarToggle"
        visible: root.offersScrollBar
        Layout.fillWidth: true
        label: qsTr("Scroll bar")
        subtitle: qsTr("A bar at the right of the lists, to drag them far at once.")
        on: StyleSettings.scrollBar
        onFlipped: StyleSettings.scrollBar = !StyleSettings.scrollBar
    }

    SettingsToggle {
        objectName: "glassToggle"
        Layout.fillWidth: true
        label: qsTr("Glass panels")
        subtitle: qsTr("The windows and the bars look like frosted glass.")
        on: StyleSettings.glass
        onFlipped: StyleSettings.glass = !StyleSettings.glass
    }

    SettingsToggle {
        objectName: "blurToggle"
        visible: root.offersBlur
        Layout.fillWidth: true
        enabled: StyleSettings.glass
        opacity: StyleSettings.glass ? 1 : 0.38
        label: qsTr("Blur behind the glass")
        subtitle: qsTr("What is under a panel shows blurred. Uses more battery.")
        on: StyleSettings.glass && StyleSettings.glassBlur
        onFlipped: StyleSettings.glassBlur = !StyleSettings.glassBlur
    }

    // The lamp's light on the glass (the user, 2026-12-20: "Cria um toggle
    // para desligar esse efeito de iluminação também").
    SettingsToggle {
        objectName: "lightToggle"
        Layout.fillWidth: true
        enabled: StyleSettings.glass
        opacity: StyleSettings.glass ? 1 : 0.38
        label: qsTr("Light on the glass")
        subtitle: qsTr("The lamp's light, the sheen and the lit edges on every panel.")
        on: StyleSettings.glass && StyleSettings.glassLight
        onFlipped: StyleSettings.glassLight = !StyleSettings.glassLight
    }

    // How much of what is behind shows through every glass panel.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.topMargin: 6
        enabled: StyleSettings.glass
        opacity: StyleSettings.glass ? 1 : 0.38
        spacing: 2

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Glass transparency")
                color: BodyText.color
                font: BodyText.font
            }

            Label {
                text: qsTr("%1 %").arg(Math.round(slider.value * 100))
                color: DetailText.color
                font: DetailText.font
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("How much of what is behind shows through the panels, the same for all of them.")
            color: CaptionText.color
            font: CaptionText.font
            lineHeight: 1.35
            wrapMode: Text.Wrap
        }

        CustomSlider {
            id: slider

            objectName: "glassSlider"
            overVideo: false
            Layout.fillWidth: true
            from: 0
            to: 0.8
            stepSize: 0.05
            snapMode: Slider.SnapAlways
            value: StyleSettings.glassTransparency
            onMoved: StyleSettings.glassTransparency = slider.value
        }
    }
}
