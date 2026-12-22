import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

FocusScope {
    id: tableRoot
    objectName: "dataTable-" + ownerId
    enabled: !table || !table.frozen
    property var table
    property var actions: []
    property var columnWidths: []
    property int ownerId: -1
    property string title: ""
    property bool followCurrent: false
    property var startBibs: null
    property real maximumHeight: 540
    property bool fillAvailableHeight: false
    property bool compact: false
    property bool teamSetup: false
    property bool ranking: false
    readonly property bool reorderable: !!table && table.reorderable
    readonly property bool sortable: !plain && !teamSetup && !ranking && !reorderable
    property bool plain: false
    property bool showHeaders: true
    property bool expandedActions: false
    property bool singleClickOpen: false
    property bool preserveScroll: plain && !followCurrent
    property bool restoringScroll: false
    property real savedScrollY: 0
    property int resetRevision: 0
    property bool searchEnabled: false
    property bool searchOpen: searchEnabled && !teamSetup && !ranking && !compact && width >= 320 && height >= 240
    function clearDisabledSearch() { if(!searchEnabled){searchOpen=false;if(table && table.filter.length)table.filter=""} }
    onSearchEnabledChanged: clearDisabledSearch()
    onTableChanged: clearDisabledSearch()
    Component.onCompleted: clearDisabledSearch()
    property bool jumpColumns: false
    property bool raceResults: false
    property bool teamResults: false
    property int sortColumn: -1
    property bool descending: false
    readonly property var headers: table ? table.headers : []
    readonly property int columns: Math.max(1, headers.length)
    readonly property var displayColumns: {
        var out=[]
        if(teamResults && columns>=5) {out=[0,1];for(var t=5;t<columns;++t)out.push(t);out.push(3);return out}
        if(raceResults && columns>4) {
            out=[0,1]
            for(var c=3;c<columns;c+=2){out.push(c);if(jumpColumns && c+1<columns)out.push(c+1)}
            out.push(2)
        } else for(var i=0;i<(compact && columns>4 && !jumpColumns ? 3 : columns);++i)out.push(i)
        return out
    }
    readonly property int gapColumn: table && table.gapColumn !== undefined ? table.gapColumn : -1
    readonly property real gapWidth: gapColumn>=0 ? Math.max(Theme.dp(52),Theme.bodyMetrics.advanceWidth("−9999,9")+Theme.dp(28)) : 0
    readonly property int visibleColumns: displayColumns.length
    readonly property bool ranked: headers.length > 1 && /^(poz|miejsce|rank|place|lp|nr|#)/i.test(headers[0])
    readonly property int nameColumn: ranked && columns === 4 ? 2 : 1
    readonly property real resultNumberWidth: Math.max(76,Theme.bodyMetrics.advanceWidth("999,9 m")+22)
    readonly property bool placeArrows: (raceResults || teamResults) && appearance.placeArrows
    readonly property real resultRankWidth: Math.max(48,Theme.bodyMetrics.advanceWidth("999.")+22)+(placeArrows ? Theme.dp(30) : 0)
    readonly property real teamScoreWidth: Math.max(84,Theme.bodyMetrics.advanceWidth("9999,9")+22)
    readonly property real totalWidth: {
        var total=0
        for(var c=0;c<visibleColumns;++c)total+=columnWidth(c)
        return total
    }
    implicitHeight: fillAvailableHeight ? maximumHeight : Math.min(teamSetup ? Math.max(240,(Window.window ? Window.window.height : 960)-220) : maximumHeight, Math.max(240,(Window.window ? Window.window.height : 960) - (teamSetup ? 220 : 360)), Math.max(compact ? 120 : 240, (table ? table.count : 0) * (compact ? 32 : 40) + (showHeaders && columns>1 ? 104 : 66)))
    activeFocusOnTab: true
    Accessible.role: Accessible.Table
    Accessible.name: title.length ? title : qsTr("Tabela danych")
    function columnWidth(column) {
        return baseColumnWidth(column)+(displayColumns[column]===gapColumn ? gapWidth : 0)
    }
    function baseColumnWidth(column) {
        if(column>=visibleColumns)return 0
        if(columnWidths.length>column)return columnWidths[column]
        if(teamSetup)return column===0?Math.min(190,Math.max(110,width*.36)):Math.max(150,width-Math.min(190,Math.max(110,width*.36)))
        if(teamResults) {
            if(column===0)return resultRankWidth
            if(column===1) {
                var allTeam=width-gapWidth-resultRankWidth-teamScoreWidth-(visibleColumns-3)*resultNumberWidth
                var priorityTeam=width-gapWidth-resultRankWidth-teamScoreWidth-(visibleColumns>3?resultNumberWidth:0)
                return Math.max(72,allTeam>=110?allTeam:Math.min(110,priorityTeam))
            }
            return displayColumns[column]===3 ? teamScoreWidth : resultNumberWidth
        }
        if(raceResults) {
            if(column===0)return resultRankWidth
            if(column===1) {
                var allResults=width-gapWidth-resultRankWidth-(visibleColumns-2)*resultNumberWidth
                var priorityResults=width-gapWidth-resultRankWidth-Math.min(2,visibleColumns-2)*resultNumberWidth
                return Math.max(72,allResults>=110?allResults:Math.min(110,priorityResults))
            }
            return resultNumberWidth
        }
        if (ranked) {
            if (column === 0) return 56
            if (column === nameColumn) return Math.max(100,width - gapWidth - 58 - (visibleColumns-2)*96)
            return 96
        }
        return Math.max(column === 1 ? 190 : 130,(width-(reorderable?Theme.dp(48):0)) / columns)
    }
    function columnAt(x) {
        var offset = 0
        for (var c = 0; c < visibleColumns; ++c) { offset += columnWidth(c); if (x < offset) return displayColumns[c] }
        return displayColumns[visibleColumns - 1]
    }
    function editCurrent() {
        if (!table || table.currentRow < 0) return
        rows.positionViewAtIndex(table.currentRow,ListView.Contain)
        Qt.callLater(function() {
            var row = rows.itemAtIndex(table.currentRow)
            if (row) row.editCell(table.currentColumn)
        })
    }
    Rectangle { anchors.fill: parent; color: Theme.surface; radius: Theme.radius; border.color: tableRoot.activeFocus ? Theme.accent : Theme.divider; border.width: tableRoot.activeFocus ? 2 : 1 }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 1
        spacing: 0
        RowLayout {
            visible: !tableRoot.plain
            Layout.fillWidth: true
            Layout.margins: Theme.compact ? 2 : (tableRoot.compact || tableRoot.teamSetup) ? 4 : 8
            Label { text: tableRoot.table && tableRoot.table.selectedCount>0 && tableRoot.height<300 ? qsTr("Zaznaczono: %1").arg(tableRoot.table.selectedCount) : qsTr("%1 pozycji").arg(tableRoot.table ? tableRoot.table.count : 0); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight }
            SButton {
                implicitHeight: Theme.compact ? Math.max(26,Theme.bodyMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 40;
                visible: (tableRoot.expandedActions || tableRoot.width >= 380) && tableRoot.actions.length > 0 && !!tableRoot.actions[0].insert
                objectName: tableRoot.expandedActions ? "catalogAdd" : "tableAdd-"+tableRoot.ownerId
                text: "+"; quiet: true; Accessible.name: qsTr("Dodaj"); hint: qsTr("Dodaj")
                enabled: tableRoot.actions.length > 0 && tableRoot.actions[0].enabled
                onClicked: ui.triggerAction(tableRoot.actions[0].id)
            }
            SButton {
                implicitHeight: Theme.compact ? Math.max(26,Theme.bodyMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 40; visible: !!tableRoot.table && tableRoot.table.multiple && tableRoot.table.selectedCount>0 && tableRoot.height<300; text: "×"; quiet: true; Accessible.name: qsTr("Wyczyść zaznaczenie"); onClicked: tableRoot.table.clearSelection() }
            SButton {
                implicitHeight: Theme.compact ? Math.max(26,Theme.bodyMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 40; visible: tableRoot.searchEnabled && (!tableRoot.searchOpen || tableRoot.teamSetup || tableRoot.ranking); text: tableRoot.compact || tableRoot.teamSetup ? "⌕" : qsTr("Szukaj"); quiet: true; Accessible.name: qsTr("Szukaj"); hint: qsTr("Szukaj"); checkable: true; checked: tableRoot.searchOpen; onClicked: {tableRoot.searchOpen = checked;if(!checked && tableRoot.table)tableRoot.table.filter=""} }
            SButton {
                implicitHeight: Theme.compact ? Math.max(26,Theme.bodyMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 40; visible: (tableRoot.compact || tableRoot.raceResults) && tableRoot.columns>4 && !tableRoot.teamResults; text: tableRoot.raceResults ? qsTr("Punkty serii") : qsTr("Skoki"); quiet: true; font.pointSize: Theme.caption; checkable: true; checked: tableRoot.jumpColumns; onClicked: tableRoot.jumpColumns=checked }
            SButton {
                implicitHeight: Theme.compact ? Math.max(26,Theme.bodyMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 40; visible: !tableRoot.ranking && (!tableRoot.compact || tableRoot.teamSetup) && !tableRoot.expandedActions; text: tableRoot.teamSetup ? qsTr("Skład") : tableRoot.width < 380 ? "↗" : qsTr("Otwórz"); quiet: true; Accessible.name: tableRoot.teamSetup ? qsTr("Edytuj skład") : qsTr("Otwórz"); hint: tableRoot.teamSetup ? qsTr("Edytuj skład wybranej drużyny") : qsTr("Otwórz"); enabled: !!tableRoot.table && (!tableRoot.teamSetup || tableRoot.table.currentRow>=0); onClicked: if (tableRoot.table) tableRoot.table.openCurrent() }
            Repeater {
                model: tableRoot.teamSetup ? tableRoot.actions : []
                SButton {
                    text: modelData.sequence.indexOf("Up")>=0 ? "↑" : modelData.sequence.indexOf("Down")>=0 ? "↓" : qsTr("Usuń")
                    Accessible.name: modelData.text; hint: modelData.text; quiet: true; padding: 2; font.pointSize: Theme.caption
                    Layout.preferredWidth: text.length===1 ? 26 : implicitWidth
                    implicitHeight: Theme.controlHeight
                    enabled: modelData.enabled
                    onClicked: ui.triggerAction(modelData.id)
                }
            }
            SButton {
                implicitHeight: Theme.compact ? Math.max(26,Theme.bodyMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 40;
                objectName: "table-options-" + tableRoot.ownerId
                visible: !tableRoot.expandedActions && !tableRoot.teamSetup && (tableRoot.actions.length > 0 || (!!tableRoot.table && tableRoot.table.multiple))
                text: "⋯"; quiet: true; Accessible.name: qsTr("Opcje listy")
                onClicked: selectionMenu.open()
                ActionMenu {
                    id: selectionMenu
                    entries: (tableRoot.table && tableRoot.table.multiple
                              ? [{text: qsTr("Zaznacz wszystkie"), selectAll: true}]
                              : []).concat(tableRoot.actions)
                    onSelected: {
                        if (entry.selectAll) tableRoot.table.selectAll()
                        else ui.triggerAction(entry.id)
                    }
                }
            }
        }
        Flow {
            objectName: "catalogListActions"
            visible: tableRoot.expandedActions
            Layout.fillWidth: true; Layout.margins: Theme.dp(6)
            spacing: Theme.dp(4)
            SButton { objectName: "catalogSelectAll"; visible: !!tableRoot.table && tableRoot.table.multiple; text: qsTr("Zaznacz wszystkie"); quiet: true; onClicked: tableRoot.table.selectAll() }
            Repeater {
                model: tableRoot.expandedActions ? tableRoot.actions.filter(function(action){return !action.insert}) : []
                SButton {
                    objectName: "catalogAction-"+modelData.id
                    text: modelData.text
                    enabled: modelData.enabled
                    quiet: true
                    onClicked: ui.triggerAction(modelData.id)
                }
            }
        }
        RowLayout {
            visible: tableRoot.searchEnabled && tableRoot.searchOpen
            Layout.fillWidth: true; Layout.leftMargin: 8; Layout.rightMargin: 8; Layout.bottomMargin: 8
            SField {
                id: search; objectName: "tableSearch-"+tableRoot.ownerId
                Layout.fillWidth: true; Layout.minimumWidth: 0
                placeholderText: qsTr("Szukaj w tabeli…"); text: tableRoot.table ? tableRoot.table.filter : ""
                onTextEdited: if(tableRoot.table)tableRoot.table.filter=text
                Accessible.name: qsTr("Filtruj wiersze")
                Keys.onEscapePressed: {if(tableRoot.table)tableRoot.table.filter="";tableRoot.forceActiveFocus()}
            }
            SButton { visible: !!tableRoot.table && tableRoot.table.filter.length>0; text: "×"; quiet: true; Accessible.name: qsTr("Wyczyść filtr"); onClicked: tableRoot.table.filter="" }
        }
        Flickable {
            id: horizontal
            Layout.fillWidth: true; Layout.fillHeight: true
            contentWidth: Math.max(width, tableRoot.totalWidth)
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.horizontal: ScrollBar {}
            Column {
                width: horizontal.contentWidth
                height: horizontal.height
                Row {
                    id: header
                    visible: tableRoot.showHeaders && tableRoot.columns > 1
                    height: visible ? (Theme.compact ? Math.max(24,Theme.captionMetrics.height+4) : (tableRoot.compact || tableRoot.teamSetup) ? 28 : 38) : 0
                    Repeater {
                        model: tableRoot.displayColumns
                        AbstractButton {
                            visible: index < tableRoot.visibleColumns
                            hoverEnabled: tableRoot.sortable
                            focusPolicy: tableRoot.sortable ? Qt.StrongFocus : Qt.NoFocus
                            Accessible.name: (tableRoot.headers[modelData] || "")
                            ToolTip.visible: hovered || activeFocus
                            ToolTip.text: (tableRoot.headers[modelData] || "")
                            width: tableRoot.columnWidth(index); height: header.height
                            onClicked: {
                                if(!tableRoot.sortable)return
                                tableRoot.descending = tableRoot.sortColumn === modelData ? !tableRoot.descending : false
                                tableRoot.sortColumn = modelData
                                tableRoot.table.sort(modelData, tableRoot.descending)
                            }
                            background: Rectangle { color: Theme.raised; border.width: 2; border.color: parent.activeFocus ? Theme.accent : "transparent" }
                            contentItem: Text { text: (tableRoot.raceResults && !tableRoot.jumpColumns ? (modelData===0 ? qsTr("Poz.") : modelData===1 ? tableRoot.headers[1] : modelData===2 ? qsTr("Punkty") : qsTr("%1 · m").arg((modelData-1)/2)) : (tableRoot.headers[modelData] || "")) + (tableRoot.sortable && tableRoot.sortColumn === modelData ? (tableRoot.descending ? " ↓" : " ↑") : ""); color: Theme.muted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption; font.weight: Font.DemiBold; leftPadding: 12; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                        }
                    }
                }
                ListView {
                    id: rows
                    property int reorderTarget: -1
                    objectName: "tableRows-" + tableRoot.ownerId
                    width: parent.width
                    height: Math.max(0,parent.height - header.height - (horizontal.contentWidth>horizontal.width+1 ? 14 : 0))
                    model: tableRoot.table
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { parent: horizontal; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: parent.right }
                    delegate: TableRow {
                        id: catalogRow
                        width: rows.width
                        tableView: tableRoot
                        rowIndex: index
                        rowCells: model.cells || []
                        rowSelected: !!model.selected
                        rowCurrent: !!model.current
                        rowDepth: model.depth || 0
                        rowBranch: !!model.branch
                        rowExpanded: !!model.expanded
                        advanceState: model.advanceState === undefined ? -1 : model.advanceState
                        qualificationState: model.qualificationState === undefined ? -1 : model.qualificationState
                        qualificationTarget: model.qualificationTarget || ""
                        luckyLoser: !!model.luckyLoser
                        latestJump: !!model.latestJump
                        statusText: model.statusText || ""
                        tint: model.tint || ""
                        ReorderHandle {
                            visible: tableRoot.reorderable
                            objectName: "catalogDragHandle-"+catalogRow.rowIndex
                            anchors.right: parent.right; anchors.rightMargin: Theme.dp(16); anchors.verticalCenter: parent.verticalCenter
                            view: rows; rowIndex: catalogRow.rowIndex
                            onMoved: function(from,to){tableRoot.table.reorder(from,to)}
                        }
                        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 2; color: Theme.accent; visible: tableRoot.reorderable && rows.reorderTarget===catalogRow.rowIndex }
                    }
                    EmptyState {
                        parent: rows
                        anchors.fill: parent; compact: parent.height<150; visible: rows.count===0
                        readonly property bool filtered: !!tableRoot.table && tableRoot.table.filter.length>0
                        title: filtered ? qsTr("Brak pasujących wyników") : tableRoot.raceResults || tableRoot.teamResults ? qsTr("Nie oddano jeszcze skoku") : qsTr("Brak danych")
                        description: filtered ? qsTr("Zmień wyszukiwanie lub wyczyść filtr.") : tableRoot.raceResults || tableRoot.teamResults ? qsTr("Wyniki pojawią się po pierwszym skoku.") : qsTr("Dodane elementy lub wyniki pojawią się tutaj.")
                        actionObjectName: "clearTableFilter-"+tableRoot.ownerId
                        actionText: filtered ? qsTr("Wyczyść filtr") : ""
                        onTriggered: tableRoot.table.filter=""
                    }
                }
            }
        }
        RowLayout {
            visible: !tableRoot.plain && !!tableRoot.table && tableRoot.table.multiple && tableRoot.table.selectedCount>0 && tableRoot.height>=300
            Layout.fillWidth: true; Layout.margins: 8
            Label { objectName: "tableSelection-"+tableRoot.ownerId; text: qsTr("Zaznaczono: %1").arg(tableRoot.table ? tableRoot.table.selectedCount : 0); color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight }
            SButton { text: tableRoot.width<400 ? "×" : qsTr("Wyczyść zaznaczenie"); Accessible.name: qsTr("Wyczyść zaznaczenie"); quiet: true; onClicked: tableRoot.table.clearSelection() }
        }
    }
    function revealCursor() {
        if (restoringScroll || !table) return
        if (table.currentRow>=0) rows.positionViewAtIndex(table.currentRow,ListView.Contain)
        var visual=displayColumns.indexOf(table.currentColumn),offset=0
        if (visual<0) return
        for (var c=0;c<visual;++c) offset+=columnWidth(c)
        if (offset<horizontal.contentX) horizontal.contentX=offset
        else if (offset+columnWidth(visual)>horizontal.contentX+horizontal.width) horizontal.contentX=offset+columnWidth(visual)-horizontal.width
    }
    Connections {
        target: tableRoot.table || null
        function onModelAboutToBeReset() {
            if (!tableRoot.preserveScroll) return
            if (!tableRoot.restoringScroll) tableRoot.savedScrollY=rows.contentY-rows.originY
            tableRoot.restoringScroll=true
        }
        function onModelReset() {
            if (!tableRoot.restoringScroll) return
            var revision=++tableRoot.resetRevision
            Qt.callLater(function(){
                if (!tableRoot || !rows || revision!==tableRoot.resetRevision) return
                rows.contentY=rows.originY+Math.max(0,Math.min(tableRoot.savedScrollY,rows.contentHeight-rows.height))
                tableRoot.restoringScroll=false
            })
        }
        function onCursorChanged() {
            if (!tableRoot.preserveScroll && (tableRoot.followCurrent || tableRoot.activeFocus)) Qt.callLater(tableRoot.revealCursor)
        }
    }
    Shortcut { sequence: StandardKey.Find; enabled: tableRoot.searchEnabled && tableRoot.visible && tableRoot.activeFocus; onActivated: {tableRoot.searchOpen=true;search.forceActiveFocus();search.selectAll()} }
    Keys.onPressed: {
        if (!table) return
        if(plain && ((event.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) || event.key===Qt.Key_F2 || event.key===Qt.Key_Delete || event.key===Qt.Key_Insert)){event.accepted=true;return}
        if (event.key === Qt.Key_Up && !(event.modifiers & Qt.ControlModifier)) { table.moveCurrent(-1,event.modifiers); Qt.callLater(revealCursor); event.accepted = true }
        else if (event.key === Qt.Key_Down && !(event.modifiers & Qt.ControlModifier)) { table.moveCurrent(1,event.modifiers); Qt.callLater(revealCursor); event.accepted = true }
        else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) { var visual=displayColumns.indexOf(table.currentColumn);var next=Math.max(0,Math.min(visibleColumns-1,visual+(event.key === Qt.Key_Left ? -1 : 1)));table.moveColumn(displayColumns[next]-table.currentColumn); Qt.callLater(revealCursor); event.accepted = true }
        else if (event.key === Qt.Key_F2) { editCurrent(); event.accepted = true }
        else if (event.key === Qt.Key_Space) { table.toggleCurrent(); event.accepted = true }
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) { if (!ui.shortcut(ownerId,"Return")) table.openCurrent(); event.accepted = true }
        else if (event.key === Qt.Key_Delete) { event.accepted = ui.shortcut(ownerId,"Del") }
        else if (event.key === Qt.Key_Insert) { event.accepted = ui.shortcut(ownerId,"Insert") }
        else if (event.key === Qt.Key_A && event.modifiers === Qt.ControlModifier) { table.selectAll(); event.accepted = true }
        else if (event.modifiers & Qt.ControlModifier) {
            var sequence = "Ctrl+" + (event.modifiers & Qt.ShiftModifier ? "Shift+" : "") + (event.modifiers & Qt.AltModifier ? "Alt+" : "")
            sequence += event.key === Qt.Key_Up ? "Up" : event.key === Qt.Key_Down ? "Down" : String.fromCharCode(event.key)
            ui.shortcut(ownerId, sequence); event.accepted = true
        }
    }
}
