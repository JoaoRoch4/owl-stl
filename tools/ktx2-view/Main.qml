// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Owl.Controls
import Owl.Style

// A KTX2 file in the library's own window: the picture, which the wheel, the
// fingers and the mouse move, and under it what the file holds, its levels
// and its channels. Files dropped on it take the place of those there were.
AppWindow {
    id: root

    required property list<string> files

    width: 900
    height: 900
    title: view.name !== "" ? view.name + " - KTX2" : "KTX2"

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        focus: true
        Keys.onLeftPressed: view.current -= 1
        Keys.onRightPressed: view.current += 1
        Keys.onUpPressed: view.level -= 1
        Keys.onDownPressed: view.level += 1

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Ktx2View {
                id: view

                objectName: "view"
                anchors.fill: parent
                files: root.files
                Accessible.role: Accessible.Graphic
                Accessible.name: view.name

                WheelHandler {
                    onWheel: function(event: WheelEvent) {
                        view.zoomBy(Math.pow(1.2, event.angleDelta.y / 120), point.position)
                    }
                }
                DragHandler {
                    target: null
                    onTranslationChanged: function(delta: vector2d) { view.moveBy(delta.x, delta.y) }
                }
                PinchHandler {
                    id: pinch

                    target: null
                    onScaleChanged: function(delta: real) { view.zoomBy(delta, pinch.centroid.position) }
                    onTranslationChanged: function(delta: vector2d) { view.moveBy(delta.x, delta.y) }
                }
                TapHandler {
                    onDoubleTapped: view.fit()
                }
            }

            DrawnText {
                objectName: "hint"
                anchors.centerIn: parent
                width: parent.width - 64
                visible: view.error !== "" || view.files.length === 0
                look: HintText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: view.error !== "" ? view.error : qsTr("Drop .ktx2 files here")
            }

            DropArea {
                anchors.fill: parent
                onDropped: function(drop: DragEvent) { view.open(drop.urls) }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            visible: view.files.length > 0
            spacing: 4

            DrawnText {
                objectName: "details"
                Layout.fillWidth: true
                visible: view.levels > 0
                look: BodyText
                wrapMode: Text.Wrap
                text: view.details
            }

            RowLayout {
                Layout.fillWidth: true
                visible: view.levels > 0
                spacing: 12

                DrawnText {
                    look: SmallText
                    text: qsTr("Level %1: %2").arg(view.level).arg(view.levelSize)
                }
                CustomSlider {
                    objectName: "level"
                    Layout.fillWidth: true
                    overVideo: false
                    enabled: view.levels > 1
                    to: view.levels - 1
                    stepSize: 1
                    snapMode: Slider.SnapAlways
                    value: view.level
                    Accessible.name: qsTr("Level")
                    onMoved: view.level = value
                }
            }

            // It wraps where the window is a phone's.
            Flow {
                Layout.fillWidth: true
                spacing: 4

                Repeater {
                    model: view.channels

                    DialogButton {
                        id: choice

                        required property string modelData
                        required property int index

                        objectName: "channel-" + choice.index
                        visible: view.levels > 0
                        kind: choice.index === view.channel ? "primary" : "text"
                        text: choice.modelData
                        onClicked: view.channel = choice.index
                    }
                }
                DialogButton {
                    objectName: "previous"
                    visible: view.files.length > 1
                    text: qsTr("Previous")
                    onClicked: view.current -= 1
                }
                DialogButton {
                    objectName: "next"
                    visible: view.files.length > 1
                    text: qsTr("Next")
                    onClicked: view.current += 1
                }
            }
        }
    }
}
