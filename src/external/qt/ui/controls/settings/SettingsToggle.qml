// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Owl.Controls
import Owl.Style
import QtQuick.Controls.Material
import QtQuick.Layouts

// A settings row with a switch: its label, an optional line under
// it, and the 36 × 20 switch, which slides in 0.15 s. A tap anywhere on the
// row flips it (the owner sets what on follows).
AbstractButton {
    id: control

    property string label
    property string subtitle
    property bool on: false

    signal flipped()

    implicitHeight: Math.max(48, texts.implicitHeight + 8)
    leftPadding: 4
    rightPadding: 4
    Accessible.role: Accessible.CheckBox
    Accessible.name: control.label
    Accessible.checked: control.on
    onClicked: {
        const before = control.on
        control.flipped()
        // The owner may not have flipped it (a permission asked first).
        if (control.on !== before)
            Cues.happened(control.on ? Cues.SwitchOn : Cues.SwitchOff)
    }

    background: Rectangle {
        radius: 6
        color: control.down ? Theme.currentLineColor : "transparent"
    }

    contentItem: RowLayout {
        spacing: 12

        ColumnLayout {
            id: texts

            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: control.label
                color: BodyText.color
                font: BodyText.font
                wrapMode: Text.Wrap
            }

            Label {
                Layout.fillWidth: true
                visible: control.subtitle !== ""
                text: control.subtitle
                color: CaptionText.color
                font: CaptionText.font
                lineHeight: 1.35
                wrapMode: Text.Wrap
            }
        }

        Item {
            Layout.preferredWidth: 36
            Layout.preferredHeight: 20

            Rectangle {
                x: 2
                y: 3
                width: parent.width - 4
                height: 14
                radius: 7
                color: control.on ? Theme.highlightColor
                                  : Theme.ash500
            }

            Rectangle {
                x: control.on ? 16 : 0
                width: 20
                height: 20
                radius: 10
                // ash-800 on or off (the canvas's knob, in both themes; #e0e0e0
                // vanished on the light ground); the track tells which.
                color: Theme.highlightColor
                border.width: 1
                border.color: Theme.ash500

                Behavior on x {
                    NumberAnimation {
                        id: knobSlide

                        readonly property IconAnim anim: IconAnim {}

                        duration: knobSlide.anim.duration
                    }
                }
            }
        }
    }
}
