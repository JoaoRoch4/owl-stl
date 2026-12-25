// SPDX-License-Identifier: BSD-3-Clause

import QtQuick.Controls.Material
import Owl.Style

// The bar at a long list's right edge, to drag it far at once: only when
// Settings → Appearance asks for it (AutorTodo: "scrollbar opcional").
ScrollBar {
    objectName: "listScrollBar"
    policy: StyleSettings.scrollBar ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
    interactive: true
    minimumSize: 0.08
}
