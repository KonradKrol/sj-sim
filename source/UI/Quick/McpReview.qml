import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    implicitWidth: Math.max(680,Theme.dp(880))
    implicitHeight: Math.min(Theme.dp(710), Theme.dp(236) + Math.max(56,Theme.dp(68))*changes.length)
    color: Theme.surface
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: reviewTitle
                font.family: Theme.displayFamily
                font.pointSize: Theme.heading
                font.weight: Theme.displayWeight
                color: Theme.ink
                wrapMode: Text.WordWrap
            }
            Text {
                text: qsTr("Liczba zmian · %1").arg(changes.length)
                color: Theme.muted
                font.pointSize: Theme.body
                font.family: Theme.bodyFamily
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 16
            spacing: 10
            Repeater {
                model: [firstColumn,qsTr("Teraz"),qsTr("Po zmianie")]
                Text {
                    Layout.preferredWidth: index===0 && !calendarChanges ? 48 : 1
                    Layout.fillWidth: index!==0 || calendarChanges
                    text: modelData
                    color: Theme.muted
                    font.pointSize: Theme.body
                    font.family: Theme.bodyFamily
                    font.bold: true
                }
            }
        }
        ListView {
            id: rows
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: changes
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: row
                width: rows.width
                height: cells.implicitHeight+24
                color: index%2 ? Theme.surface : Theme.background
                readonly property var values: [modelData.label,modelData.before,modelData.after]
                RowLayout {
                    id: cells
                    x: 10; y: 12
                    width: parent.width-26
                    spacing: 10
                    Repeater {
                        model: row.values
                        Text {
                            Layout.preferredWidth: index===0 && !calendarChanges ? 48 : 1
                            Layout.fillWidth: index!==0 || calendarChanges
                            text: modelData
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            color: index===1 ? Theme.muted : index===2 ? Theme.success : Theme.ink
                            font.family: Theme.bodyFamily
                            font.pointSize: Theme.body
                            font.bold: index===2
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10
            SButton { text: qsTr("Odrzuć"); focus: true; onClicked: mcpDialog.reject() }
            SButton { text: qsTr("Zastosuj"); primary: true; onClicked: mcpDialog.accept() }
        }
    }
}
