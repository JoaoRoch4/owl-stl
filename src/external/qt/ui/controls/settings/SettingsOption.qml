// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Owl.Style

// One option of a choice: a radio row of 40 dp, an 18 dp ring
// with an 8 dp dot while it is the chosen one. In the settings
// (SettingsChoice), in a combo's list (SmoothCombo) and in the player's speed
// menu, so all look the same (the user, 2026-12-23: "seguindo a estética do app e configs").
AbstractButton {
    id: option

    property bool chosen: false
    // The keyboard is on it (a combo's list).
    property bool highlighted: false

    implicitWidth: row.implicitWidth + option.leftPadding + option.rightPadding
    implicitHeight: 40
    leftPadding: 4
    rightPadding: 4
    Accessible.role: Accessible.RadioButton
    Accessible.name: option.text
    Accessible.checked: option.chosen

    background: Rectangle {
        radius: 6
        color: option.down || option.highlighted ? Theme.currentLineColor : "transparent"
    }

    contentItem: RowLayout {
        id: row

        spacing: 12

        Rectangle {
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            radius: 9
            color: "transparent"
            border.width: 2
            border.color: option.chosen ? Theme.highlightColor
                                        : Theme.secondaryTextColor

            Rectangle {
                anchors.centerIn: parent
                width: 8
                height: 8
                radius: 4
                color: Theme.highlightColor
                visible: option.chosen
            }
        }

        Label {
            Layout.fillWidth: true
            text: option.text
            color: option.chosen ? SmallText.color : SmallText.dimColor
            font: SmallText.font
            elide: Text.ElideRight
        }
    }
}
