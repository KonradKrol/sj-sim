import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ColumnLayout {
    id: editor
    property var backend
    property int viewMode: 1
    property bool appearanceOpen: false
    readonly property string selectedProfileId: backend.profile.id || ""
    ChangeFeedback { id: recordFeedback; objectName: "athleteRecordFeedback"; target: editor; trigger: editor.selectedProfileId; duration: Theme.motion*2 }
    spacing: Theme.dp(8)
    SectionTabs {
        optionNamePrefix: "athleteProfileTab"
        Layout.fillWidth: true
        options: [qsTr("Profil"),qsTr("Styl i wygląd")]
        currentIndex: editor.appearanceOpen ? 1 : 0
        onSelected: function(index) {editor.appearanceOpen=index===1}
    }
    ScrollView {
        id: scroll
        objectName: "athleteEditorScroll"
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
        contentWidth: availableWidth; clip: true
        onWidthChanged: contentItem.contentX=0
        Loader {
            opacity: 0.7+recordFeedback.progress*0.3
            width: scroll.availableWidth
            sourceComponent: editor.appearanceOpen ? appearanceEditor : [medals,patches,tokens,collector,character][editor.viewMode]
            onLoaded: scroll.contentItem.contentY=0
        }
    }
    Component { id: appearanceEditor; AthleteAppearanceEditor { backend: editor.backend; profiles: editor.backend.profiles } }
    Component { id: medals; AthleteMedals { backend: editor.backend } }
    Component { id: patches; AthletePatches { backend: editor.backend } }
    Component { id: tokens; AthleteTokens { backend: editor.backend } }
    Component { id: collector; AthleteCollector { backend: editor.backend } }
    Component { id: character; AthleteCharacter { backend: editor.backend } }
}
