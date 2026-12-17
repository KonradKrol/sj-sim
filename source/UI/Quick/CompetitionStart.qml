import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// How the competition is played and in what weather: the two decisions before it begins.
GridLayout {
    id: start
    objectName: "competitionStart"
    property var node
    readonly property var values: node.values
    readonly property var wind: values.weather || null
    readonly property bool scene: !!values.in3D && appearance.playIn3D
    readonly property bool wide: width>=Theme.dp(980)
    // From the width of the whole screen, not of the panel: the panel is arranged only after it is known.
    readonly property bool paired: scene && (wide ? width/2 : width)>=Theme.dp(540)
    columns: wide ? 2 : 1
    columnSpacing: Theme.gap; rowSpacing: Theme.gap

    component Title: Label { color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    component Caption: Label { color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    // A way of playing: a picture of it, its name and one sentence. The whole card is pressed.
    component Way: AbstractButton {
        id: way
        property bool chosen: false
        property string note
        property Component picture
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 0; Layout.preferredWidth: 0
        implicitHeight: Theme.dp(start.wide ? 210 : 168)
        hoverEnabled: true; activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton; Accessible.name: text; Accessible.description: note; Accessible.checked: chosen
        scale: down && enabled ? Theme.pressScale : 1
        Behavior on scale { NumberAnimation { duration: Theme.motion; easing.type: Theme.feedbackEasing } }
        background: Rectangle {
            radius: Theme.dp(8); color: Theme.surface; clip: true
            Loader { anchors { fill: parent; margins: Theme.dp(3) } sourceComponent: way.picture; opacity: !way.enabled ? .3 : way.chosen ? 1 : way.hovered ? .85 : .55; Behavior on opacity { NumberAnimation { duration: Theme.motion } } }
            Rectangle { anchors.fill: parent; radius: parent.radius; color: "transparent"; border.width: way.chosen || way.visualFocus ? Theme.dp(3) : 1; border.color: way.chosen || way.visualFocus ? Theme.accent : Theme.outline }
        }
        contentItem: Item {
            Rectangle { anchors { fill: words; leftMargin: -Theme.dp(9); rightMargin: -Theme.dp(9); bottomMargin: -Theme.dp(5); topMargin: -Theme.dp(10) } color: Theme.stadium; opacity: .9 }
            Column {
                id: words
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Theme.dp(12); rightMargin: Theme.dp(12); bottomMargin: Theme.dp(8) }
                Item {
                    width: parent.width; height: name.implicitHeight
                    Rectangle {
                        id: ring
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.dp(18); height: width; radius: width/2; color: "transparent"; border.width: Theme.dp(2); border.color: way.chosen ? Theme.signal : Theme.headerMuted
                        Rectangle { anchors.centerIn: parent; width: Theme.dp(8); height: width; radius: width/2; color: Theme.signal; visible: way.chosen }
                    }
                    Label { id: name; anchors { left: ring.right; right: parent.right; leftMargin: Theme.dp(8) } text: way.text; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Theme.displayWeight; elide: Text.ElideRight }
                }
                Label { width: parent.width; text: way.note; color: Theme.headerMuted; font.pointSize: Theme.caption; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight }
            }
        }
    }
    Control { // a competition that was put aside after one of its rounds
        objectName: "savedCompetition"
        visible: !!start.values.saved
        Layout.fillWidth: true; Layout.columnSpan: start.columns
        padding: Theme.dp(12)
        background: Rectangle { radius: Theme.dp(8); color: Theme.surface; border.width: 1; border.color: Theme.accent }
        contentItem: RowLayout {
            spacing: Theme.dp(12)
            ColumnLayout {
                Layout.fillWidth: true; spacing: 0
                Title { text: start.values.saved || "" }
                Caption { text: qsTr("Konkurs zapisany po %1. serii").arg(start.values.savedRounds || 1) }
            }
            SButton { objectName: "forgetSaved"; text: qsTr("Usuń zapis"); quiet: true; dense: true; onClicked: ui.activate(start.values.forget.values.id) }
            SButton { objectName: "resumeSaved"; text: qsTr("Wznów konkurs"); dense: true; onClicked: ui.activate(start.values.resume.values.id) }
        }
    }
    Component { id: hillPicture; Image { source: "qrc:/ui/assets/broadcast/hill.jpg"; fillMode: Image.PreserveAspectCrop; sourceSize.width: 900; asynchronous: true } }
    Component {
        id: tablePicture
        Rectangle {
            id: sheet
            color: Theme.raised; clip: true
            Column {
                x: Theme.dp(14); y: Theme.dp(12); width: parent.width-Theme.dp(28); spacing: Theme.dp(6)
                Repeater {
                    model: Math.ceil(sheet.height/Theme.dp(20))
                    Item {
                        required property int index
                        width: parent.width; height: Theme.dp(14)
                        Rectangle { width: Theme.dp(14); height: parent.height; color: parent.index===0 ? Theme.accent : Theme.muted; opacity: parent.index===0 ? 1 : .5 }
                        Rectangle { x: Theme.dp(22); width: parent.width*(.28+.07*((parent.index*5)%4)); height: parent.height; color: Theme.ink; opacity: .32 }
                        Rectangle { anchors.right: parent.right; width: parent.width*(.2-.012*parent.index); height: parent.height; color: Theme.accent; opacity: .55 }
                    }
                }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
        Layout.fillHeight: start.wide
        spacing: Theme.dp(8)
        Title { text: qsTr("Jak rozegrać") }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: Theme.dp(10)
            Way {
                objectName: "playWay3D"; text: qsTr("W 3D"); picture: hillPicture
                enabled: !!start.values.in3D; chosen: start.scene
                note: enabled ? qsTr("Skocznia, zapowiedź i dekoracja jak w telewizji") : qsTr("Tej skoczni nie da się pokazać w 3D")
                onClicked: appearance.playIn3D=true
            }
            Way {
                objectName: "playWayTables"; text: qsTr("W tabelach"); picture: tablePicture
                chosen: !start.scene
                note: qsTr("Same wyniki i liczby, szybciej")
                onClicked: appearance.playIn3D=false
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
        spacing: Theme.dp(8)
        Title { text: qsTr("Pogoda") }
        Pane {
            Layout.fillWidth: true
            padding: Theme.dp(12)
            background: Rectangle { radius: Theme.dp(8); color: Theme.surface; border.color: Theme.outline }
            contentItem: GridLayout {
                id: sky
                columns: start.paired ? 2 : 1; columnSpacing: Theme.dp(16); rowSpacing: Theme.dp(10)
                ColumnLayout {
                    Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 5; Layout.alignment: Qt.AlignTop
                    spacing: Theme.dp(6)
                    Label { text: qsTr("Wiatr"); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true }
                    SChoice {
                        id: scenarios
                        objectName: "startWind"
                        visible: !!start.wind && start.wind.values.ready===true
                        Layout.fillWidth: true
                        readonly property bool own: !start.wind || start.wind.values.modified===true || !(start.wind.values.preset>=0)
                        // The first entry says what is there when none of the usual scenarios was taken.
                        model: start.wind ? [start.wind.values.modified===true ? qsTr("Własne ustawienia") : qsTr("Według skoczni")].concat(start.wind.presets) : []
                        currentIndex: own ? 0 : start.wind.values.preset+1
                        Accessible.name: qsTr("Wiatr")
                        onActivated: function(index) {
                            if(index>0)start.wind.applyPreset(index-1)
                            else start.wind.suggest()
                        }
                    }
                    WindSlopePreview {
                        visible: scenarios.visible
                        Layout.fillWidth: true; compact: true; interactive: false
                        samples: start.wind ? start.wind.basePreview : []; backend: start.wind
                    }
                    Caption { visible: !scenarios.visible; text: qsTr("Wiatr ustawisz na osobnej karcie.") }
                    Flow {
                        Layout.fillWidth: true; spacing: Theme.dp(8)
                        SButton { objectName: "startWindRandom"; visible: scenarios.visible; dense: true; text: qsTr("Losuj wiatr"); hint: qsTr("Losuje wiatr, jaki zwykle wieje na tej skoczni."); onClicked: start.wind.suggest() }
                        SButton { objectName: "startWindMore"; visible: start.values.weatherTab>0; dense: true; quiet: true; text: qsTr("Ustaw dokładnie"); onClicked: ui.edit(ui.root.values.id,start.values.weatherTab) }
                    }
                }
                Loader {
                    active: start.scene; visible: active
                    Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 4; Layout.alignment: Qt.AlignTop
                    sourceComponent: Component {
                        Jump3DSurroundings {
                            brief: true
                            sceneries: start.values.sceneries || []
                            scene: QtObject {
                                readonly property string scenery: start.values.scenery || ""
                                readonly property var environment: ({weather:start.values.look})
                                readonly property bool reducedMotion: appearance.reducedMotion
                                function setEnvironment(key,value) { ui.prepareLook(key,value) }
                            }
                            onSceneryChosen: function(id) { ui.prepareLook("scenery",id) }
                        }
                    }
                }
            }
        }
    }
}
