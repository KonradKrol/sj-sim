import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root
    implicitWidth: Math.max(490, Theme.dp(620))
    implicitHeight: Math.max(446, Theme.dp(504))
    color: Theme.surface
    property bool sharing: mcpDialog && mcpDialog.sharing()
    property bool guide: false
    property bool more: false
    property string busy: ""
    property string message: ""
    property bool failed: false
    property var added: !mcpDialog ? {} : ({"desktop":mcpDialog.installed(false), "codex":mcpDialog.installed(true)})
    readonly property var apps: [
        {key:"desktop", name:"Claude Desktop"},
        {key:"codex", name:"ChatGPT · Codex"},
        {key:"code", name:"Claude Code"},
        {key:"gemini", name:"Gemini CLI"}
    ]
    function report(text, error) {
        message = text
        failed = error
    }
    Connections {
        target: mcpDialog
        function onConfigured(client,error) {
            root.busy = ""
            if (error) { root.report(error,true); return }
            const updated = root.added
            updated[client] = true
            root.added = Object.assign({},updated)
            root.report(client==="codex" ? qsTr("Uruchom ponownie ChatGPT i wybierz Codex.") :
                        qsTr("Uruchom ponownie aplikację, aby zobaczyła Sj.Sim."),false)
        }
    }
    Flickable {
        visible: !root.guide
        anchors.fill: parent
        anchors.margins: 20
        clip: true
        contentWidth: width
        contentHeight: content.height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: content
            width: root.width - 48
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Połączenia z aplikacjami")
                color: Theme.ink
                font.family: Theme.displayFamily
                font.pointSize: Theme.heading
                font.weight: Theme.displayWeight
                }
                SButton {
                    text: qsTr("Jak to działa?")
                    dense: true
                    onClicked: root.guide = true
                }
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("W czacie możesz poprosić o sprawdzenie dat w kalendarzu lub ułożenie listy startowej. Zmiany zatwierdzasz w grze.")
                color: Theme.ink
                font.family: Theme.bodyFamily
                font.pointSize: Theme.body
                wrapMode: Text.WordWrap
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: permission.implicitHeight + 22
                color: root.sharing ? Theme.selection : Theme.background
                radius: Theme.controlRadius
                ColumnLayout {
                    id: permission
                    anchors.centerIn: parent
                    width: parent.width - 24
                    spacing: 3
                    Switch {
                        id: access
                        objectName: "mcpAccess"
                        Layout.fillWidth: true
                        checked: root.sharing
                        text: qsTr("Udostępnij dane do zamknięcia gry")
                        padding: 0
                        indicator: Rectangle {
                            width: 40; height: 22; radius: 11
                            y: (access.height-height)/2
                            color: access.checked ? Theme.accent : Theme.outline
                            border.color: access.activeFocus ? Theme.ink : color
                            Rectangle {
                                x: access.checked ? 21 : 3; y: 3
                                width: 16; height: 16; radius: 8
                                color: access.checked ? Theme.accentText : Theme.surface
                                Behavior on x { NumberAnimation { duration: Theme.motion } }
                            }
                        }
                        contentItem: Text {
                            text: access.text
                            leftPadding: 50
                            verticalAlignment: Text.AlignVCenter
                            font.family: Theme.bodyFamily
                            font.pointSize: Theme.body
                            font.bold: true
                            color: Theme.ink
                            wrapMode: Text.WordWrap
                        }
                        onClicked: {
                            const requested = checked
                            root.sharing = mcpDialog.share(requested)
                            checked = Qt.binding(function(){return root.sharing})
                            if (requested && !root.sharing) root.report(qsTr("Nie udało się włączyć dostępu. Sprawdź, czy Sj.Sim działa w drugim oknie."),true)
                            else if (root.failed) root.report("",false)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Aplikacje mogą odczytać dane sezonu, kalendarz, listę startową i grupy KO oraz przesłać je dostawcy usługi.")
                        color: Theme.muted
                        font.family: Theme.bodyFamily
                        font.pointSize: Theme.body
                        wrapMode: Text.WordWrap
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: root.more ? qsTr("Inne aplikacje") : qsTr("Dodaj Sj.Sim do aplikacji")
                    color: Theme.ink
                    font.family: Theme.bodyFamily
                    font.pointSize: Theme.body
                    font.bold: true
                }
                SButton {
                    dense: true; quiet: true
                    text: root.more ? qsTr("Wróć") : qsTr("Inne aplikacje")
                    enabled: !root.busy
                    onClicked: {root.more = !root.more;root.report("",false)}
                }
            }
            Repeater {
                model: root.more ? root.apps.slice(2) : root.apps.slice(0,2)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: modelData.name
                            font.family: Theme.bodyFamily
                            font.pointSize: Theme.body
                            color: Theme.ink
                        }
                        Text {
                            visible: !!root.added[modelData.key]
                            text: qsTr("Dodano")
                            color: Theme.success
                            font.pointSize: Theme.body
                            font.family: Theme.bodyFamily
                            font.bold: true
                        }
                        SButton {
                            dense: true
                            objectName: "mcpAdd_"+modelData.key
                            visible: !root.added[modelData.key]
                            enabled: !root.busy
                            text: root.busy===modelData.key ? qsTr("Dodawanie…") : qsTr("Dodaj")
                            Accessible.name: qsTr("Dodaj Sj.Sim do %1").arg(modelData.name)
                            onClicked: {root.busy=modelData.key; mcpDialog.install(modelData.key)}
                        }
                    }
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
            SButton {
                visible: root.more
                dense: true
                text: qsTr("Kopiuj konfigurację MCP (JSON)")
                hint: qsTr("Dla aplikacji, które uruchamiają lokalny serwer MCP przez stdio.")
                onClicked: {mcpDialog.copyConfig();root.report(qsTr("Wklej konfigurację w ustawieniach połączeń swojej aplikacji."),false)}
            }
            Text {
                Layout.fillWidth: true
                visible: text.length>0
                text: root.message || (root.more ? "" : qsTr("W ChatGPT wybierz tryb Codex. Zwykły czat nie ma dostępu do gry."))
                color: root.failed ? Theme.danger : Theme.muted
                font.family: Theme.bodyFamily
                font.pointSize: Theme.body
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            SButton {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Gotowe")
                primary: true
                onClicked: mcpDialog.reject()
            }
        }
    }
    Flickable {
        visible: root.guide
        anchors.fill: parent
        anchors.margins: 20
        clip: true
        contentWidth: width
        contentHeight: guideContent.height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: guideContent
            width: root.width - 48
            spacing: 15
            Text {
                text: qsTr("Jak działa MCP?")
                font.family: Theme.displayFamily
                font.pointSize: Theme.heading
                font.weight: Theme.displayWeight
                color: Theme.ink
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("MCP łączy czat z grą. Aplikacja może sprawdzić dane i zaproponować zmiany bez kopiowania plików.")
                font.family: Theme.bodyFamily
                font.pointSize: Theme.body
                color: Theme.ink
                wrapMode: Text.WordWrap
            }
            Repeater {
                model: [
                    [qsTr("Dodaj grę raz"),qsTr("Wybierz aplikację na tym komputerze i kliknij „Dodaj”. Uruchom ją ponownie. W ChatGPT przejdź do Codexa.")],
                    [qsTr("Włącz dostęp w Sj.Simie"),qsTr("Włącz udostępnianie i otwórz przegląd sezonu, kalendarz, listę startową lub grupy KO. Po zamknięciu gry dostęp wygaśnie.")],
                    [qsTr("Napisz w czacie"),qsTr("„Ułóż zaznaczonych skoczków alfabetycznie”. W grze sprawdź nową kolejność i wybierz „Zastosuj” lub „Odrzuć”.")]
                ]
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        implicitHeight: 28; implicitWidth: 28; radius: 14
                        color: Theme.selection
                        Text { anchors.centerIn: parent; text: index+1; font.bold: true; color: Theme.ink }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Text { text: modelData[0]; font.family: Theme.bodyFamily; font.pointSize: Theme.body; font.bold: true; color: Theme.ink }
                        Text {
                            Layout.fillWidth: true
                            text: modelData[1]
                            font.family: Theme.bodyFamily
                            font.pointSize: Theme.body
                            color: Theme.muted
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
            SButton { text: qsTr("Wróć do połączeń"); onClicked: root.guide=false }
        }
    }
}
