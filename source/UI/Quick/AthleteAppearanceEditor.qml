import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import SjSim 1.0

ColumnLayout {
    id: editor
    property var backend
    property var profiles: []
    property string openColour: ""
    property int section: 0
    readonly property var appearance: backend.profile.appearance || ({})
    readonly property var copySources: profiles.filter(function(row) { return row.id !== editor.backend.profile.id })
    spacing: Theme.dp(10)

    function update(key,value,save) {
        const patch = {}
        patch[key] = value
        preview.previewStyle(Object.assign({},editor.appearance,patch))
        if (save) editor.backend.setAppearance(patch)
    }
    onAppearanceChanged: preview.previewStyle(appearance)

    GridLayout {
        id: layout
        Layout.fillWidth: true
        columns: width>=Theme.dp(930) ? 2 : 1
        columnSpacing: Theme.dp(16)
        rowSpacing: Theme.dp(12)
        Rectangle {
            id: viewport
            activeFocusOnTab: true
            Accessible.name: qsTr("Obracany podgląd skoczka")
            Layout.fillWidth: true
            Layout.alignment: layout.columns===2 ? Qt.AlignTop : Qt.AlignHCenter
            Layout.preferredWidth: layout.columns===2 ? Math.min(layout.width*.46,Theme.dp(590)) : Theme.dp(540)
            Layout.maximumWidth: Theme.dp(590)
            Layout.preferredHeight: Math.round(width*.79)
            color: "#263c51"
            radius: Theme.dp(9)
            clip: true
            Jump3DView {
                id: preview
                objectName: "athleteAppearancePreview"
                anchors.fill: parent
                reducedMotion: Theme.motion===0
                Component.onCompleted: previewStyle(editor.appearance)
            }
            Keys.onLeftPressed: preview.orbitStyle(-10,0)
            Keys.onRightPressed: preview.orbitStyle(10,0)
            Keys.onUpPressed: preview.orbitStyle(0,-8)
            Keys.onDownPressed: preview.orbitStyle(0,8)
            Keys.onPressed: function(event) {
                if (event.key===Qt.Key_Home) {
                    preview.resetStyleView()
                    event.accepted=true
                }
            }
            MouseArea {
                anchors.fill: parent
                property real lastX
                property real lastY
                preventStealing: true
                onDoubleClicked: preview.resetStyleView()
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPressed: function(mouse) {
                    viewport.forceActiveFocus()
                    lastX=mouse.x; lastY=mouse.y
                }
                onPositionChanged: function(mouse) {
                    if (!pressed) return
                    preview.orbitStyle((mouse.x-lastX)*135/width,(mouse.y-lastY)*90/height)
                    lastX=mouse.x; lastY=mouse.y
                }
                onWheel: function(wheel) { preview.orbitStyle(0,0,wheel.angleDelta.y/120) }
            }
            Label {
                anchors.centerIn: parent
                visible: !preview.ready
                text: preview.error ? qsTr("Podgląd 3D niedostępny") : qsTr("Ładowanie podglądu…")
                color: "#f1f5f9"
            }
            SButton {
                anchors.left: parent.left; anchors.top: parent.top; anchors.margins: Theme.dp(7)
                dense: true
                text: qsTr("Przywróć widok")
                hint: qsTr("Przeciągnij, aby obrócić. Kółko myszy przybliża i oddala.")
                onClicked: preview.resetStyleView()
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: Theme.dp(500)
            Layout.alignment: Qt.AlignTop

            RowLayout {
                Layout.fillWidth: true
                SectionTabs {
                    Layout.fillWidth: true
                    options: [qsTr("Styl lotu"),qsTr("Kolory")]
                    currentIndex: editor.section
                    onSelected: function(index) {editor.section=index}
                }
                SButton {
                    visible: editor.copySources.length>0
                    text: qsTr("Kopiuj styl…")
                    onClicked: copyDialog.open()
                }
            }

            AthleteFlightControls {
                visible: editor.section===0
                Layout.fillWidth: true
                values: editor.appearance
                onEdited: function(key,value) {editor.update(key,value,true)}
                onPreviewed: function(key,value) {editor.update(key,value,false)}
            }

            Repeater {
                model: editor.section===1 ? [["suit",qsTr("Kombinezon")],["helmet",qsTr("Kask")],["skiColour",qsTr("Narty")]] : []
                delegate: ColumnLayout {
                    id: colours
                    required property var modelData
                    Layout.fillWidth: true
                    readonly property string key: modelData[0]
                    readonly property string current: editor.appearance[key] || "#282d35"
                    Jump3DColour {
                        Layout.fillWidth: true
                        caption: colours.modelData[1]
                        value: colours.current
                        open: editor.openColour===colours.key
                        commitWhileDragging: false
                        onToggled: editor.openColour=open ? "" : colours.key
                        onPreviewed: function(value) {editor.update(colours.key,value,false)}
                        onCommitted: function(value) {
                            const hex = value.length===4 ? "#"+value[1]+value[1]+value[2]+value[2]+value[3]+value[3] : value
                            editor.update(colours.key,hex,true)
                            preview.rememberColour(hex,false)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: editor.openColour===colours.key
                        Label { text: qsTr("Zapisane kolory"); color: Theme.muted; Layout.fillWidth: true }
                        SButton {
                            dense: true
                            text: preview.savedColours.indexOf(colours.current)>=0 ? qsTr("Usuń z palety") : qsTr("Zapisz w palecie")
                            enabled: preview.savedColours.indexOf(colours.current)>=0 || preview.savedColours.length<10
                            onClicked: {
                                if (preview.savedColours.indexOf(colours.current)>=0) preview.removeSavedColour(colours.current)
                                else preview.rememberColour(colours.current,true)
                            }
                        }
                    }
                    Repeater {
                        model: editor.openColour===colours.key ? [preview.savedColours,preview.recentColours] : []
                        delegate: RowLayout {
                            id: swatches
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            visible: modelData.length>0
                            Label { visible: swatches.index===1; text: qsTr("Ostatnie"); color: Theme.muted }
                            Flow {
                                Layout.fillWidth: true
                                spacing: Theme.dp(5)
                                Repeater {
                                    model: swatches.modelData
                                    delegate: AbstractButton {
                                        id: swatch
                                        required property string modelData
                                        width: Theme.dp(23); height: width
                                        Accessible.name: modelData
                                        onClicked: {
                                            editor.update(colours.key,modelData,true)
                                            preview.rememberColour(modelData,false)
                                        }
                                        background: Rectangle {
                                            radius: Theme.dp(4); color: swatch.modelData
                                            border.color: swatch.visualFocus || colours.current===swatch.modelData ? Theme.accent : Theme.outline
                                            border.width: swatch.visualFocus ? 2 : 1
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: copyDialog
        parent: Overlay.overlay
        modal: true
        focus: true
        anchors.centerIn: parent
        width: Math.min(Theme.dp(420),parent.width-Theme.dp(24))
        padding: Theme.dp(14)
        background: Surface {}
        onOpened: { copySource.currentIndex=0; copyColours.checked=false }
        contentItem: ColumnLayout {
            Label { text: qsTr("Kopiuj styl skoczka"); color: Theme.ink; font.pointSize: Theme.section }
            SChoice {
                id: copySource
                Layout.fillWidth: true
                searchable: true
                model: editor.copySources.map(function(row) { return row.label })
                Accessible.name: qsTr("Skoczek źródłowy")
            }
            SCheck { id: copyColours; text: qsTr("Kopiuj również kolory") }
            SButton {
                Layout.alignment: Qt.AlignRight
                primary: true
                text: qsTr("Kopiuj")
                enabled: copySource.currentIndex>=0
                onClicked: {
                    const source=editor.copySources[copySource.currentIndex]
                    if (source) editor.backend.copyAppearance(source.index,copyColours.checked)
                    copyDialog.close()
                }
            }
        }
    }
}
