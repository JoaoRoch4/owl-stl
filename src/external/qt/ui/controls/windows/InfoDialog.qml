// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Owl.Controls
import Owl.Style

// Titled sections of rows, already worded (Info, C++, or a list of an app's
// own): a header with a copy of it all, then the sections, each closing with
// a tap on its title. A tap on a row copies it; so does a hold, unless the
// row holds something of its own (InfoRow::holds), which held() says. The
// OwlView's info window without what is a media file's.
AppDialog {
    id: root

    property string heading: qsTr("Info")
    property list<infoSection> sections
    // Still being gathered: nothing is missing yet.
    property bool gathering: false
    // The sections opened or closed against how they start (folded).
    property list<int> flipped

    // A row with something of its own, held.
    signal held(row: infoRow)

    function flip(section: int): void {
        const at = root.flipped.indexOf(section)
        if (at >= 0)
            root.flipped.splice(at, 1)
        else
            root.flipped.push(section)
    }

    function copy(text: string, what: string): void {
        Clipboard.setText(text)
        toast.show(qsTr("Copied: %1").arg(what))
    }

    function hold(row: infoRow): void {
        if (!row.holds) {
            root.copy(row.value, row.label)
            return
        }
        Haptics.longPress()
        root.held(row)
    }

    // Every section as text: its title, then a line a row.
    function text(): string {
        let all = ""
        for (let i = 0; i < root.sections.length; ++i) {
            const section = root.sections[i]
            all += (i > 0 ? "\n" : "") + section.title + "\n"
            for (let j = 0; j < section.rows.length; ++j)
                all += section.rows[j].label + ": " + section.rows[j].value + "\n"
        }
        return all
    }

    // The rows reach the card's sides, so their tap shows edge to edge.
    padding: 0
    contentHeight: body.implicitHeight
    // As tall as it needs, at most the window less a margin: it scrolls.
    height: Math.min(root.implicitHeight,
                     (root.Overlay.overlay ? root.Overlay.overlay.height : root.implicitHeight) - 64)

    ColumnLayout {
        id: body

        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 20
            Layout.rightMargin: 4
            spacing: 0

            Label {
                Layout.fillWidth: true
                objectName: "infoHeading"
                text: root.heading
                color: HeadingText.color
                font: HeadingText.font
                elide: Text.ElideRight
            }

            CircleButton {
                objectName: "infoCopyAll"
                source: "../icons/copy.svg"
                iconSize: 20
                enabled: root.sections.length > 0
                opacity: enabled ? 1 : 0.45
                Accessible.name: qsTr("Copy all")
                onClicked: {
                    Clipboard.setText(root.text())
                    toast.show(qsTr("Copied"))
                }
            }

            CircleButton {
                objectName: "infoClose"
                source: "../icons/x.svg"
                iconSize: 20
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }

        Flickable {
            id: flick

            objectName: "infoScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: content.implicitHeight
            contentHeight: content.implicitHeight
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.DragAndOvershootBounds
            flickDeceleration: Theme.flickDeceleration
            maximumFlickVelocity: Theme.flickVelocity
            clip: true
            ScrollIndicator.vertical: ScrollIndicator {}

            Column {
                id: content

                width: flick.width
                bottomPadding: 12

                BusyIndicator {
                    objectName: "infoBusy"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: root.gathering && root.sections.length === 0
                    running: visible
                }

                Label {
                    objectName: "infoEmpty"
                    x: 20
                    width: content.width - 40
                    visible: !root.gathering && root.sections.length === 0
                    text: qsTr("Nothing to show")
                    color: HintText.color
                    font: HintText.font
                    wrapMode: Text.Wrap
                }

                InfoSections {
                    width: content.width
                    sections: root.sections
                    flipped: root.flipped
                    onFlip: (section) => root.flip(section)
                    onTapped: (row) => root.copy(row.value, row.label)
                    onHeld: (row) => root.hold(row)
                }
            }
        }
    }

    Toast {
        id: toast

        objectName: "infoToast"
    }
}
