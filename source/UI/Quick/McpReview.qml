import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    implicitWidth: Math.max(680,Theme.dp(880))
    readonly property bool additionsOnly: changes.every(function(row){return row.add===true})
    implicitHeight: Math.min(Math.max(405,Theme.dp(660)), Theme.dp(190) + changes.reduce(function(h,row){
        return h + (row.add ? 60 + row.after.split("\n").length * Theme.body * 1.8 : Math.max(58,Theme.dp(68)))
    },0))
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
            visible: !additionsOnly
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
                property bool added: modelData.add===true
                height: (added ? addition.height : cells.height) + 22
                color: index%2 ? Theme.surface : Theme.background
                readonly property var values: [modelData.label,modelData.before,modelData.after]
                Column {
                    id: addition
                    x: 14; y: 11
                    visible: row.added
                    width: row.width - 34
                    spacing: 5
                    Text {
                        width: parent.width
                        text: row.added ? qsTr("Dodaj na pozycji %1").arg(modelData.position) : ""
                        color: Theme.success
                        font.family: Theme.bodyFamily
                        font.pointSize: Theme.caption
                        font.bold: true
                    }
                    Text {
                        width: parent.width
                        text: row.values[0]
                        color: Theme.ink
                        font.family: Theme.displayFamily
                        font.weight: Theme.displayWeight
                        font.pointSize: Theme.section
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                    Text {
                        width: parent.width
                        text: row.values[2]
                        color: Theme.muted
                        font.family: Theme.bodyFamily
                        font.pointSize: Theme.body
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                }
                Row {
                    id: cells
                    visible: !row.added
                    x: 10; y: 11
                    width: row.width-26
                    spacing: 10
                    Repeater {
                        model: row.values
                        Text {
                            width: calendarChanges ? (cells.width-20)/3 : index===0 ? 48 : (cells.width-68)/2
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
