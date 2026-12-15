import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ColumnLayout {
    id: editor
    objectName: "hillShapeEditor"
    property var backend
    readonly property var profile: backend.profile
    readonly property var geometry: profile.geometry || ({})
    readonly property string mode: geometry.mode || ""
    readonly property var levels: geometry.levels || [0,0,0,0,0,0]
    property var preview: ({})
    property int activePart: -1
    property bool technical: false
    property string problem: ""
    spacing: Theme.dp(10)

    function refresh() { preview=ui.hillShape(profile) }
    onProfileChanged: refresh()
    Component.onCompleted: refresh()

    function setLevel(index,value,save) {
        const updated=levels.slice()
        updated[index]=value
        const next={mode:"simple",levels:updated}
        activePart=index
        if (save) backend.setValue("geometry",next)
        else preview=ui.hillShape(Object.assign({},profile,{geometry:next}))
    }

    function custom(certificate) {
        if (!certificate || !certificate.parameters) return
        backend.setValue("geometry",{mode:"custom",levels:levels,certificate:certificate})
        problem=backend.message || ""
        technical=true
    }

    RowLayout {
        Layout.fillWidth: true
        Label {
            leftPadding: editor.preview.certified ? Theme.dp(8) : 0
            rightPadding: leftPadding
            topPadding: editor.preview.certified ? Theme.dp(4) : 0
            bottomPadding: topPadding
            text: editor.preview.certified ? qsTr("Certyfikat FIS")
                : editor.mode==="custom" ? qsTr("Profil własny · parametry")
                : editor.mode==="simple" ? qsTr("Profil własny")
                : editor.preview.reference ? qsTr("Profil archiwalny") : qsTr("Profil domyślny")
            color: Theme.accent
            font.weight: Font.DemiBold
            font.pointSize: Theme.body
            background: Rectangle {
                visible: !!editor.preview.certified
                color: Theme.selection
                border.color: Theme.divider
                radius: Theme.dp(5)
            }
        }
        Item { Layout.fillWidth: true }
        HelpDot { explanation: qsTr("Przekrój określa geometrię w widoku 3D. K i HS widoczne na rysunku pozwalają porównać odcinki dwóch skoczni.") }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(154)
        color: Theme.raised
        border.color: Theme.divider
        radius: Theme.dp(8)
        HillShapePlot {
            anchors.fill: parent
            shape: editor.preview
            activePart: editor.activePart
        }
    }
    Label {
        visible: text.length>0
        Layout.fillWidth: true
        text: editor.problem || editor.preview.error || ""
        color: Theme.danger
        wrapMode: Text.WordWrap
    }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.dp(7)
        SButton {
            dense: true
            visible: editor.mode==="custom"
            text: qsTr("Proste ustawienia")
            enabled: !!editor.preview.certificate
            onClicked: {
                editor.technical=false
                editor.problem=""
                editor.activePart=-1
                editor.backend.setValue("geometry",{mode:"simple",levels:editor.levels})
            }
        }
        SButton {
            dense: true
            visible: editor.mode.length>0
            text: editor.preview.certifiedReference ? qsTr("Przywróć certyfikat") : qsTr("Przywróć profil bazowy")
            onClicked: {
                editor.technical=false; editor.problem=""; editor.activePart=-1
                editor.backend.setValue("geometry",{})
            }
        }
        SButton {
            dense: true
            quiet: true
            text: editor.technical ? qsTr("Ukryj zaawansowane") : qsTr("Zaawansowane…")
            onClicked: editor.technical=!editor.technical
        }
    }

    GridLayout {
        visible: editor.mode!=="custom" && !!editor.preview.certificate
        Layout.fillWidth: true
        columns: width<Theme.dp(580) ? 1 : 2
        rowSpacing: Theme.dp(8)
        columnSpacing: Theme.dp(16)
        Repeater {
            model: [
                [qsTr("Nachylenie rozbiegu"),qsTr("Płaski"),qsTr("Stromy"),qsTr("Zmienia nachylenie prostego najazdu. Bischofshofen ma 27°, Lahti ok. 39°.")],
                [qsTr("Wysokość progu"),qsTr("Niski"),qsTr("Wysoki"),qsTr("Odstęp między krawędzią progu a śniegiem pod nią. Ruka ma 3,5 m.")],
                [qsTr("Spadek za progiem"),qsTr("Łagodny"),qsTr("Szybki"),qsTr("Zmienia początek zeskoku. Łagodny spadek pozwala odwzorować niski początek lotu jak w Vikersund HS225.")],
                [qsTr("Stromość przy K"),qsTr("Łagodna"),qsTr("Stroma"),qsTr("Kąt zeskoku w miejscu typowego lądowania. Sapporo ma 34°, a Ruka 36,9°.")],
                [qsTr("Wypłaszczenie"),qsTr("Wczesne"),qsTr("Późne"),qsTr("Jak długo za punktem K utrzymuje się pochyłość, zanim zeskok przejdzie w odjazd.")],
                [qsTr("Długość odjazdu"),qsTr("Krótki"),qsTr("Długi"),qsTr("Długość odcinka, na którym zawodnik może wyhamować po wypłaszczeniu.")]
            ]
            delegate: RowLayout {
                id: setting
                required property int index
                required property var modelData
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: Theme.dp(210)
                Jump3DSlider {
                    Layout.fillWidth: true
                    caption: setting.modelData[0]
                    lowLabel: setting.modelData[1]
                    highLabel: setting.modelData[2]
                    value: editor.levels[setting.index]
                    centred: true
                    minimum: -3
                    maximum: 3
                    commitOnRelease: true
                    onPreviewed: function(value) {editor.setLevel(setting.index,value,false)}
                    onCommitted: function(value) {editor.setLevel(setting.index,value,true)}
                }
                HelpDot { explanation: setting.modelData[3] }
            }
        }
    }

    Loader {
        active: editor.technical
        visible: active
        Layout.fillWidth: true
        sourceComponent: ColumnLayout {
            Flow {
                Layout.fillWidth: true
                spacing: Theme.dp(7)
                SButton {
                    dense: true
                    visible: editor.mode!=="custom"
                    enabled: !!editor.preview.certificate
                    text: qsTr("Edytuj parametry tego profilu")
                    onClicked: editor.custom(editor.preview.certificate)
                }
                SButton {
                    dense: true
                    text: qsTr("Wczytaj JSON…")
                    onClicked: {
                        const file=ui.importHillShape()
                        if (file.error) editor.problem=file.error
                        else if (file.certificate) {editor.problem="";editor.custom(file.certificate)}
                    }
                }
                SButton {
                    dense: true
                    enabled: !!editor.preview.certificate
                    text: qsTr("Zapisz JSON…")
                    onClicked: editor.problem=ui.exportHillShape(editor.preview.certificate) ? "" : qsTr("Nie udało się zapisać profilu.")
                }
            }
            HillShapeParameters {
                visible: editor.mode==="custom"
                Layout.fillWidth: true
                certificate: editor.geometry.certificate || ({})
                baseline: editor.preview.baseline || ({})
                onEdited: function(key,value,topLevel) {
                    const certificate=Object.assign({},editor.geometry.certificate)
                    if (topLevel) certificate[key]=value
                    else {
                        certificate.parameters=Object.assign({},certificate.parameters)
                        certificate.parameters[key]=value
                    }
                    editor.custom(certificate)
                }
            }
        }
    }
}
