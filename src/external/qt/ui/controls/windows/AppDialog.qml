// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Owl.Controls
import Owl.Style

// The app's dialogs: a #1b1b21 card, 16 dp round with a
// shadow, centered, at most 460 dp and the window less 32, over a white
// scrim (the design's). What goes in it is the dialog's own: put a
// ColumnLayout (spacing 12) as wide as the card.
//
// Every dialog is a DrawModal (C++; the user, 2026-12-22: "ela vai ser a
// base para todos os modais do programa"): while it shows, nothing behind
// takes a touch.
Popup {
    id: root

    // What kind of modal it is: a DrawDialog, or a kind of the app's own.
    property DrawModal draw: DrawDialog {}
    // What the glass blurs: the window's content, not the overlay the dialog
    // is in. null: no blur, for one over something drawn anew each frame (a
    // video, a 3D scene), which would be drawn twice.
    property Item backdrop: ApplicationWindow.contentItem
    // Up from open() to the end of the closing.
    onVisibleChanged: root.draw.open = root.visible

    anchors.centerIn: Overlay.overlay
    width: Math.min(460, (Overlay.overlay ? Overlay.overlay.width : 460) - 32)
    padding: 20
    modal: root.draw.modal
    // Android's Back closes it (it has the focus), not what lies under it.
    focus: true

    // Dark behind a dialog, never light (dialogScrimColor).
    Overlay.modal: Rectangle {
        color: Theme.dialogScrimColor
    }

    background: GlassSurface {
        draw: root.draw
        still: root.opened
        backdrop: root.backdrop
    }
}
