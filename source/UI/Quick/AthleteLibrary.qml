import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

Control {
    id: library
    objectName: "athleteLibrary"
    property bool season: false
    property var loadViewState: null
    property var saveViewState: null
    property bool stateReady: false
    property bool viewportRestorePending: false
    property real viewportRestoreY: 0
    function restoreViewport() {
        if(!viewportRestorePending || rows.width<=0 || rows.height<=0 || (entries.count>0 && rows.contentHeight<=0))return
        rows.forceLayout()
        var target=Math.max(rows.originY,Math.min(rows.originY+Math.max(0,rows.contentHeight-rows.height),viewportRestoreY))
        viewportRestorePending=false
        rows.contentY=target
    }
    function saveState() {
        if(!Window.window || !library.visible || rows.width<=0 || rows.height<=0 || !saveViewState || !stateReady || viewportRestorePending || (season && (!backend.available || backend.hill!==false)))return
        saveViewState({query:query,contentY:rows.contentY})
    }
    property var backend
    property string query: ""
    property string pack: ""
    property string selectedId: ""
    property var visibleIndices: []
    property int dropTarget: -1
    property string draggedId: ""
    signal activated()
    ChangeFeedback { id: packFeedback; target: library; trigger: library.backend.packDirectory; duration: Theme.motion*2 }
    padding: 1
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: rows.activeFocus ? Theme.accent : Theme.divider }
    function sync(reset) {
        if(!backend || (season && (!backend.available || backend.hill)))return
        var newPack=backend.packDirectory
        if(pack!==newPack){
            pack=newPack
            if(query.length){query="";return}
            reset=true
        }
        var source=backend.profiles, next=[], indices=[], needle=query.trim().toLocaleLowerCase()
        for(var i=0;i<source.length;++i){
            var p=source[i]
            if(needle.length && (p.label+" "+p.country).toLocaleLowerCase().indexOf(needle)<0)continue
            indices[p.index]=next.length
            next.push({profileId:p.id,profileIndex:p.index,label:p.label,country:p.country,flag:p.flag,overall:p.overall})
        }
        var prefix=0,suffix=0
        while(prefix<entries.count && prefix<next.length && entries.get(prefix).profileId===next[prefix].profileId)++prefix
        while(suffix<entries.count-prefix && suffix<next.length-prefix && entries.get(entries.count-1-suffix).profileId===next[next.length-1-suffix].profileId)++suffix
        var removeCount=entries.count-prefix-suffix
        if(removeCount)entries.remove(prefix,removeCount)
        if(!suffix && prefix<next.length)entries.append(next.slice(prefix))
        else for(var n=prefix;n<next.length-suffix;++n)entries.insert(n,next[n])
        for(var r=0;r<next.length;++r){
            var old=entries.get(r), value=next[r]
            if(old.profileIndex!==value.profileIndex || old.label!==value.label || old.country!==value.country || old.flag!==value.flag || old.overall!==value.overall)entries.set(r,value)
        }
        visibleIndices=indices
        syncSelection(reset)
    }
    function syncSelection(reset) {
        var index=visibleIndices[backend.selectedIndex], current=index===undefined ? -1 : index
        rows.currentIndex=current
        var id=current>=0 ? entries.get(current).profileId : "", reveal=selectedId!==id
        selectedId=id
        if(reset)rows.positionViewAtBeginning()
        else if(!season && reveal && current>=0)Qt.callLater(revealSelection)
    }
    function revealSelection() {
        if(rows.currentIndex>=0)rows.positionViewAtIndex(rows.currentIndex,ListView.Contain)
    }
    function choose(index,openEditor) {
        if(index<0 || index>=entries.count)return
        var target=entries.get(index).profileIndex
        rows.forceActiveFocus()
        backend.select(target)
        rows.forceActiveFocus()
        rows.positionViewAtIndex(index,ListView.Contain)
        if(openEditor)activated()
    }
    function moveSelected(step) {
        if(season)return
        var from=backend.selectedIndex, to=from+step
        if(from>=0 && to>=0 && to<backend.profiles.length)backend.move(from,to)
    }
    function dropAt(position) {
        var p=position.mapToItem(rows.contentItem,position.mouseX,position.mouseY)
        var y=Math.max(0,Math.min(rows.contentHeight-1,p.y))
        dropTarget=rows.indexAt(1,y)
    }
    onQueryChanged: {sync(true);saveState()}
    Component.onCompleted: Qt.callLater(initializeState)
    function initializeState() {
        var state=loadViewState ? loadViewState() : ({})
        sync()
        if(state.query!==undefined)query=state.query
        stateReady=true
        if(state.contentY!==undefined){viewportRestoreY=state.contentY;viewportRestorePending=true;Qt.callLater(restoreViewport)}
    }

    Connections {
        target: library.backend
        function onProfilesChanged(){library.sync(false)}
        function onUiChanged(){if(!library.season || (library.backend.available && !library.backend.hill))library.syncSelection(false)}
    }
    ListModel { id: entries }
    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: Theme.dp(8)
            Label { text: qsTr("Skoczkowie · %1").arg(library.backend.profiles.length); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true }
            SToolButton { visible: library.season; text: qsTr("▥ Statystyki"); foreground: Theme.accent; hint: qsTr("Statystyki zawodnika"); enabled: library.backend.selectedIndex>=0; onClicked: library.backend.showStatistics() }
            SortCountryButton { visible: !library.season; enabled: library.backend.profiles.length>1; onConfirmed: library.backend.sortByCountry() }
        }
        SField {
            objectName: "athleteListSearch"
            Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.leftMargin: Theme.dp(8); Layout.rightMargin: Theme.dp(8); Layout.bottomMargin: Theme.dp(8)
            text: library.query; placeholderText: qsTr("Szukaj skoczka lub kraju…"); Accessible.name: placeholderText
            onTextEdited: library.query=text
            Keys.onEscapePressed: library.query=""
        }
        Label { visible: !library.season; text: qsTr("Przeciągnij uchwyt na liście lub użyj Alt + ↑/↓, aby zmienić kolejność."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; Layout.leftMargin: Theme.dp(8); Layout.rightMargin: Theme.dp(8); Layout.bottomMargin: Theme.dp(6); wrapMode: Text.WordWrap }
        ListView {
            id: rows
        onContentYChanged: library.saveState()
        onHeightChanged: Qt.callLater(library.restoreViewport)
        onWidthChanged: Qt.callLater(library.restoreViewport)
        onContentHeightChanged: Qt.callLater(library.restoreViewport)
        onDraggingChanged: if(dragging)library.viewportRestorePending=false
            opacity: 0.65+packFeedback.progress*0.35
            objectName: "athleteList"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
            model: entries; clip: true; activeFocusOnTab: true
            reuseItems: library.draggedId===""
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationEnabled: false
            Accessible.role: Accessible.List; Accessible.name: qsTr("Skoczkowie")
            ScrollBar.vertical: ScrollBar {}
            Keys.onUpPressed: {if(event.modifiers & Qt.AltModifier)library.moveSelected(-1);else library.choose(currentIndex<0 ? count-1 : Math.max(0,currentIndex-1))}
            Keys.onDownPressed: {if(event.modifiers & Qt.AltModifier)library.moveSelected(1);else library.choose(Math.min(count-1,currentIndex+1))}
            Keys.onPressed: {
                if(event.key===Qt.Key_Home)library.choose(0)
                else if(event.key===Qt.Key_End)library.choose(count-1)
                else event.accepted=false
            }
            Keys.onDeletePressed: {if(!library.season && library.backend.selectedIndex>=0)library.backend.remove();event.accepted=true}
            Keys.onReturnPressed: if(currentIndex>=0)library.activated()
            Keys.onEnterPressed: if(currentIndex>=0)library.activated()
            delegate: AbstractButton {
                id: row
                required property int index
                required property string profileId
                required property int profileIndex
                required property string label
                required property string country
                required property string flag
                required property int overall
                objectName: "athleteListRow-"+profileIndex
                width: rows.width
                implicitHeight: Theme.compact ? Math.max(24,Theme.bodyMetrics.height+4) : Math.max(40,Theme.body*2.7)
                padding: Theme.dp(9); rightPadding: Theme.dp(14)
                checked: library.backend.selectedIndex===profileIndex
                hoverEnabled: true; focusPolicy: Qt.NoFocus
                Accessible.role: Accessible.ListItem; Accessible.name: qsTr("%1, %2, OVR %3").arg(label).arg(country).arg(overall); Accessible.selected: checked
                background: Rectangle {
                    color: row.checked ? Theme.selection : row.hovered ? Theme.raised : Theme.surface
                    Behavior on color { ColorAnimation { duration: Theme.motion } }
                    Rectangle { width: 3; height: parent.height; visible: row.checked; color: Theme.accent }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.divider }
                    Rectangle { anchors.top: parent.top; width: parent.width; height: Theme.dp(3); visible: library.dropTarget===row.index; color: Theme.accent; Accessible.ignored: true }
                }
                contentItem: RowLayout {
                    spacing: Theme.dp(8)
                    Image { source: row.flag; asynchronous: true; sourceSize.width: 32; sourceSize.height: 24; Layout.preferredWidth: Theme.dp(26); Layout.preferredHeight: Theme.dp(19); fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
                    Label { text: row.label; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight; color: Theme.ink; font.family: Theme.bodyFamily; font.pointSize: Theme.body }
                    Label { text: row.overall; color: Theme.muted; font.family: Theme.mono; font.pointSize: Theme.caption }
                    Item {
                        id: handle
                        visible: !library.season
                        objectName: "athleteDragHandle-"+row.profileIndex
                        Layout.preferredWidth: Theme.dp(28); Layout.fillHeight: true
                        Accessible.role: Accessible.Button; Accessible.name: qsTr("Przeciągnij, aby zmienić kolejność skoczka %1").arg(row.label)
                        Item {
                            anchors.centerIn: parent; width: 8; height: 13; Accessible.ignored: true
                            Repeater { model: 6; Rectangle { required property int index; x: (index%2)*5; y: Math.floor(index/2)*5; width: 2; height: 2; radius: 1; color: Theme.muted } }
                        }
                        MouseArea {
                            id: dragArea
                            enabled: !library.season
                            anchors.fill: parent; cursorShape: Qt.SizeVerCursor; preventStealing: true
                            property real startY: 0
                            property bool dragging: false
                            onPressed: {startY=mouse.y;dragging=false;library.draggedId=row.profileId}
                            onPositionChanged: {if(pressed && (dragging || Math.abs(mouse.y-startY)>8)){dragging=true;library.dropAt(dragArea)}}
                            onReleased: {
                                if(dragging && library.dropTarget>=0 && library.dropTarget<entries.count){
                                    var from=-1,profiles=library.backend.profiles
                                    for(var i=0;i<profiles.length;++i)if(profiles[i].id===library.draggedId){from=i;break}
                                    if(from>=0)library.backend.move(from,entries.get(library.dropTarget).profileIndex)
                                }
                                dragging=false;library.dropTarget=-1;library.draggedId=""
                            }
                            onCanceled: {dragging=false;library.dropTarget=-1;library.draggedId=""}
                            Timer {
                                interval: 80; repeat: true; running: dragArea.pressed && dragArea.dragging
                                onTriggered: {
                                    var p=dragArea.mapToItem(rows,dragArea.mouseX,dragArea.mouseY),edge=Theme.dp(36)
                                    var direction=p.y<edge?-1:p.y>rows.height-edge?1:0
                                    if(direction){rows.contentY=Math.max(0,Math.min(rows.contentHeight-rows.height,rows.contentY+direction*Theme.dp(22)));library.dropAt(dragArea)}
                                }
                            }
                        }
                    }
                }
                onClicked: library.choose(index,true)
            }
            EmptyState { anchors.fill: parent; visible: rows.count===0; compact: true; title: library.query.length ? qsTr("Brak wyników") : qsTr("Brak skoczków"); description: library.query.length ? qsTr("Zmień nazwisko lub kraj.") : qsTr("Dodaj skoczka do paczki."); actionText: library.query.length ? qsTr("Wyczyść filtr") : ""; onTriggered: library.query="" }
        }
    }
}
