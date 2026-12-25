// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Owl.Style

// A dialog's text field: 56 dp, a 2 dp grey outline 4 dp
// round, 16 dp text.
TextField {
    id: root

    implicitHeight: 56
    leftPadding: 14
    rightPadding: 14
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    color: NameText.color
    placeholderTextColor: Theme.secondaryTextColor
    font: NameText.font

    background: Rectangle {
        color: "transparent"
        radius: 4
        border.width: 2
        border.color: Theme.highlightColor
    }
}
