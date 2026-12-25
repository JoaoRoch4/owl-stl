// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Owl.Style

// An app's window in the library's looks: the ground's colour, and Material's
// own controls in the theme in use. The content covers the whole window, the
// system bars' room too (an ApplicationWindow keeps it clear by itself since
// Qt 6.9): each screen keeps its own (SafeArea).
ApplicationWindow {
    visible: true
    color: Theme.mainColor
    Material.theme: Colors.light ? Material.Light : Material.Dark
    Material.accent: Theme.highlightColor
    Material.foreground: Theme.secondaryColor
    topPadding: 0
    bottomPadding: 0
    leftPadding: 0
    rightPadding: 0
}
