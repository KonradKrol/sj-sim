import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Side panel of the 3D window: how the competition goes on, how the picture looks and, outside
// competitions, trial jumps.
Pane {
    id: panel
    objectName: "jump3DPanel"
    property var scene
    property var trial
    property bool competition: true
    property bool jumpAllowed: true
    readonly property var values: trial.values
    signal closeRequested()
    signal helpRequested()
    signal jumpRequested()
    padding: 0
    background: Rectangle { color: Theme.surface; Rectangle { width: 1; height: parent.height; color: Theme.divider } }
    component SectionTitle: Label { color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    component GroupTitle: Label { color: Theme.muted; font.pointSize: Theme.caption; font.weight: Font.DemiBold; Layout.fillWidth: true; Layout.topMargin: Theme.dp(6); wrapMode: Text.WordWrap }
    component Divider: Rectangle { Layout.fillWidth: true; Layout.topMargin: Theme.dp(8); Layout.bottomMargin: Theme.dp(4); implicitHeight: 1; color: Theme.divider }
    component WindKey: Row {
        property color tint
        property string text
        spacing: Theme.dp(5)
        Rectangle { width: Theme.dp(18); height: Theme.dp(8); radius: Theme.dp(2); color: parent.tint; border.width: 1; border.color: Theme.outline; anchors.verticalCenter: parent.verticalCenter }
        Label { text: parent.text; color: Theme.muted; font.pointSize: Theme.caption-1 }
    }
    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: Theme.dp(14); Layout.bottomMargin: Theme.dp(6)
            Label { text: panel.competition ? qsTr("Ustawienia") : qsTr("Ustawienia 3D"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Theme.displayWeight; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            SButton { objectName: "jump3DPanelClose"; text: qsTr("Ukryj"); quiet: true; dense: true; font.pointSize: Theme.caption; onClicked: panel.closeRequested() }
        }
        ScrollView {
            id: scroll
            Layout.fillWidth: true; Layout.fillHeight: true
            contentWidth: availableWidth; clip: true
            leftPadding: Theme.dp(14); rightPadding: Theme.dp(14); bottomPadding: Theme.dp(14)
            ColumnLayout {
                width: scroll.availableWidth; spacing: Theme.dp(8)
                SectionTitle { visible: panel.competition; text: qsTr("Konkurs") }
                Loader { active: panel.competition; visible: active; Layout.fillWidth: true; sourceComponent: Component { Jump3DContest {} } }
                Divider { visible: panel.competition }
                SectionTitle { text: qsTr("Skocznia i pogoda") }
                Jump3DSurroundings { Layout.fillWidth: true; scene: panel.scene; sceneries: panel.trial.sceneries }
                Divider {}
                SectionTitle { text: qsTr("Obraz") }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Jakość obrazu"); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true }
                    HelpDot { explanation: qsTr("Wyższy poziom ma dokładniejsze cienie, światło i śnieg. Na każdym poziomie ostrość tła dopasowuje się do karty graficznej, żeby ruch był płynny. Płynna obniża też rozdzielczość obrazu.") }
                }
                SChoice { objectName: "jump3DQuality"; Layout.fillWidth: true; model: [qsTr("Płynna"),qsTr("Wyraźna"),qsTr("Wysoka"),qsTr("Najwyższa")]; currentIndex: panel.scene.quality; Accessible.name: qsTr("Jakość obrazu"); onActivated: function(index){panel.scene.quality=index} }
                Label { objectName: "jump3DMeasured"; visible: !panel.competition && panel.scene.framesPerSecond>0; text: qsTr("Teraz: %1 klatek na sekundę, %2 × %3 pikseli").arg(Math.round(panel.scene.framesPerSecond)).arg(panel.scene.pictureSize.width).arg(panel.scene.pictureSize.height); color: Theme.muted; font.pointSize: Theme.caption-1; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                SCheck { objectName: "jump3DBlur"; text: qsTr("Rozmycie tła w ruchu"); checked: panel.scene.motionBlur; Layout.fillWidth: true; onClicked: panel.scene.motionBlur=checked }
                SCheck { objectName: "jump3DConditionsShown"; text: qsTr("Pokazuj wiatr i potrzebną odległość"); checked: panel.scene.conditionsShown; Layout.fillWidth: true; onClicked: panel.scene.conditionsShown=checked }
                SCheck { objectName: "jump3DTrails"; text: qsTr("Pokazuj smugi wiatru"); checked: panel.scene.windTrails; Layout.fillWidth: true; onClicked: panel.scene.windTrails=checked }
                Flow {
                    visible: panel.scene.windTrails
                    Layout.fillWidth: true; spacing: Theme.dp(12)
                    WindKey { tint: "#c6ec62"; text: qsTr("pod narty") }
                    WindKey { tint: "#ff7f6b"; text: qsTr("w plecy") }
                    WindKey { tint: "#9fd4ff"; text: qsTr("boczny") }
                }
                Divider {}
                SectionTitle { text: qsTr("Powtórka") }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Sposób pokazania"); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true }
                    HelpDot { explanation: qsTr("Telewizyjne powtórki dzielą skok na kilka ujęć i zwalniają wybicie oraz lądowanie. Klasyczna: odbicie z belki, wybicie z boku, lot i lądowanie. Zbliżenia: bardzo wolne wybicie i lądowanie z bliska, lot zza skoczka. Długi obiektyw: jedno ujęcie z wieży przez cały skok. Zwykłe kamery: skok jeszcze raz, tak jak był pokazany.") }
                }
                SChoice { objectName: "jump3DReplayStyle"; Layout.fillWidth: true; model: [qsTr("Klasyczna telewizyjna"),qsTr("Zbliżenia w zwolnionym tempie"),qsTr("Długi obiektyw z wieży"),qsTr("Zwykłe kamery")]; currentIndex: panel.scene.replayStyle; Accessible.name: qsTr("Sposób pokazania powtórki"); onActivated: function(index){panel.scene.replayStyle=index} }
                SCheck { objectName: "jump3DAutoReplay"; text: qsTr("Pokazuj powtórkę po każdym skoku"); checked: panel.scene.autoReplay; Layout.fillWidth: true; onClicked: panel.scene.autoReplay=checked }
                Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pointSize: Theme.caption; text: qsTr("Powtórkę włączysz też klawiszem R albo P.") }
                SButton { objectName: "jump3DKeys"; text: qsTr("Wszystkie klawisze (H)"); dense: true; onClicked: panel.helpRequested() }
                Divider {}
                SectionTitle { text: qsTr("Kibice") }
                Jump3DSlider {
                    controlName: "jump3DCrowd"; Layout.fillWidth: true
                    caption: qsTr("Liczba kibiców"); step: 5; value: panel.scene.crowd
                    reading: panel.scene.crowd===0 ? qsTr("puste trybuny") : panel.scene.spectators>0 ? qsTr("około %1").arg(rounded(panel.scene.spectators)) : ""
                    lowLabel: qsTr("Pusto"); highLabel: qsTr("Tłumy")
                    function rounded(count) {const unit=count<200 ? 10 : count<2000 ? 50 : 100;return String(Math.max(unit,Math.round(count/unit)*unit)).replace(/\B(?=(\d{3})+$)/g,"\u00a0")}
                    onCommitted: panel.scene.crowd=value
                }
                SCheck { objectName: "jump3DCrowdByContest"; text: qsTr("Dobieraj liczbę do zawodów"); checked: panel.scene.crowdByContest; Layout.fillWidth: true; onClicked: panel.scene.crowdByContest=checked }
                Label { visible: panel.scene.crowdByContest; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Zależy od kraju, wielkości skoczni i rangi: na treningach jest mniej osób niż na konkursie."); color: Theme.muted; font.pointSize: Theme.caption }
                Divider {}
                SectionTitle { text: qsTr("Dźwięk") }
                Jump3DSlider {
                    controlName: "jump3DJumperVolume"; Layout.fillWidth: true
                    caption: qsTr("Głośność skoczka"); unit: "%"; step: 5; value: panel.scene.jumperVolume
                    reading: value===0 ? qsTr("wyciszony") : ""
                    onCommitted: panel.scene.jumperVolume=value
                }
                Jump3DSlider {
                    controlName: "jump3DCrowdVolume"; Layout.fillWidth: true
                    caption: qsTr("Głośność kibiców"); unit: "%"; step: 5; value: panel.scene.crowdVolume
                    reading: value===0 ? qsTr("wyciszeni") : ""
                    onCommitted: panel.scene.crowdVolume=value
                }
                Jump3DSlider {
                    controlName: "jump3DWeatherVolume"; Layout.fillWidth: true
                    caption: qsTr("Głośność pogody"); unit: "%"; step: 5; value: panel.scene.weatherVolume
                    reading: value===0 ? qsTr("wyciszona") : ""
                    onCommitted: panel.scene.weatherVolume=value
                }
                Label { objectName: "jump3DSoundNote"; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: panel.scene.soundMissing ? qsTr("Nie znaleziono głośników ani słuchawek, więc nic nie słychać.") : qsTr("Skoczek to szum nart, lot, lądowanie i hamowanie. Pogoda to wiatr na skoczni, flagi, deszcz i śnieg. Klawisz M wycisza i przywraca cały dźwięk."); color: Theme.muted; font.pointSize: Theme.caption }
                // Trial jumps belong to the playground outside competitions.
                ColumnLayout {
                    visible: !panel.competition
                    Layout.fillWidth: true; spacing: Theme.dp(8)
                    Divider {}
                    SectionTitle { text: qsTr("Skok próbny") }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Skocznia"); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true }
                        HelpDot { explanation: qsTr("Kształt skoczni pochodzi z certyfikatu FIS. Wyjątki: Vikersund HS225 i Akureyri HS300 odtworzono z plików skoczni do DSJ4, a Ironwood HS180 i Predazzo HS104 (K95) z danych archiwalnych i norm budowy skoczni.") }
                    }
                    SChoice { objectName: "jump3DHill"; Layout.fillWidth: true; searchable: true; model: panel.trial.hills; currentIndex: panel.values.hill; Accessible.name: qsTr("Skocznia"); onActivated: function(index){panel.trial.set("hill",index);if(!panel.competition)panel.trial.showHill(panel.scene)} }
                    Label { text: qsTr("Zawodnik"); color: Theme.ink; font.pointSize: Theme.caption }
                    SChoice { objectName: "jump3DAthlete"; Layout.fillWidth: true; searchable: true; model: panel.trial.athletes; currentIndex: panel.values.athlete; Accessible.name: qsTr("Zawodnik"); onActivated: function(index){panel.trial.set("athlete",index)} }
                    Label { text: qsTr("Rodzaj skoku"); color: Theme.ink; font.pointSize: Theme.caption }
                    SChoice { objectName: "jump3DEvent"; Layout.fillWidth: true; model: [qsTr("Trening"),qsTr("Konkurs")]; currentIndex: panel.values.contest; Accessible.name: qsTr("Rodzaj skoku"); onActivated: function(index){panel.trial.set("contest",index)} }
                    Label { objectName: "jump3DEventNote"; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pointSize: Theme.caption; text: panel.values.contest ? qsTr("Skoczek walczy o noty: zwykle ląduje telemarkiem i cieszy się z dobrego skoku.") : qsTr("Noty się nie liczą: skoczek ląduje na luzie, zwykle na dwie nogi.") }
                    Jump3DSlider { controlName: "jump3DOverall"; Layout.fillWidth: true; caption: qsTr("Umiejętności"); minimum: 1; value: panel.values.overall; onCommitted: panel.trial.set("overall",value) }
                    Jump3DSlider { Layout.fillWidth: true; caption: qsTr("Forma"); minimum: 1; value: panel.values.form; onCommitted: panel.trial.set("form",value) }
                    Jump3DSlider { Layout.fillWidth: true; caption: qsTr("Lądowanie"); maximum: 4; value: panel.values.landing; onCommitted: panel.trial.set("landing",value) }
                    Jump3DSlider { controlName: "jump3DHeight"; Layout.fillWidth: true; caption: qsTr("Wzrost"); unit: " cm"; minimum: 150; maximum: 205; value: panel.values.height; onCommitted: panel.trial.set("height",value) }
                    Label { text: qsTr("Pozycja na najeździe"); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    SChoice { id: inrun; objectName: "jump3DInrun"; Layout.fillWidth: true; model: [qsTr("Klasyczna"),qsTr("Zwarta"),qsTr("Dłonie wysoko"),qsTr("Szerokie ramiona"),qsTr("Głęboki przysiad")]; currentIndex: panel.values.inrun; Accessible.name: qsTr("Pozycja na najeździe"); onActivated: function(index){panel.trial.set("inrun",index)} }
                    Label { objectName: "jump3DInrunNote"; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pointSize: Theme.caption; text: [qsTr("Wyprostowane ręce wzdłuż tułowia."),qsTr("Ręce zgięte, dłonie na plecach."),qsTr("Dłonie uniesione nad plecami."),qsTr("Łokcie daleko od tułowia."),qsTr("Nisko nad nartami, jedna ręka odstawiona.")][inrun.currentIndex] || "" }
                    Label { text: qsTr("Noga z przodu w telemarku"); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    SChoice { objectName: "jump3DFoot"; Layout.fillWidth: true; model: [qsTr("Lewa"),qsTr("Prawa")]; currentIndex: panel.values.leadFoot; Accessible.name: qsTr("Noga z przodu w telemarku"); onActivated: function(index){panel.trial.set("leadFoot",index)} }
                    GroupTitle { text: qsTr("Styl lotu") }
                    Jump3DSlider { controlName: "jump3DParallel"; Layout.fillWidth: true; caption: qsTr("Ułożenie nart"); lowLabel: qsTr("styl V"); highLabel: qsTr("styl H (równolegle)"); showValue: false; value: panel.values.parallelSkis; onCommitted: panel.trial.set("parallelSkis",value) }
                    Jump3DSlider { controlName: "jump3DSpread"; Layout.fillWidth: true; caption: qsTr("Rozstaw nart"); lowLabel: qsTr("wąski"); highLabel: qsTr("szeroki"); showValue: false; value: panel.values.skiSpread; onCommitted: panel.trial.set("skiSpread",value) }
                    Jump3DSlider { Layout.fillWidth: true; caption: qsTr("Chwianie w locie"); lowLabel: qsTr("spokojny lot"); highLabel: qsTr("niespokojny lot"); showValue: false; value: panel.values.wobble; onCommitted: panel.trial.set("wobble",value) }
                    Jump3DSlider { Layout.fillWidth: true; caption: qsTr("Pochylenie"); lowLabel: qsTr("wyprostowany"); highLabel: qsTr("płasko nad nartami"); showValue: false; value: panel.values.forwardLean; onCommitted: panel.trial.set("forwardLean",value) }
                    Jump3DSlider { Layout.fillWidth: true; caption: qsTr("Wysokość lotu"); lowLabel: qsTr("nisko"); highLabel: qsTr("wysoko"); showValue: false; value: panel.values.flightHeight; onCommitted: panel.trial.set("flightHeight",value) }
                    Jump3DSlider { controlName: "jump3DAsymmetry"; Layout.fillWidth: true; caption: qsTr("Asymetria: w którą stronę ucieka"); lowLabel: qsTr("w lewo"); highLabel: qsTr("w prawo"); showValue: false; minimum: -100; maximum: 100; centred: true; value: panel.values.asymmetry; onCommitted: panel.trial.set("asymmetry",value) }
                    GroupTitle { text: qsTr("Wiatr") }
                    SCheck { objectName: "jump3DRandomWind"; text: qsTr("Losuj warunki przed każdym skokiem"); checked: !!panel.values.randomWind; Layout.fillWidth: true; onClicked: panel.trial.set("randomWind",checked) }
                    ColumnLayout {
                        id: wind
                        objectName: "jump3DWind"
                        readonly property var backend: panel.trial.weather
                        readonly property var conditions: backend.values
                        property bool tuning: false
                        visible: !panel.values.randomWind
                        Layout.fillWidth: true; spacing: Theme.dp(8)
                        SChoice {
                            objectName: "jump3DScenario"; Layout.fillWidth: true
                            readonly property bool named: wind.conditions.preset>=0 && !wind.conditions.modified
                            model: [wind.conditions.modified ? qsTr("Własne warunki") : qsTr("Wylosowane warunki")].concat(wind.backend.presets)
                            currentIndex: named ? wind.conditions.preset+1 : 0
                            Accessible.name: qsTr("Scenariusz wiatru")
                            onActivated: function(index){if(index>0)wind.backend.applyPreset(index-1);else if(named)wind.backend.suggest()}
                        }
                        WindSlopePreview {
                            Layout.fillWidth: true; compact: true
                            samples: wind.backend.basePreview; backend: wind.backend
                            onSelectedStationChanged: if(selectedStation>=0)wind.tuning=false
                            id: windGraph
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: Theme.dp(8)
                            SButton { objectName: "jump3DWindTuning"; Layout.fillWidth: true; dense: true; font.pointSize: Theme.caption; text: wind.tuning ? qsTr("Ukryj dostosowanie") : qsTr("Dostosuj wiatr"); onClicked: {if(!wind.tuning)windGraph.selectedStation=-1;wind.tuning=!wind.tuning} }
                            SButton { objectName: "jump3DWindReroll"; Layout.fillWidth: true; quiet: true; dense: true; font.pointSize: Theme.caption; text: qsTr("Losuj ponownie"); hint: qsTr("Nowy wariant wybranych warunków."); onClicked: wind.backend.reroll() }
                        }
                        Loader {
                            active: wind.tuning && wind.visible; visible: active
                            Layout.fillWidth: true
                            Layout.preferredHeight: status===Loader.Ready && item ? item.implicitHeight : 0
                            sourceComponent: Component { WeatherTuning { backend: wind.backend; viewportWidth: scroll.availableWidth } }
                        }
                    }
                    GroupTitle { text: qsTr("Belka i linie na śniegu") }
                    SCheck { objectName: "jump3DAutoGate"; text: qsTr("Dobieraj belkę automatycznie"); checked: !!panel.values.autoGate; Layout.fillWidth: true; onClicked: panel.trial.set("autoGate",checked) }
                    RowLayout {
                        visible: !!panel.values.autoGate
                        Layout.fillWidth: true
                        Label { objectName: "jump3DGateChosen"; text: panel.values.randomWind ? qsTr("Belka zostanie dobrana po wylosowaniu wiatru.") : qsTr("Dobrana belka: %1").arg(panel.values.gate); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        HelpDot { explanation: qsTr("Najwyższa belka, z której ten zawodnik przy tym wietrze ląduje tuż przed rozmiarem skoczni. Ta sama zasada działa przed konkursem.") }
                    }
                    Jump3DSlider { controlName: "jump3DGate"; visible: !panel.values.autoGate; Layout.fillWidth: true; caption: qsTr("Belka"); minimum: 1; maximum: panel.values.gates || 30; value: panel.values.gate; onCommitted: panel.trial.set("gate",value) }
                    SCheck { objectName: "jump3DBeat"; text: qsTr("Zielona linia: do prowadzenia"); checked: !!panel.values.beatShown; Layout.fillWidth: true; onClicked: panel.trial.set("beatShown",checked) }
                    Jump3DSlider { visible: !!panel.values.beatShown; Layout.fillWidth: true; caption: qsTr("Odległość"); unit: " m"; decimals: 1; step: .5; minimum: 10; maximum: panel.values.longest || 150; value: panel.values.toBeat; onCommitted: panel.trial.set("toBeat",value) }
                    SCheck { objectName: "jump3DAdvance"; text: qsTr("Ciemna linia: do awansu"); checked: !!panel.values.advanceShown; Layout.fillWidth: true; onClicked: panel.trial.set("advanceShown",checked) }
                    Jump3DSlider { visible: !!panel.values.advanceShown; Layout.fillWidth: true; caption: qsTr("Odległość"); unit: " m"; decimals: 1; step: .5; minimum: 10; maximum: panel.values.longest || 150; value: panel.values.toAdvance; onCommitted: panel.trial.set("toAdvance",value) }
                    GroupTitle { text: qsTr("Wygląd skoczka") }
                    Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pointSize: Theme.caption; text: qsTr("Tylko w skokach próbnych. Kliknij próbkę, żeby wybrać kolor, albo wpisz kod HEX. Boki kasku mają kolor rękawów.") }
                    ColumnLayout {
                        id: look
                        objectName: "jump3DOutfit"
                        property string opened: ""
                        Layout.fillWidth: true; spacing: Theme.dp(6)
                        Repeater {
                            model: [
                                {key:"skis",name:qsTr("Narty")},
                                {key:"boots",name:qsTr("Buty")},{key:"straps",name:qsTr("Paski butów")},
                                {key:"legs",name:qsTr("Nogawki kombinezonu")},{key:"sleeves",name:qsTr("Rękawy i góra kombinezonu")},
                                {key:"gloves",name:qsTr("Rękawiczki")},{key:"helmet",name:qsTr("Kask")}
                            ]
                            delegate: Jump3DColour {
                                Layout.fillWidth: true
                                controlName: "jump3DColour_"+modelData.key
                                caption: modelData.name
                                value: panel.values["outfit."+modelData.key] || "#000000"
                                open: look.opened===modelData.key
                                onToggled: look.opened=open ? "" : modelData.key
                                onCommitted: function(value){panel.trial.set("outfit."+modelData.key,value)}
                            }
                        }
                    }
                    SButton { objectName: "jump3DOutfitReset"; text: qsTr("Przywróć kolory"); quiet: true; dense: true; font.pointSize: Theme.caption; onClicked: {look.opened="";panel.trial.resetOutfit()} }
                    Divider {}
                    SButton { objectName: "jump3DReset"; text: qsTr("Przywróć domyślne"); hint: qsTr("Ustawienia skoku próbnego bez kolorów skoczka."); quiet: true; dense: true; font.pointSize: Theme.caption; onClicked: panel.trial.reset() }
                }
            }
        }
        Rectangle { visible: !panel.competition; Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
        SButton {
            objectName: "jump3DTrialJump"
            visible: !panel.competition
            text: qsTr("Oddaj skok próbny")
            Layout.fillWidth: true; Layout.margins: Theme.dp(12)
            primary: true; dense: true; font.pointSize: Theme.body
            implicitHeight: Math.max(Theme.dp(38),Theme.bodyMetrics.height+Theme.dp(12))
            enabled: panel.jumpAllowed
            onClicked: panel.jumpRequested()
        }
    }
}
