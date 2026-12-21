import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ColumnLayout {
    id: classes
    ViewArrival { target: classes; expressive: false }
    objectName: "calendarClassesWorkspace"
    property var backend
    property var editorNode
    property bool editing: false
    readonly property bool compact: width<800
    readonly property bool tight: height<300
    spacing: 8
    SButton { visible: classes.tight && classes.editing; text: "←"; Accessible.name: qsTr("Lista"); quiet: true; implicitHeight: 32; onClicked: classes.editing=false }
    SectionTabs { visible: classes.compact && !classes.tight; Layout.fillWidth: true; options: [qsTr("Lista"),qsTr("Edycja")]; currentIndex: classes.editing?1:0; onSelected: classes.editing=index===1 }
    RowLayout {
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0; spacing: 16
        ColumnLayout {
            visible: !classes.compact || !classes.editing
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 0; Layout.minimumHeight: 0; Layout.preferredWidth: 280
            Flow {
                Layout.fillWidth: true; spacing: 6
                SButton { visible: !classes.tight || !classes.editing; objectName: "calendarClassAdd"; text: qsTr("Dodaj klasyfikację"); Accessible.name: qsTr("Dodaj klasyfikację"); primary: !classes.tight; implicitHeight: classes.tight?32:48; font.pointSize: classes.tight?Theme.caption:Theme.section; enabled: classes.backend.calendarIndex>=0; onClicked: {classes.backend.classAction("add");classes.editing=true} }
                SButton { visible: !classes.tight; text: qsTr("Utwórz kopię"); enabled: !!classes.backend.classId; onClicked: classes.backend.classAction("copy") }
                SButton { visible: !classes.tight; text: qsTr("Usuń"); enabled: !!classes.backend.classId && !classes.backend.classLocked; onClicked: classes.backend.classAction("remove") }
                SButton { text: qsTr("Cofnij"); implicitHeight: classes.tight?32:40; font.pointSize: classes.tight?Theme.caption:Theme.body; enabled: classes.backend.canUndo; onClicked: classes.backend.undo() }
                SButton { visible: !classes.tight; text: qsTr("Ponów"); enabled: classes.backend.canRedo; onClicked: classes.backend.redo() }
                SButton {
                    visible: classes.tight; text: "⋯"; quiet: true; implicitHeight: 32; Accessible.name: qsTr("Opcje klasyfikacji")
                    onClicked: classMenu.open()
                    ActionMenu {
                        id: classMenu
                        entries: [{id:"copy",text:qsTr("Utwórz kopię"),enabled:!!classes.backend.classId},{id:"remove",text:qsTr("Usuń"),enabled:!!classes.backend.classId&&!classes.backend.classLocked},{id:"redo",text:qsTr("Ponów"),enabled:classes.backend.canRedo}]
                        onSelected: entry.id==="redo"?classes.backend.redo():classes.backend.classAction(entry.id)
                    }
                }
            }
            Label {
                visible: entries.count > 1
                Layout.fillWidth: true
                text: qsTr("Najważniejsze klasyfikacje ustaw u góry. Lider kilku nosi pierwszy dostępny plastron.")
                color: Theme.muted; font.pointSize: Theme.caption; wrapMode: Text.WordWrap
            }
            ListView {
                id: entries
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                clip: true; model: classes.backend.classEntries; spacing: 4
                ScrollBar.vertical: ScrollBar {}
                EmptyState { parent: entries; anchors.fill: parent; compact: parent.height<150; visible: entries.count===0; title: qsTr("Brak klasyfikacji"); description: qsTr("Klasyfikacja sumuje wyniki wybranych konkursów. Dodaj ją, a następnie przypisz konkursy w sekcji Powiązania."); actionText: classes.backend.calendarIndex>=0 ? qsTr("Dodaj klasyfikację") : ""; onTriggered: {classes.backend.classAction("add");classes.editing=true} }
                delegate: ItemDelegate {
                    width: ListView.view.width; height: 68
                    leftPadding: Theme.dp(30)
                    Rectangle {
                        anchors.left: parent.left; anchors.leftMargin: Theme.dp(10)
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.dp(12); height: Theme.dp(16); radius: Theme.dp(3)
                        visible: !!modelData.bib; color: modelData.bib || "transparent"
                        border.width: 1; border.color: Theme.outline
                    }
                    contentItem: Column {
                        Label { width: parent.width; text: modelData.name; color: Theme.ink; font.pointSize: Theme.body; elide: Text.ElideRight }
                        Label { text: (modelData.team?qsTr("Drużynowa"):qsTr("Indywidualna"))+(index===0?" · "+qsTr("główna"):""); color: index===0?Theme.accent:Theme.muted; font.pointSize: Theme.caption; font.weight: index===0?Font.DemiBold:Font.Normal }
                    }
                    rightPadding: order.visible ? order.width+12 : 12
                    Row {
                        id: order
                        visible: entries.count>1
                        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                        spacing: 4
                        SToolButton { objectName: "calendarClassUp"; text: "↑"; enabled: index>0; hint: qsTr("Przesuń wyżej. Pierwsza klasyfikacja jest główna."); Accessible.name: qsTr("Przesuń wyżej"); onClicked: { classes.backend.selectClass(modelData.id); classes.backend.classAction("up") } }
                        SToolButton { objectName: "calendarClassDown"; text: "↓"; enabled: index<entries.count-1; hint: qsTr("Przesuń niżej"); Accessible.name: hint; onClicked: { classes.backend.selectClass(modelData.id); classes.backend.classAction("down") } }
                    }
                    background: Rectangle { color: modelData.selected?Theme.selection:Theme.surface; radius: 6 }
                    onClicked: {classes.backend.selectClass(modelData.id);classes.editing=true}
                }
            }
        }
        ColumnLayout {
            visible: !!classes.backend.classId && (!classes.compact || classes.editing)
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0; Layout.preferredWidth: 600
            Label { visible: classes.backend.classLocked; text: qsTr("Po rozegraniu zawodów możesz zmienić nazwę i plastron. Aby zmienić punktację, utwórz kopię."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            ScrollView {
                id: editor
                objectName: "calendarClassEditorScroll"
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                contentWidth: availableWidth; clip: true
                ColumnLayout {
                    width: editor.availableWidth
                    spacing: Theme.dp(8)
                    RowLayout {
                        Layout.fillWidth: true
                        SCheck {
                            objectName: "calendarLeaderBib"
                            text: qsTr("Plastron lidera")
                            checked: !!classes.backend.leaderBib
                            onClicked: classes.backend.leaderBib = checked ? "#FFD700" : ""
                        }
                        Jump3DColour {
                            id: bib
                            controlName: "calendarBibColour"
                            Layout.fillWidth: true
                            visible: !!classes.backend.leaderBib
                            caption: qsTr("Kolor HEX")
                            value: classes.backend.leaderBib || "#FFD700"
                            commitWhileDragging: false
                            onToggled: open = !open
                            onCommitted: function(value) { classes.backend.leaderBib = value }
                            onVisibleChanged: if (!visible) open = false
                        }
                    }
                    Loader {
                        Layout.fillWidth: true
                        source: Qt.resolvedUrl("Node.qml")
                        onLoaded: item.node=Qt.binding(function(){return classes.editorNode})
                    }
                }
            }
        }
    }
}
