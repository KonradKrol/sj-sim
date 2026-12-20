import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Flickable {
    id: editor
    ViewArrival { target: editor; expressive: true; emphasis: arrivalHeading }
    objectName: "hillEditorScroll"
    property var backend
    readonly property var profile: backend.profile
    readonly property var countryOptions: backend.countries.map(function(country){return country})
    readonly property real inset: Theme.dp(10)
    contentWidth: width
    contentHeight: 0
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}
    HillPerkCatalog { id: perks }
    // Let wrapped labels finish their layout before publishing the scroll range.
    function updateContentHeight() { contentHeight=form.implicitHeight+2*inset }
    onInsetChanged: Qt.callLater(updateContentHeight)
    Component.onCompleted: Qt.callLater(updateContentHeight)
    ColumnLayout {
        id: form
        x: editor.inset; y: editor.inset
        width: Math.max(0,editor.width-2*editor.inset)
        onImplicitHeightChanged: Qt.callLater(editor.updateContentHeight)
        spacing: Theme.dp(10)
        RowLayout {
            Layout.fillWidth: true
            Label { id: arrivalHeading; text: qsTr("Skocznia"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.title; font.bold: true; Layout.fillWidth: true }
            Image { source: editor.profile.flag || ""; sourceSize.width: 70; sourceSize.height: 44; Layout.preferredWidth: Theme.dp(35); Layout.preferredHeight: Theme.dp(22); fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
        }
        GridLayout {
            Layout.fillWidth: true; columns: width>Theme.dp(440)?2:1; columnSpacing: Theme.dp(12); rowSpacing: Theme.dp(6)
            ColumnLayout {
                Layout.fillWidth: true; Layout.minimumWidth: 0
                Label { text: qsTr("Nazwa skoczni"); color: Theme.muted; font.pointSize: Theme.caption }
                SField { objectName: "hillName"; Layout.fillWidth: true; text: editor.profile.name || ""; maximumLength: 100; placeholderText: qsTr("Nazwa skoczni"); Accessible.name: placeholderText; onEditingFinished: editor.backend.setValue("name",text) }
            }
            ColumnLayout {
                Layout.fillWidth: true; Layout.minimumWidth: 0
                Label { text: qsTr("Kraj"); color: Theme.muted; font.pointSize: Theme.caption }
                SChoice { Layout.fillWidth: true; model: editor.countryOptions.map(function(c){return c.name}); optionImages: editor.countryOptions.map(function(c){return c.flag}); searchable: true; Accessible.name: qsTr("Kraj"); currentIndex: {var countries=editor.countryOptions;var code=editor.profile.country;for(var i=0;i<countries.length;i++)if(countries[i].code===code)return i;return -1} onActivated: editor.backend.setValue("country",editor.countryOptions[index].code) }
            }
        }
        GridLayout {
            Layout.fillWidth: true; columns: width>Theme.dp(520)?3:2; columnSpacing: Theme.dp(10)
            HillNumber { backend: editor.backend; fieldKey: "k"; readOnly: !!editor.profile.geometry && editor.profile.geometry.mode==="custom"; label: qsTr("Punkt K · m"); minimum: 1; maximum: Math.min(400,editor.profile.hs); Layout.fillWidth: true }
            HillNumber { backend: editor.backend; fieldKey: "hs"; readOnly: !!editor.profile.geometry && editor.profile.geometry.mode==="custom"; label: "HS · m"; minimum: editor.profile.k; maximum: 500; Layout.fillWidth: true }
            HillNumber { backend: editor.backend; fieldKey: "record"; label: qsTr("Rekord skoczni · m"); maximum: 1000; Layout.fillWidth: true }
        }
        Label { text: qsTr("Punktacja skoczni"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.bold: true }
        GridLayout {
            objectName: "hillScoring"
            Layout.fillWidth: true; columns: width>Theme.dp(520)?3:2; columnSpacing: Theme.dp(10); rowSpacing: Theme.dp(6)
            HillNumber { backend: editor.backend; fieldKey: "gatePoints"; label: qsTr("Punkty za belkę"); Layout.fillWidth: true }
            HillNumber { backend: editor.backend; fieldKey: "headwindPoints"; label: qsTr("Punkty za wiatr przedni"); Layout.fillWidth: true }
            HillNumber { backend: editor.backend; fieldKey: "tailwindPoints"; label: qsTr("Punkty za wiatr w plecy"); readOnly: true; Layout.fillWidth: true }
        }
        Label { text: qsTr("Punkty za wiatr w plecy to 1,5 × wartość dla wiatru pod narty, maksymalnie 100."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Perki"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.bold: true }
            Label { text: qsTr("opcjonalne"); color: Theme.muted; font.pointSize: Theme.caption }
            Item { Layout.fillWidth: true }
            Label { text: qsTr("Wybrane: %1").arg((editor.backend.selectedPerks || []).filter(function(v){return v!==0}).length); color: Theme.muted; font.pointSize: Theme.caption }
            HelpDot { explanation: qsTr("Wybierz jeden perk z każdej pary lub pozostaw ją pustą. Siła: lekko, wyraźnie lub skrajnie. Kliknij zaznaczoną opcję ponownie, aby usunąć perk. Opis: najedź lub naciśnij F1.") }
        }
        Repeater {
            model: perks.pairs.length
            Control {
                id: pair
                required property int index
                Layout.fillWidth: true
                padding: Theme.dp(6)
                background: Surface { fillColor: Theme.surface; strokeWidth: Math.max(1,Theme.controlBorder); edgeColor: Theme.divider; corner: Theme.dp(6); sweep: Theme.dp(6) }
                contentItem: ColumnLayout {
                    spacing: Theme.dp(5)
                    RowLayout {
                        Layout.fillWidth: true
                        Rectangle { Layout.preferredWidth: Theme.dp(3); Layout.preferredHeight: Theme.dp(13); color: Theme.accent; radius: 1 }
                        Label { text: perks.pairs[pair.index]; color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Font.Bold }
                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.divider }
                    }
                    GridLayout {
                        Layout.fillWidth: true; columns: width<Theme.fontSize(640)?1:2; columnSpacing: Theme.dp(8); rowSpacing: Theme.dp(5)
                        Repeater {
                            model: 2
                            HillPerkChoice { required property int index; backend: editor.backend; perk: perks.items[pair.index*2+index]; Layout.fillWidth: true; Layout.minimumWidth: 0 }
                        }
                    }
                    Label {
                        objectName: "hillLandingThreshold"
                        visible: pair.index===1
                        text: qsTr("Próg trudnego lądowania: %1 m.").arg(Number(editor.backend.realHs || 0).toLocaleString(Qt.locale(Theme.localeName),'f',1))
                        color: Theme.muted; font.pointSize: Theme.caption; wrapMode: Text.WordWrap; Layout.fillWidth: true
                        Layout.topMargin: Theme.dp(4)
                    }
                }
            }
        }
        HillLocation { backend: editor.backend; Layout.fillWidth: true; Layout.topMargin: Theme.dp(4) }
        Pane {
            Layout.fillWidth: true
            padding: Theme.dp(8)
            background: Surface {
                fillColor: Theme.selection
                edgeColor: Theme.outline
                strokeWidth: 1
                sweep: 15
            }
            contentItem: RowLayout {
                spacing: Theme.dp(10)
                Label {
                    text: qsTr("Profil 3D")
                    color: Theme.ink
                    font.family: Theme.displayFamily
                    font.pointSize: Theme.heading
                    font.bold: true
                    Layout.fillWidth: true
                }
                SButton {
                    objectName: "hillShapeToggle"
                    text: geometryLoader.active ? qsTr("Zwiń profil") : qsTr("Edytuj profil")
                    foreground: Theme.accent
                    onClicked: geometryLoader.active=!geometryLoader.active
                }
            }
        }
        Loader {
            id: geometryLoader
            active: true
            visible: active
            Layout.fillWidth: true
            sourceComponent: HillShapeEditor { backend: editor.backend }
        }
    }
}
