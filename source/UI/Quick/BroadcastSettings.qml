import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Everything that can be chosen about the previews and the results of the 3D view. On the left how the
// programme goes, on the right what it consists of, with a small screen that shows it at once.
Popup {
    id: panel
    objectName: "broadcastSettings"
    parent: Overlay.overlay
    modal: true; focus: true
    width: Math.min(Theme.dp(1360),parent ? parent.width-Theme.dp(32) : Theme.dp(1000))
    height: Math.min(Theme.dp(1010),parent ? parent.height-Theme.dp(32) : Theme.dp(700))
    x: parent ? Math.round((parent.width-width)/2) : 0
    y: parent ? Math.round((parent.height-height)/2) : 0
    padding: Theme.dp(20)
    closePolicy: Popup.CloseOnEscape
    enter: PopupFade {}
    exit: PopupFade { leaving: true }
    readonly property var plan: appearance.broadcastPlan
    readonly property var parts: ["before","between","ending"]
    property int chosen: 0
    readonly property string part: parts[chosen]
    readonly property bool partShown: part==="before" ? appearance.broadcastPreview : appearance.broadcastResults
    readonly property bool wide: availableWidth>=Theme.dp(940)
    // Name and explanation of every card, in the order of the programme.
    readonly property var cards: ({
        before: [
            ["hill",qsTr("Skocznia"),qsTr("Punkt K, rozmiar, rekord, rozbieg i dzisiejsza belka.")],
            ["weather",qsTr("Wiatr i belka"),qsTr("Wiatr w liczbach i słowami: komu pomaga, a komu przeszkadza.")],
            ["calendar",qsTr("Skąd i dokąd"),qsTr("Ostatnie konkursy ze zwycięzcami i następne w kalendarzu.")],
            ["last",qsTr("Ostatni konkurs"),qsTr("Najlepsi z poprzedniego konkursu sezonu.")],
            ["table",qsTr("Klasyfikacja"),qsTr("Stan pierwszej klasyfikacji kalendarza z liderem.")],
            ["battles",qsTr("Walka w klasyfikacji"),qsTr("Kto walczy o które miejsce. Pokazuje się tylko wtedy, gdy jest o co walczyć.")],
            ["qualification",qsTr("Kwalifikacje i treningi"),qsTr("Najlepsi z wcześniejszych skoków na tej skoczni.")],
            ["favourite",qsTr("Faworyt"),qsTr("Kto ma największe szanse i co za nim przemawia.")],
            ["watch",qsTr("Kogo warto obserwować"),qsTr("Zawodnik, który skacze coraz lepiej.")],
            ["facts",qsTr("Ciekawostki"),qsTr("Serie, jubileusze, porównania i rekordy z wyników. Ile ich jest, ustawiasz obok.")],
            ["power",qsTr("Siła w liczbach"),qsTr("Punkty na skok względem najlepszych w ostatnich konkursach.")],
            ["odds",qsTr("Kursy na dziś"),qsTr("Kursy na zwycięstwo i podium oraz dwa nietypowe. Tylko do oglądania.")],
            ["starters",qsTr("Lista startowa"),qsTr("Numery i kraje, w konkursie drużynowym składy, a w parach pary.")]],
        between: [
            ["break.results",qsTr("Wyniki po serii"),qsTr("Cała tabela ze zmianami miejsc.")],
            ["break.rise",qsTr("Największy awans"),qsTr("Kto najbardziej poprawił miejsce w ostatniej serii.")],
            ["break.facts",qsTr("Ciekawostki"),qsTr("Co zwraca uwagę w wynikach tej serii.")]],
        ending: [
            ["end.results",qsTr("Wyniki końcowe"),qsTr("Cała tabela ze zmianami miejsc.")],
            ["end.rise",qsTr("Największy awans"),qsTr("Kto najbardziej poprawił miejsce w ostatniej serii.")],
            ["end.facts",qsTr("Ciekawostki"),qsTr("Najciekawsze wyniki i liczby dnia.")],
            ["end.tables",qsTr("Klasyfikacje po konkursie"),qsTr("Wszystkie klasyfikacje, do których liczy się konkurs, ze zmianami miejsc.")],
            ["end.odds",qsTr("Co z kursami"),qsTr("Które kursy z zapowiedzi się sprawdziły.")],
            ["end.next",qsTr("Następny przystanek"),qsTr("Gdzie i kiedy jest następny konkurs.")]]
    })
    function nameOf(slot) {
        const all=cards.before.concat(cards.between,cards.ending)
        for(let i=0;i<all.length;++i)if(all[i][0]===slot)return all[i][1]
        return slot==="field" ? qsTr("Kto przejdzie dalej") : qsTr("Tytuł")
    }
    function lasting(seconds) {
        const all=Math.round(seconds/5)*5
        return all<60 ? qsTr("około %1 s").arg(Math.max(5,all)) : all%60 ? qsTr("około %1 min %2 s").arg(Math.floor(all/60)).arg(all%60) : qsTr("około %1 min").arg(all/60)
    }
    property string wanted: ""        // a card that has just been switched on is shown at once
    property string seen: ""          // the settings that the small screen shows
    function reload() {
        const now=JSON.stringify([part,appearance.broadcastMode,plan.cards,plan.tempo,plan.curious,plan.prices,appearance.broadcastWhole,navigation ? navigation.localeName : ""])
        if(now===seen)return
        const before=screen.slide && seen.length ? String(screen.card.slot || "") : "",other=seen.indexOf("[\""+part+"\"")!==0
        seen=now;screen.start(part,ui.broadcastSample(part))
        const slot=wanted.length ? wanted : other ? "" : before
        wanted=""
        for(let i=1;slot.length && i<screen.slides.length;++i)if(screen.slides[i].card.slot===slot){screen.turnTo(i);break}
    }
    onPartChanged: later.restart()
    onAboutToShow: later.restart()
    onClosed: screen.close()
    Connections { target: appearance; function onChanged() {later.restart()} }
    Timer { id: later; interval: 30; onTriggered: if(panel.visible)panel.reload() }

    component Title: Label { color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    component Note: Label { color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    component Check: SCheck { Layout.fillWidth: true; Layout.preferredHeight: Math.max(28,Theme.dp(38)) }
    // One of a few values that lie beside each other.
    component Segments: Rectangle {
        id: segments
        property var options: []
        property int current: 0
        property string name
        signal chosen(int index)
        implicitHeight: Theme.dp(40); Layout.fillWidth: true
        radius: Theme.controlRadius; color: Theme.raised
        Accessible.role: Accessible.Grouping; Accessible.name: name
        Rectangle {
            width: (parent.width-Theme.dp(6))/Math.max(1,segments.options.length); height: parent.height-Theme.dp(6)
            x: Theme.dp(3)+width*segments.current; y: Theme.dp(3); radius: Theme.controlRadius*.8; color: Theme.dark ? Theme.accent : Theme.stadium // seen well on both backgrounds
            Behavior on x { NumberAnimation { duration: Theme.motion; easing.type: Easing.OutCubic } }
        }
        Row {
            anchors { fill: parent; margins: Theme.dp(3) }
            Repeater {
                model: segments.options
                AbstractButton {
                    id: option
                    required property var modelData
                    required property int index
                    readonly property bool selected: index===segments.current
                    width: parent.width/Math.max(1,segments.options.length); height: parent.height
                    text: modelData; hoverEnabled: true
                    Accessible.role: Accessible.RadioButton; Accessible.name: segments.name+": "+text; Accessible.checked: selected
                    contentItem: Label { text: option.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; color: option.selected ? (Theme.dark ? Theme.accentText : Theme.snow) : option.hovered ? Theme.accent : Theme.ink; font.pointSize: Theme.body; font.weight: option.selected ? Font.Bold : Font.Medium }
                    background: Rectangle { color: "transparent"; radius: Theme.controlRadius*.8; border.width: option.visualFocus ? Theme.focusBorder : 0; border.color: Theme.accent }
                    onClicked: segments.chosen(index)
                }
            }
        }
    }
    // Something that is there or not; a set of them is read at a glance.
    component Chip: AbstractButton {
        id: chip
        property bool on: false
        property bool live: false     // seen on the small screen now
        property string hint: ""
        hoverEnabled: true
        implicitHeight: Theme.dp(36); implicitWidth: contentItem.implicitWidth+Theme.dp(24)
        leftPadding: Theme.dp(11); rightPadding: Theme.dp(13)
        Accessible.role: Accessible.CheckBox; Accessible.name: text; Accessible.description: hint; Accessible.checked: on
        ToolTip.visible: hovered && hint.length>0; ToolTip.text: hint; ToolTip.delay: 500; ToolTip.timeout: 8000
        contentItem: Row {
            spacing: Theme.dp(7)
            Label { anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(13); horizontalAlignment: Text.AlignHCenter; text: chip.on ? "✓" : "+"; color: chip.on ? Theme.accent : Theme.muted; font.pointSize: Theme.body; font.weight: Font.Bold }
            Label { anchors.verticalCenter: parent.verticalCenter; text: chip.text; color: chip.on ? Theme.ink : Theme.muted; font.pointSize: Theme.body; font.weight: chip.on ? Font.DemiBold : Font.Normal }
        }
        background: Rectangle {
            radius: height/2; color: chip.on ? Theme.selection : chip.hovered ? Theme.raised : "transparent"
            border.width: chip.visualFocus || chip.live ? Theme.focusBorder : 1; border.color: chip.visualFocus || chip.live ? Theme.accent : chip.on ? "transparent" : Theme.outline
            opacity: chip.on || chip.hovered ? 1 : .8
            Behavior on color { ColorAnimation { duration: Theme.motion } }
        }
    }
    component Style: AbstractButton {
        id: look
        property int number: 0
        property string note
        property string time
        property var bars: []
        readonly property bool selected: appearance.broadcastMode===number
        readonly property color fill: Theme.dark ? Theme.accent : Theme.stadium
        readonly property color ink: selected ? (Theme.dark ? Theme.accentText : Theme.snow) : Theme.ink
        readonly property color mark: Theme.dark ? Theme.accentText : Theme.signal // what stands out on the chosen one
        Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.fillHeight: true
        hoverEnabled: true; padding: Theme.dp(12)
        Accessible.role: Accessible.RadioButton; Accessible.name: text; Accessible.description: note+" "+time; Accessible.checked: selected
        background: Rectangle { radius: Theme.controlRadius; color: look.selected ? look.fill : look.hovered ? Theme.selection : Theme.raised; border.width: look.visualFocus ? Theme.focusBorder : 0; border.color: Theme.accent; Behavior on color { ColorAnimation { duration: Theme.motion } } }
        contentItem: ColumnLayout {
            spacing: Theme.dp(5)
            Row { // the programme drawn as its cards
                spacing: Theme.dp(2); Layout.bottomMargin: Theme.dp(3)
                Repeater { model: look.bars; Rectangle { required property var modelData; width: Theme.dp(modelData); height: Theme.dp(7); radius: Theme.dp(2); color: look.selected ? look.mark : Theme.accent; opacity: look.selected ? 1 : .55 } }
            }
            Label { text: look.text; color: look.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: look.note; color: look.selected ? (Theme.dark ? Theme.accentText : Theme.headerMuted) : Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; Layout.fillHeight: true; wrapMode: Text.WordWrap; verticalAlignment: Text.AlignTop }
            Label { text: look.time; color: look.selected ? look.mark : Theme.ink; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
        }
        onClicked: appearance.broadcastMode=number
    }

    background: Surface { fillColor: Theme.surface; edgeColor: Theme.outline; strokeWidth: 1 }
    contentItem: Item {
        RowLayout {
            id: head
            anchors { left: parent.left; right: parent.right; top: parent.top }
            spacing: Theme.dp(10)
            ColumnLayout {
                Layout.fillWidth: true; spacing: 0
                Label { text: qsTr("Zapowiedzi i wyniki TV"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.title; font.weight: Theme.displayWeight; Layout.fillWidth: true; elide: Text.ElideRight; Accessible.role: Accessible.Heading }
                Note { text: qsTr("Plansze w widoku 3D. Zmiany działają od razu i zostają zapamiętane.") }
            }
            SButton { objectName: "broadcastReset"; visible: !!panel.plan.own; quiet: true; text: qsTr("Przywróć domyślne"); hint: qsTr("Zwykłe plansze tego stylu, normalne tempo i ujęcia. Styl, dźwięk i przełączniki zostają."); onClicked: appearance.resetBroadcast() }
            SButton { objectName: "broadcastDone"; primary: true; text: qsTr("Gotowe"); onClicked: panel.close() }
        }
        Rectangle { id: rule; anchors { left: parent.left; right: parent.right; top: head.bottom; topMargin: Theme.dp(12) } height: 1; color: Theme.divider }
        ScrollView {
            id: scroll
            anchors { left: parent.left; right: parent.right; top: rule.bottom; topMargin: Theme.dp(14); bottom: parent.bottom }
            contentWidth: availableWidth; clip: true
            GridLayout {
                width: scroll.availableWidth
                columns: panel.wide ? 2 : 1; columnSpacing: Theme.dp(28); rowSpacing: Theme.dp(20)
                // How it goes.
                ColumnLayout {
                    Layout.row: panel.wide ? 0 : 1; Layout.column: 0
                    Layout.fillWidth: true; Layout.preferredWidth: panel.wide ? 46 : 1; Layout.alignment: Qt.AlignTop
                    spacing: Theme.dp(8)
                    Title { text: qsTr("Co pokazywać") }
                    Check { objectName: "broadcastPreviewSwitch"; text: qsTr("Zapowiedź przed zawodami"); checked: appearance.broadcastPreview; onClicked: appearance.broadcastPreview=checked }
                    Check { objectName: "broadcastResultsSwitch"; text: qsTr("Plansze w przerwach i po zawodach"); checked: appearance.broadcastResults; onClicked: appearance.broadcastResults=checked }
                    Flow {
                        Layout.fillWidth: true; spacing: Theme.dp(7)
                        enabled: appearance.broadcastPreview || appearance.broadcastResults; opacity: enabled ? 1 : .5
                        Repeater {
                            model: [["contest",qsTr("Konkursy")],["qualification",qsTr("Kwalifikacje")],["trial",qsTr("Serie próbne")],["training",qsTr("Treningi")]]
                            Chip { required property var modelData; objectName: "broadcastEvent-"+modelData[0]; text: modelData[1]; on: !!panel.plan.events[modelData[0]]; onClicked: appearance.switchBroadcast("events",modelData[0],!on) }
                        }
                    }
                    Title { text: qsTr("Styl"); Layout.topMargin: Theme.dp(10) }
                    RowLayout {
                        Layout.fillWidth: true; spacing: Theme.dp(8)
                        Style { objectName: "broadcastStyle-0"; number: 0; text: qsTr("Telewizyjna"); note: qsTr("Najważniejsze fakty i trochę ciekawostek."); time: qsTr("około 2 minut"); bars: [8,12,10,14,8,12,9,12,10] }
                        Style { objectName: "broadcastStyle-1"; number: 1; text: qsTr("Ze statystykami"); note: qsTr("To samo i więcej liczb: siła, serie, porównania."); time: qsTr("około 3 minut"); bars: [8,12,8,12,10,8,12,8,10,12,8,10,8] }
                        Style { objectName: "broadcastStyle-2"; number: 2; text: qsTr("Skrót"); note: qsTr("Pogoda, klasyfikacja, faworyt i lista startowa."); time: qsTr("około 30 sekund"); bars: [8,10,10,8] }
                    }
                    RowLayout {
                        Layout.fillWidth: true; Layout.topMargin: Theme.dp(10); spacing: Theme.dp(16)
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.preferredWidth: 1; spacing: Theme.dp(6)
                            Title { text: qsTr("Tempo") }
                            Segments { objectName: "broadcastTempo"; name: qsTr("Tempo"); options: [qsTr("Spokojne"),qsTr("Normalne"),qsTr("Szybkie")]; current: panel.plan.tempo; onChosen: function(index){appearance.setBroadcastPlan("tempo",index)} }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.preferredWidth: 1; spacing: Theme.dp(6)
                            Title { text: qsTr("Ciekawostki") }
                            Segments { objectName: "broadcastCurious"; name: qsTr("Ciekawostki"); options: [qsTr("Mniej"),qsTr("Normalnie"),qsTr("Więcej")]; current: panel.plan.curious; onChosen: function(index){appearance.setBroadcastPlan("curious",index)} }
                        }
                    }
                    Title { text: qsTr("Ujęcia specjalne w zapowiedzi"); Layout.topMargin: Theme.dp(10) }
                    Segments { objectName: "broadcastShots"; name: qsTr("Ujęcia specjalne w zapowiedzi"); options: [qsTr("Nigdy"),qsTr("Rzadko"),qsTr("Normalnie"),qsTr("Często")]; current: panel.plan.shots; onChosen: function(index){appearance.setBroadcastPlan("shots",index)} }
                    Flow {
                        Layout.fillWidth: true; spacing: Theme.dp(7)
                        enabled: panel.plan.shots>0; opacity: enabled ? 1 : .5
                        Repeater {
                            model: [["fans",qsTr("Kibice do kamery")],["forerunner",qsTr("Przedskoczek")],["eyes",qsTr("Z nart przedskoczka")],["tricks",qsTr("Triki drona")]]
                            Chip { required property var modelData; objectName: "broadcastShot-"+modelData[0]; text: modelData[1]; on: !!panel.plan.shotKinds[modelData[0]]; onClicked: appearance.switchBroadcast("shotKinds",modelData[0],!on) }
                        }
                    }
                    Title { text: qsTr("Dodatki"); Layout.topMargin: Theme.dp(10) }
                    Check { objectName: "broadcastPrices"; text: qsTr("Kursy przy faworycie i obserwowanym zawodniku"); checked: !!panel.plan.prices; onClicked: appearance.setBroadcastPlan("prices",checked) }
                    Check { objectName: "broadcastJingle"; text: qsTr("Dżingiel na wejściu i przy ważnych planszach"); checked: appearance.broadcastJingle; onClicked: appearance.broadcastJingle=checked }
                    Check { objectName: "broadcastWholeLists"; text: qsTr("Całe listy naraz zamiast po 10"); checked: appearance.broadcastWhole; onClicked: appearance.broadcastWhole=checked }
                }
                // What it consists of.
                ColumnLayout {
                    Layout.row: 0; Layout.column: panel.wide ? 1 : 0
                    Layout.fillWidth: true; Layout.preferredWidth: panel.wide ? 54 : 1; Layout.alignment: Qt.AlignTop
                    spacing: Theme.dp(10)
                    SectionTabs { objectName: "broadcastParts"; optionNamePrefix: "broadcastPart-"; Layout.fillWidth: true; options: [qsTr("Przed zawodami"),qsTr("W przerwie"),qsTr("Po zawodach")]; currentIndex: panel.chosen; onSelected: function(index){panel.chosen=index} }
                    Rectangle { // the small screen
                        id: television
                        Layout.fillWidth: true; Layout.preferredHeight: Math.min(width*9/16,panel.height*.5); radius: Theme.dp(6); color: "#0b1624"; clip: true
                        Image { anchors.fill: parent; source: "qrc:/ui/assets/broadcast/hill.jpg"; fillMode: Image.PreserveAspectCrop; opacity: panel.partShown ? 1 : .35; Accessible.ignored: true }
                        Item {
                            id: stage
                            width: Theme.dp(960); height: television.height/scale
                            scale: television.width/width; transformOrigin: Item.TopLeft
                            opacity: panel.partShown ? 1 : .25
                            Jump3DBroadcast { id: screen; objectName: "broadcastSample"; anchors { fill: parent; margins: Theme.dp(22) } sample: true }
                        }
                        Label { visible: !panel.partShown; anchors.centerIn: parent; text: qsTr("Wyłączone"); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Theme.displayWeight }
                        Rectangle {
                            anchors { right: parent.right; top: parent.top; margins: Theme.dp(8) }
                            width: tag.implicitWidth+Theme.dp(14); height: tag.implicitHeight+Theme.dp(6); radius: Theme.dp(4); color: Qt.rgba(0,0,0,.5)
                            Label { id: tag; anchors.centerIn: parent; text: qsTr("Podgląd na przykładowym sezonie"); color: Theme.snow; font.pointSize: Theme.caption-1 }
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: screen.next(); Accessible.role: Accessible.Button; Accessible.name: qsTr("Następna plansza") }
                    }
                    RowLayout { // the whole programme at a glance: every part is as long as its card
                        id: strip
                        objectName: "broadcastStrip"
                        Layout.fillWidth: true; Layout.fillHeight: false; Layout.preferredHeight: Theme.dp(16); Layout.maximumHeight: Theme.dp(16); spacing: Theme.dp(2)
                        Repeater {
                            model: screen.slides
                            Rectangle {
                                id: piece
                                required property var modelData
                                required property int index
                                readonly property bool now: index===screen.index
                                Layout.fillWidth: true; Layout.preferredWidth: Math.max(1,modelData.seconds*10); Layout.fillHeight: true
                                radius: Theme.dp(3); color: now ? Theme.track : pieceArea.containsMouse ? Theme.selection : Theme.raised
                                Rectangle { visible: piece.now; width: parent.width*screen.spent; height: parent.height; radius: parent.radius; color: Theme.accent }
                                Rectangle { visible: !piece.now && piece.index<screen.index; anchors.fill: parent; radius: parent.radius; color: Theme.accent; opacity: .35 }
                                MouseArea { id: pieceArea; anchors.fill: parent; anchors.margins: -Theme.dp(1); hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: screen.turnTo(piece.index) }
                                ToolTip.visible: pieceArea.containsMouse; ToolTip.delay: 200; ToolTip.text: panel.nameOf(modelData.card.slot || "")+(modelData.pages>1 ? " "+modelData.page+"/"+modelData.pages : "")
                                Accessible.role: Accessible.Button; Accessible.name: ToolTip.text
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: screen.slide ? panel.nameOf(screen.card.slot || "") : qsTr("Bez plansz"); color: Theme.ink; font.pointSize: Theme.body; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                        Label { objectName: "broadcastLength"; visible: screen.slides.length>0; text: qsTr("Plansze: %1").arg(screen.slides.length)+"  ·  "+panel.lasting(screen.slides.reduce(function(sum,slide){return sum+slide.seconds},0)); color: Theme.muted; font.pointSize: Theme.caption }
                    }
                    Title { text: qsTr("Plansze w tym stylu"); Layout.topMargin: Theme.dp(4) }
                    Flow {
                        Layout.fillWidth: true; spacing: Theme.dp(7)
                        enabled: panel.partShown; opacity: enabled ? 1 : .5
                        Repeater {
                            model: panel.cards[panel.part]
                            Chip {
                                required property var modelData
                                objectName: "broadcastCard-"+modelData[0]
                                text: modelData[1]; hint: modelData[2]; on: !!panel.plan.cards[modelData[0]]
                                live: on && !!screen.slide && screen.card.slot===modelData[0]
                                onClicked: {if(!on)panel.wanted=modelData[0];appearance.switchBroadcast("cards",modelData[0],!on)}
                            }
                        }
                    }
                    Note { text: panel.part==="before" ? qsTr("Kwalifikacje pokazują dodatkowo, ilu zawodników awansuje. Przed treningiem i serią próbną zapowiedź trwa kilka sekund.") : panel.part==="between" ? qsTr("Plansze po każdej serii oprócz ostatniej.") : qsTr("Po planszach jest ceremonia na podium.") }
                }
            }
        }
    }
}
