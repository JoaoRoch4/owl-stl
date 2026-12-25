// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Owl.Controls
import Owl.Style

// The sections of an InfoDialog, or of a page of a TabWindow: a title that
// closes and opens its rows, with the first value to peek at while closed.
// It keeps nothing: what is flipped is its owner's.
Column {
    id: root

    required property list<infoSection> sections
    property list<int> flipped
    // The rows' room from the sides.
    property real sidePadding: 20

    signal flip(section: int)
    signal tapped(row: infoRow)
    signal held(row: infoRow)

    Repeater {
        model: root.sections

        Column {
            id: block

            required property infoSection modelData
            required property int index
            readonly property bool open: block.modelData.folded === root.flipped.includes(block.index)

            width: root.width

            Rectangle {
                width: block.width
                height: 1
                color: Theme.currentLineColor
            }

            AbstractButton {
                id: head

                objectName: "infoSection-" + block.index
                width: block.width
                implicitHeight: 44
                leftPadding: root.sidePadding
                rightPadding: Math.max(0, root.sidePadding - 8)
                Accessible.name: block.modelData.title
                onClicked: root.flip(block.index)

                background: Rectangle {
                    color: head.down ? Theme.currentLineColor : "transparent"
                }

                contentItem: RowLayout {
                    spacing: 8

                    SectionLabel {
                        text: block.modelData.title
                    }

                    Label {
                        Layout.fillWidth: true
                        text: block.open || block.modelData.rows.length === 0
                              ? "" : block.modelData.rows[0].value
                        color: DetailText.color
                        font: DetailText.font
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignRight
                    }

                    Icon {
                        size: 20
                        source: "../icons/chevron-down.svg"
                        tint: Theme.dimTextColor
                        rotation: block.open ? chevronTurn.anim.turn : 0

                        Behavior on rotation {
                            NumberAnimation {
                                id: chevronTurn

                                readonly property IconAnim anim: IconAnim {}

                                duration: chevronTurn.anim.duration
                            }
                        }
                    }
                }
            }

            Repeater {
                // Made when the section opens.
                model: block.open ? block.modelData.rows : []

                AbstractButton {
                    id: line

                    required property infoRow modelData
                    required property int index

                    objectName: "infoRow-" + block.index + "-" + line.index
                    width: block.width
                    implicitHeight: Math.max(44, implicitContentHeight + topPadding + bottomPadding)
                    leftPadding: root.sidePadding
                    rightPadding: root.sidePadding
                    topPadding: 11
                    bottomPadding: 11
                    Accessible.name: line.modelData.label
                    onClicked: root.tapped(line.modelData)
                    onPressAndHold: root.held(line.modelData)

                    background: Rectangle {
                        color: line.down ? Theme.currentLineColor : "transparent"
                    }

                    contentItem: RowLayout {
                        spacing: 12

                        Label {
                            Layout.preferredWidth: line.availableWidth * 0.36
                            Layout.alignment: Qt.AlignBaseline
                            text: line.modelData.label
                            color: DetailText.color
                            font: DetailText.font
                            wrapMode: Text.Wrap
                        }

                        Label {
                            objectName: "infoValue-" + block.index + "-" + line.index
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignBaseline
                            text: line.modelData.value
                            color: BodyText.color
                            font: BodyText.font
                            // A path too long for a line breaks anywhere.
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }
    }
}
