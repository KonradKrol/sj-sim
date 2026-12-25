import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import SjSim 1.0

ColumnLayout {
    id: editor
    property var backend
    property var profiles: []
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
        columns: width>=Theme.dp(810) ? 2 : 1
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
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Styl lotu")
                    font.family: Theme.displayFamily
                    font.pointSize: Theme.heading
                    font.bold: true
                    color: Theme.ink
                }
                SButton {
                    visible: editor.copySources.length>0
                    text: qsTr("Kopiuj styl…")
                    onClicked: copyDialog.open()
                }
            }

            AthleteFlightControls {
                Layout.fillWidth: true
                values: editor.appearance
                onEdited: function(key,value) {editor.update(key,value,true)}
                onPreviewed: function(key,value) {editor.update(key,value,false)}
            }

            Rectangle { Layout.fillWidth: true; Layout.topMargin: Theme.dp(6); implicitHeight: 1; color: Theme.divider }
            GridLayout {
                id: outfit
                Layout.fillWidth: true
                columns: 3
                columnSpacing: Theme.dp(10)
                rowSpacing: Theme.dp(5)
                Label {
                    Layout.row: 0; Layout.column: 0
                    text: qsTr("Kombinezon")
                    font.family: Theme.displayFamily
                    font.pointSize: Theme.section
                    font.bold: true
                    color: Theme.ink
                }
                Repeater {
                    model: [qsTr("Przód"),qsTr("Tył")]
                    delegate: Label {
                        required property int index
                        required property string modelData
                        Layout.row: 0; Layout.column: index+1
                        Layout.alignment: Qt.AlignHCenter
                        text: modelData; font.pointSize: Theme.caption; color: Theme.muted
                    }
                }
                Repeater {
                    model: [qsTr("Rękawy"),qsTr("Nogawki")]
                    delegate: Label {
                        required property int index
                        required property string modelData
                        Layout.row: index+1; Layout.column: 0
                        text: modelData; font.pointSize: Theme.body; color: Theme.ink
                    }
                }
                Repeater {
                    model: [qsTr("Kask"),qsTr("Buty"),qsTr("Narty")]
                    delegate: Label {
                        required property int index
                        required property string modelData
                        Layout.row: 3; Layout.column: index
                        Layout.topMargin: Theme.dp(5)
                        Layout.alignment: Qt.AlignHCenter
                        text: modelData; font.pointSize: Theme.caption; color: Theme.muted
                    }
                }
                Repeater {
                    model: [
                        ["sleeves",qsTr("Rękawy · przód")],["sleevesBack",qsTr("Rękawy · tył")],
                        ["suit",qsTr("Nogawki · przód")],["legsBack",qsTr("Nogawki · tył")],
                        ["helmet",qsTr("Kask")],["boots",qsTr("Buty")],["skiColour",qsTr("Narty")]
                    ]
                    delegate: AbstractButton {
                        id: panel
                        required property int index
                        required property var modelData
                        readonly property string key: modelData[0]
                        objectName: "athleteColour-" + key
                        Layout.row: index<4 ? 1+Math.floor(index/2) : 4
                        Layout.column: index<4 ? 1+index%2 : index-4
                        Layout.fillWidth: true
                        Layout.preferredWidth: Theme.dp(100)
                        implicitHeight: Theme.dp(30)
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        Accessible.name: modelData[1]
                        onClicked: colourPopup.choose(key,modelData[1])
                        background: Rectangle {
                            radius: Theme.dp(6)
                            color: editor.appearance[panel.key] || "#282d35"
                            border.color: panel.hovered || panel.visualFocus || (colourPopup.visible && colourPopup.key===panel.key)
                                          ? Theme.accent : Theme.outline
                            border.width: panel.hovered || panel.visualFocus ? 2 : 1
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: colourPopup
        parent: Overlay.overlay
        padding: Theme.dp(13)
        margins: Theme.dp(8)
        width: Math.min(Theme.dp(370),parent.width-2*margins)
        focus: true
        background: Surface {}
        property string key
        property string caption
        readonly property string current: editor.appearance[key] || "#282d35"
        readonly property bool saved: preview.savedColours.indexOf(current)>=0
        function choose(part,title) {
            key=part
            caption=title
            const corner=outfit.mapToItem(parent,outfit.width,0)
            x=Math.max(margins,corner.x-width)
            y=Math.max(margins,Math.min(parent.height-height-margins,corner.y))
            open()
        }
        function applyColour(value, closeAfterSelection) {
            const hex=value.length===4 ? "#"+value[1]+value[1]+value[2]+value[2]+value[3]+value[3] : value
            editor.update(key,hex,true)
            preview.rememberColour(hex,false)
            if (closeAfterSelection) close()
        }
        contentItem: ColumnLayout {
            spacing: Theme.dp(8)
            Jump3DColour {
                Layout.fillWidth: true
                controlName: "athleteColourPicker"
                caption: colourPopup.caption
                value: colourPopup.current
                open: true
                commitWhileDragging: false
                onToggled: colourPopup.close()
                onPreviewed: function(value) {editor.update(colourPopup.key,value,false)}
                onCommitted: function(value) {colourPopup.applyColour(value,false)}
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Zapisane kolory"); color: Theme.muted; Layout.fillWidth: true; font.pointSize: Theme.caption }
                SButton {
                    dense: true
                    text: colourPopup.saved ? qsTr("Usuń z palety") : qsTr("Zapisz w palecie")
                    enabled: colourPopup.saved || preview.savedColours.length<10
                    onClicked: {
                        if (colourPopup.saved) preview.removeSavedColour(colourPopup.current)
                        else preview.rememberColour(colourPopup.current,true)
                    }
                }
            }
            Repeater {
                model: [preview.savedColours,preview.recentColours]
                delegate: ColumnLayout {
                    id: swatches
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    visible: modelData.length>0
                    Label { visible: swatches.index===1; text: qsTr("Ostatnie"); color: Theme.muted; font.pointSize: Theme.caption }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.dp(5)
                        Repeater {
                            model: swatches.modelData
                            delegate: AbstractButton {
                                id: swatch
                                required property string modelData
                                width: Theme.dp(25); height: width
                                Accessible.name: modelData
                                onClicked: colourPopup.applyColour(modelData,true)
                                background: Rectangle {
                                    radius: Theme.dp(4); color: swatch.modelData
                                    border.color: swatch.visualFocus || colourPopup.current===swatch.modelData ? Theme.accent : Theme.outline
                                    border.width: swatch.visualFocus ? 2 : 1
                                }
                            }
                        }
                    }
                }
            }
            SButton {
                text: qsTr("Gotowe")
                dense: true
                Layout.alignment: Qt.AlignRight
                onClicked: colourPopup.close()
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
