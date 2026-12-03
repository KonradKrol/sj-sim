import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import QtQuick.Layouts 1.15

ComboBox {
    id: control
    readonly property real optionHeight: Math.max(Theme.controlHeight,Theme.bodyMetrics.height+Theme.dp(12))
    property bool searchable: false
    property var optionEnabled: []
    property var optionImages: []
    property string searchPlaceholder: qsTr("Szukaj…")
    property string emptySearchText: qsTr("Brak wyników")
    readonly property var matches: popup.visible ? filterOptions() : []
    function filterOptions() {
        var entries = []
        var source = model
        var query = search.text.trim().toLocaleLowerCase()
        if (searchable) for (var i = 0; i < count; ++i) {
            var label = textAt(i)
            if (label.toLocaleLowerCase().indexOf(query) >= 0) entries.push({sourceIndex:i,label:label,image:optionImages[i] || ""})
        }
        return entries
    }
    function chooseMatch() {
        var options=popup.visible ? matches : filterOptions()
        if (choices.currentIndex < 0 || choices.currentIndex >= options.length) return
        var index = options[choices.currentIndex].sourceIndex
        if (optionEnabled.length>index && !optionEnabled[index]) return
        navigation.setChoiceIndex(control,index)
        popup.returnFocusOnClose=true
        activated(index)
        popup.close()
    }
    implicitHeight: Math.max(Theme.controlHeight,Theme.bodyMetrics.height+(Theme.compact ? 4 : 18))
    implicitWidth: 180
    font.pointSize: Theme.body
    topPadding: Theme.compact ? 2 : 6
    bottomPadding: topPadding
    leftPadding: Theme.compact ? 6 : 12
    rightPadding: Theme.compact ? 24 : 32
    hoverEnabled: true
    contentItem: RowLayout {
        spacing: 8
        Image {
            visible: source.toString().length>0
            source: control.optionImages[control.currentIndex] || ""
            sourceSize.width: 48; sourceSize.height: 32
            Layout.preferredWidth: 24; Layout.preferredHeight: 16
            fillMode: Image.PreserveAspectFit
            Accessible.ignored: true
        }
        Text {
            text: control.displayText; font: control.font; color: Theme.ink
            Layout.fillWidth: true; Layout.minimumWidth: 0
            verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
        }
    }
    indicator: DropdownIndicator {
        anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
    }
    background: Surface {
        fillColor: control.hovered ? Theme.selection : Theme.raised
        edgeColor: control.activeFocus || control.hovered ? Theme.accent : Theme.outline
        strokeWidth: control.activeFocus ? Theme.focusBorder : Theme.controlBorder
        sweep: 12
    }
    delegate: ItemDelegate {
        id: optionDelegate
        required property int index
        objectName: "choiceOption-"+index
        width: control.popup.availableWidth
        height: control.optionHeight
        enabled: control.optionEnabled.length<=optionDelegate.index || control.optionEnabled[optionDelegate.index]
        text: control.textAt(optionDelegate.index)
        highlighted: control.highlightedIndex === optionDelegate.index
        contentItem: RowLayout {
            spacing: 8
            Image { visible: source.toString().length>0; source: control.optionImages[optionDelegate.index] || ""; sourceSize.width: 48; sourceSize.height: 32; Layout.preferredWidth: 24; Layout.preferredHeight: 16; fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
            Text { objectName: "choiceOptionLabel-"+optionDelegate.index; text: optionDelegate.text; font: control.font; color: Theme.ink; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
        }
        background: Rectangle { color: parent.highlighted ? Theme.selection : Theme.surface }
    }
    Component {
        id: matchedChoice
        ItemDelegate {
            id: matchedDelegate
            required property int index
            required property var modelData
            objectName: "choiceOption-"+index
            width: choices.width
            height: control.optionHeight
            text: matchedDelegate.modelData.label
            enabled: control.optionEnabled.length<=matchedDelegate.modelData.sourceIndex || control.optionEnabled[matchedDelegate.modelData.sourceIndex]
            highlighted: choices.currentIndex === matchedDelegate.index
            onClicked: { choices.currentIndex = matchedDelegate.index; control.chooseMatch() }
            contentItem: RowLayout {
                spacing: 8
                Image { visible: source.toString().length>0; source: matchedDelegate.modelData.image || ""; sourceSize.width: 48; sourceSize.height: 32; Layout.preferredWidth: 24; Layout.preferredHeight: 16; fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
                Text { objectName: "choiceOptionLabel-"+matchedDelegate.index; text: matchedDelegate.text; font: control.font; color: Theme.ink; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
            }
            background: Rectangle { color: parent.highlighted ? Theme.selection : Theme.surface }
        }
    }
    popup: Popup {
        property bool returnFocusOnClose: false
        enter: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.motion }
                NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.motion; easing.type: Easing.OutCubic }
            }
        }
        exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.motion/2 } }
        objectName: "choicePopup"
        readonly property real above: Math.max(0,control.mapToItem(Overlay.overlay,0,0).y-8)
        readonly property real below: Math.max(0,(control.Window.window ? control.Window.window.height : 600)-control.mapToItem(Overlay.overlay,0,control.height).y-8)
        readonly property int optionCount: control.searchable && visible ? control.matches.length : control.count
        readonly property real desired: Math.min(Theme.dp(360),optionCount*control.optionHeight+(control.searchable ? search.implicitHeight+4+(optionCount ? 0 : emptyResult.implicitHeight+4) : 0)+topPadding+bottomPadding)
        y: below >= desired || below >= above ? control.height+4 : -height-4
        margins: 8
        width: control.width
        padding: 4
        implicitHeight: Math.min(desired,Math.max(above,below))
        onAboutToShow: {
            returnFocusOnClose=false
            if(control.searchable){search.clear();Qt.callLater(function(){if(control.popup.visible){choices.currentIndex=control.currentIndex;search.forceActiveFocus()}})}
        }
        onOpened: if(control.searchable && !search.activeFocus && !choices.activeFocus)search.forceActiveFocus()
        onClosed: {
            if(control.searchable)search.clear()
            if(returnFocusOnClose && control.visible && control.enabled)control.forceActiveFocus()
            returnFocusOnClose=false
        }
        contentItem: ColumnLayout {
            spacing: 4
            SField {
                id: search
                objectName: "hillChoiceSearch"
                visible: control.searchable
                Layout.fillWidth: true
                placeholderText: control.searchPlaceholder
                Accessible.name: placeholderText
                onTextChanged: choices.currentIndex = control.matches.length ? 0 : -1
                Keys.onDownPressed: choices.currentIndex = Math.min(control.matches.length-1,choices.currentIndex+1)
                Keys.onUpPressed: choices.currentIndex = Math.max(0,choices.currentIndex-1)
                Keys.onReturnPressed: function(event){event.accepted=true}
                Keys.onEnterPressed: function(event){event.accepted=true}
                Keys.onReleased: function(event){
                    if(event.key===Qt.Key_Return || event.key===Qt.Key_Enter){event.accepted=true;control.chooseMatch()}
                    else event.accepted=false
                }
                Keys.onEscapePressed: control.popup.close()
            }
            ListView {
                id: choices
                objectName: "choiceResults"
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                implicitHeight: contentHeight
                clip: true
                model: control.popup.visible ? (control.searchable ? control.matches : control.delegateModel) : null
                currentIndex: control.searchable ? -1 : control.highlightedIndex
                delegate: control.searchable ? matchedChoice : null
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
            }
            Label {
                id: emptyResult
                visible: control.searchable && control.popup.visible && control.matches.length === 0
                Layout.fillWidth: true
                text: control.emptySearchText
                color: Theme.muted; font.pointSize: Theme.caption
                padding: 8
            }
        }
        background: Rectangle { color: Theme.surface; border.color: Theme.outline; border.width: Math.max(1,Theme.controlBorder); radius: Theme.radius }
    }
}
