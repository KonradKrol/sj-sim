#include "../../global/AppPaths.h"
#include <QLabel>
#include <QTreeView>
#include "QuickResults.h"

namespace {
// Keep unselected slots intact, including gaps between selected ranges.
template<class T, class Selected>
QVector<int> isolateSelection(QVector<T> &rows, Selected selected)
{
    QVector<int> indices;
    QVector<T> subset;
    for(int i=0;i<rows.size();++i)if(selected(i)){indices.append(i);subset.append(rows[i]);}
    if(indices.size()<2)return {};
    rows=std::move(subset);
    return indices;
}
template<class T>
void restoreSlots(QVector<T> &rows,const QVector<T> &original,const QVector<int> &indices)
{
    if(indices.isEmpty())return;
    auto merged=original;
    for(int i=0;i<indices.size();++i)merged[indices[i]]=rows[i];
    rows=std::move(merged);
}
}
#include <QLocale>
#include <QPushButton>
#include "../../global/CountryFlagsManager.h"
#include <QRandomGenerator>
#include <QSpinBox>
#include <QCheckBox>
#include "../../form-engine/DailyForm.h"
#include <QDialog>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QComboBox>
#include <QListWidget>
#include <QMessageBox>
#include "../Competition/TeamsSquadsTreeModel.h"
#include "../../simulation-v2/ProfileBridge.h"
#include "../../simulation-v2/WeatherSetup.h"
#include "../../playground/PlaygroundModel.h"
#include "../../balance/BalanceRuntime.h"
#include "QuickRoster.h"
#include "../Competition/CompetitionConfigWindow.h"
#include "../Seasons/SimulationSaveManagerWindow.h"
#include "../EditorWidgets/JumpersListEditorWindow.h"
#include "../EditorWidgets/TeamsEditing/TeamEditorWidget.h"
#include "../EditorWidgets/CompetitionRulesEditorWidget.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../global/GlobalDatabase.h"
#include "../../global/CountryCodes.h"
#include "../../seasons/SaveJumpersList.h"
#include <QDir>
#include <QFile>
#include <QUrl>
#include <QTimer>
#include <algorithm>
#include <random>

namespace {
const QList<QByteArray> roles{"athleteId","athleteName","countryCode","included","marked","position","activeSlot","flagSource","bibNumber"};
const QList<QByteArray> countryRoles{"country","flag","count","limit","over"};
QVector<Jumper *> unique(const QVector<Jumper *> &input) { QVector<Jumper *> out;QSet<Jumper *> seen;for(auto *j:input)if(j&&!seen.contains(j)){seen.insert(j);out.append(j);}return out; }

QString flagSource(const QString &country) {
    const auto file=AppPaths::flagFile(country);
    static QHash<QString,QString> cache;
    if(!cache.contains(file))cache.insert(file,QFile::exists(file)?QUrl::fromLocalFile(file).toString():QString());
    return cache.value(file);
}

bool matches(Jumper *jumper,const QString &query) { const auto words=query.simplified().split(' ',Qt::SkipEmptyParts);if(!jumper)return query.trimmed().isEmpty();const auto text=jumper->getNameAndSurname()+" "+jumper->getCountryCode();for(const auto &word:words)if(!text.contains(word,Qt::CaseInsensitive))return false;return true; }
}
QHash<int,QByteArray> QuickRosterRows::roleNames() const { QHash<int,QByteArray> out;for(int i=0;i<roles.size();++i)out[Qt::UserRole+1+i]=roles[i];return out; }
QVariant QuickRosterRows::data(const QModelIndex &index,int role) const { if(!index.isValid()||index.row()<0||index.row()>=m_rows.size())return {};const int column=role-Qt::UserRole-1;return column>=0&&column<roles.size()?m_rows[index.row()].toMap().value(roles[column]):QVariant(); }
void QuickRosterRows::sync(const QVariantList &rows) {
    QSet<QString> ids;for(const auto &row:rows)ids.insert(row.toMap().value("athleteId").toString());
    for(int i=m_rows.size()-1;i>=0;--i)if(!ids.contains(m_rows[i].toMap().value("athleteId").toString())){beginRemoveRows({},i,i);m_rows.removeAt(i);endRemoveRows();}
    for(int i=0;i<rows.size();++i){const auto id=rows[i].toMap().value("athleteId");int at=i;while(at<m_rows.size()&&m_rows[at].toMap().value("athleteId")!=id)++at;
        if(at==m_rows.size()){beginInsertRows({},i,i);m_rows.insert(i,rows[i]);endInsertRows();}
        else if(at!=i){beginMoveRows({},at,at,{},i);m_rows.move(at,i);endMoveRows();}
        if(m_rows[i]!=rows[i]){m_rows[i]=rows[i];emit dataChanged(index(i),index(i));}
    }
    emit countChanged();
}
QHash<int,QByteArray> QuickRosterCountryRows::roleNames() const { QHash<int,QByteArray> out;for(int i=0;i<countryRoles.size();++i)out[Qt::UserRole+1+i]=countryRoles[i];return out; }
QVariant QuickRosterCountryRows::data(const QModelIndex &index,int role) const { if(!index.isValid()||index.row()<0||index.row()>=m_rows.size())return {};const int column=role-Qt::UserRole-1;return column>=0&&column<countryRoles.size()?m_rows[index.row()].toMap().value(countryRoles[column]):QVariant(); }
void QuickRosterCountryRows::sync(const QVariantList &rows) {
    const int oldCount=m_rows.size();QSet<QString> countries;for(const auto &row:rows)countries.insert(row.toMap().value("country").toString());
    for(int i=m_rows.size()-1;i>=0;--i)if(!countries.contains(m_rows[i].toMap().value("country").toString())){beginRemoveRows({},i,i);m_rows.removeAt(i);endRemoveRows();}
    for(int i=0;i<rows.size();++i){const auto code=rows[i].toMap().value("country");int at=i;while(at<m_rows.size()&&m_rows[at].toMap().value("country")!=code)++at;
        if(at==m_rows.size()){beginInsertRows({},i,i);m_rows.insert(i,rows[i]);endInsertRows();}
        else if(at!=i){beginMoveRows({},at,at,{},i);m_rows.move(at,i);endMoveRows();}
        if(m_rows[i]!=rows[i]){m_rows[i]=rows[i];emit dataChanged(index(i),index(i));}
    }
    if(oldCount!=m_rows.size())emit countChanged();
}
QString QuickRoster::key(Jumper *jumper) { return QString::number(reinterpret_cast<quintptr>(jumper),16); }
QuickRoster::QuickRoster(QWidget *source,QObject *parent):QObject(parent),m_source(source),m_library(new QuickRosterRows(this)),m_ordered(new QuickRosterRows(this)),m_groupedRows(new QuickRosterRows(this)),m_groupedLibrary(new QuickRosterRows(this)),m_limitRows(new QuickRosterCountryRows(this)){
    m_grouped=savedList();sync();
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);config && config->checkBox_singleCompetitionQualifications)
        connect(config->checkBox_singleCompetitionQualifications,&QCheckBox::toggled,this,[this]{refresh();});
}
bool QuickRoster::locked() const {
    auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);
    return config && config->startListLocked();
}
bool QuickRoster::membership() const { return !qobject_cast<TeamEditorWidget *>(m_source); }
bool QuickRoster::savedList() const { return qobject_cast<JumpersListEditorWindow *>(m_source) || qobject_cast<SimulationSaveManagerWindow *>(m_source); }
void QuickRoster::setGrouped(bool value) { if(!savedList() || m_grouped==value)return; m_grouped=value;emit changed(); }
void QuickRoster::setSeasonRoster(const QString &id) {
    if(!qobject_cast<SimulationSaveManagerWindow *>(m_source) || id==m_seasonRosterId)return;
    m_seasonRosterId=id;m_hasUndo=false;m_undo.clear();m_undoLimits.clear();m_undoLimitChange=false;m_marked.clear();m_candidateMarked.clear();m_query.clear();m_orderQuery.clear();m_country=0;
    m_current.clear();m_pool.clear();m_countryCodes.clear();
    QTimer::singleShot(0,this,[this]{sync();});
}
QMap<QString,int> QuickRoster::readCountryLimits() const {
    if(auto *editor=qobject_cast<JumpersListEditorWindow *>(m_source))return editor->getCountryLimits();
    if(auto *manager=qobject_cast<SimulationSaveManagerWindow *>(m_source))for(const auto &list:manager->getSimulationSave()->getJumpersLists())if(list.getId()==m_seasonRosterId)return list.getCountryLimits();
    return {};
}
void QuickRoster::writeCountryLimits(const QMap<QString,int> &limits) {
    if(auto *editor=qobject_cast<JumpersListEditorWindow *>(m_source))editor->setCountryLimits(limits);
    if(auto *manager=qobject_cast<SimulationSaveManagerWindow *>(m_source))manager->setRosterCountryLimits(m_seasonRosterId,limits);
}
void QuickRoster::refreshCountryLimits(bool updateModel) {
    if(!savedList()){m_countryLimits.clear();if(updateModel)m_limitRows->sync({});return;}
    const auto limits=readCountryLimits();QStringList codes;
    for(const auto &code:m_countryCodes)if(code.size()==3 && std::all_of(code.cbegin(),code.cend(),[](QChar c){return c.unicode()>='A' && c.unicode()<='Z';}))codes.append(code);
    for(auto it=limits.cbegin();it!=limits.cend();++it)if(!codes.contains(it.key()))codes.append(it.key());
    codes.sort();QVariantList rows;QHash<QString,int> counts;
    for(auto *jumper:m_current)++counts[jumper->getCountryCode().trimmed().toUpper()];
    for(const auto &code:codes){const int count=counts.value(code,0);
        const int limit=limits.value(code,-1);
        rows.append(QVariantMap{{"country",code},{"flag",flagSource(code)},{"count",count},{"limit",limit},{"over",limit>=0 && count>limit}});
    }
    m_countryLimits=rows;if(updateModel)m_limitRows->sync(rows);
}
int QuickRoster::exceededCountries() const {
    int count=0;for(const auto &row:countryLimits())if(row.toMap().value("over").toBool())++count;return count;
}
bool QuickRoster::setCountryLimit(const QString &country,int limit) {
    if(!savedList())return false;
    const auto currentLimits=readCountryLimits();
    SaveJumpersList validated;validated.setCountryLimits(currentLimits);
    if(!validated.setCountryLimit(country,limit))return false;
    if(currentLimits==validated.getCountryLimits())return true;
    m_undoLimits=currentLimits;m_undoLimitChange=true;m_hasUndo=true;
    writeCountryLimits(validated.getCountryLimits());
    // Keep the focused text field intact until its editingFinished callback returns.
    refreshCountryLimits(false);
    QTimer::singleShot(0,this,[this]{m_limitRows->sync(m_countryLimits);emit changed();});
    return true;
}
bool QuickRoster::active() const {
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source))return (config->seasonCompetition?config->seasonCompetition->getRules().getCompetitionType():config->competitionRulesEditor->getCompetitionTypeFromInput())==CompetitionRules::Individual;
    return true;
}
int QuickRoster::activeLimit() const { auto *team=qobject_cast<TeamEditorWidget *>(m_source);return team?team->getJumpersCount():0; }
QVector<Jumper *> QuickRoster::read() const {
    if(auto *manager=qobject_cast<SimulationSaveManagerWindow *>(m_source)){for(const auto &list:manager->getSimulationSave()->getJumpersLists())if(list.getId()==m_seasonRosterId)return list.getJumpers();return {};}
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source)){
        if(teams() && config->teamSquadsLocked()){QVector<Jumper *> fixed;for(const auto &team:config->competitionTeams)for(auto *j:team.getJumpers())if(j && !fixed.contains(j))fixed.append(j);return fixed;}
        return config->type==CompetitionConfigWindow::SingleCompetition?config->competitionJumpers:config->seasonCompetitionJumpers;
    }
    if(auto *list=qobject_cast<JumpersListEditorWindow *>(m_source))return list->getSelectedJumpers();
    if(auto *team=qobject_cast<TeamEditorWidget *>(m_source))return team->getJumpers();
    return {};
}
QVector<Jumper *> QuickRoster::candidates() const {
    if(auto *manager=qobject_cast<SimulationSaveManagerWindow *>(m_source))return manager->getSimulationSave()->availableJumpers();
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source)){
        if(teams())return config->teamEligibilityPool();
        if(config->type==CompetitionConfigWindow::SingleCompetition)return config->availableJumpers();
        if(!config->simulationSave||!config->seasonCompetition)return {};
        auto pool=config->simulationSave->availableJumpers();auto *event=config->seasonCompetition;
        for(auto *main:config->simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference())if(main->getTrialRound()==event){event=main;break;}
        if(event->getAdvancementCompetition()&&!event->getAdvancementCompetition()->getCancelled())pool=IndividualCompetitionManager::getFilteredJumpersAfterQualifications(event,pool);
        else if(event->getAdvancementClassification())pool=IndividualCompetitionManager::getFilteredJumpersByClassification(event,event->getAdvancementClassification(),pool);
        return pool;
    }
    if(auto *list=qobject_cast<JumpersListEditorWindow *>(m_source))return list->getAllJumpers();
    return read();
}
void QuickRoster::sync(){
    const auto current=qobject_cast<TeamEditorWidget *>(m_source)?read():unique(read());auto pool=unique(candidates());
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);config&&config->type==CompetitionConfigWindow::SingleCompetition && !config->usesCanonicalCatalog())pool=unique(pool+m_pool+current);
    else pool=unique(pool+current);
    if(current==m_current&&pool==m_pool&&!m_countryCodes.isEmpty()&&m_presetNames==presets())return;
    m_presetNames=presets();
    if(current!=m_current){m_hasUndo=false;m_undo.clear();m_undoLimits.clear();m_undoLimitChange=false;}m_current=current;m_pool=pool;
    const auto previousCountry=m_country>0?m_countryCodes.value(m_country-1):QString();
    m_countryCodes.clear();
    for(auto *j:m_pool){const auto code=j->getCountryCode().trimmed().toUpper();if(!m_countryCodes.contains(code))m_countryCodes.append(code);}
    m_countryCodes.sort();
    m_country=previousCountry.isEmpty()?0:m_countryCodes.indexOf(previousCountry)+1;
    refresh();
}
QStringList QuickRoster::countries() const { auto out=m_countryCodes;out.prepend(tr("Wszystkie kraje"));return out; }
QStringList QuickRoster::presets() const { QStringList out;if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);config&&config->simulationSave)for(const auto &list:config->simulationSave->getJumpersLists())out.append(list.getName());return out; }
QVector<Jumper *> QuickRoster::visiblePool() const { QVector<Jumper *> out;for(auto *j:m_pool)if(matches(j,m_query)&&(!m_country||j->getCountryCode().trimmed().toUpper()==m_countryCodes.value(m_country-1)))out.append(j);return out; }
void QuickRoster::refresh(){
    QSet<QString> existing;for(auto *j:m_current)existing.insert(key(j));m_marked.intersect(existing);
    auto available=visiblePool();
    QSet<QString> poolIds;for(auto *j:m_pool)poolIds.insert(key(j));m_candidateMarked.intersect(poolIds);
    for(auto *j:m_current)m_candidateMarked.remove(key(j));
    QHash<QString,QString> flags;
    const auto flag=[&flags](const QString &country){
        auto entry=flags.constFind(country);
        if(entry==flags.cend())entry=flags.insert(country,flagSource(country));
        return entry.value();
    };
    QVariantList library,ordered;
    for(auto *j:available){
        const auto id=key(j);
        library.append(QVariantMap{{"athleteId",id},{"athleteName",j->getNameAndSurname()},{"countryCode",j->getCountryCode()},{"flagSource",flag(j->getCountryCode())},{"included",existing.contains(id)},{"marked",m_candidateMarked.contains(id)}});
    }
    const int limit=activeLimit();
    bool reverseBibs=false;
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);config && !teams()){
        const auto rounds=config->seasonCompetition?config->seasonCompetition->getRules().getRounds():config->competitionRulesEditor->getRoundsFromInput();
        reverseBibs=!rounds.isEmpty() && rounds.first().reverseBibs;
    }
    for(int i=0;i<m_current.size();++i){auto *j=m_current[i];if(!matches(j,m_orderQuery))continue;
        if(!j){ordered.append(QVariantMap{{"athleteId",QString("vacant:%1").arg(i)},{"athleteName",tr("Wolne miejsce")},{"countryCode",QString()},{"flagSource",QString()},{"included",true},{"marked",false},{"position",i+1},{"activeSlot",i<limit}});continue;}
        ordered.append(QVariantMap{{"athleteId",key(j)},{"athleteName",j->getNameAndSurname()},{"bibNumber",reverseBibs?int(m_current.size())-i:0},{"countryCode",j->getCountryCode()},{"flagSource",flag(j->getCountryCode())},{"included",true},{"marked",m_marked.contains(key(j))},{"position",i+1},{"activeSlot",!limit||i<limit}});}
    auto grouped=ordered;
    if(savedList())std::stable_sort(grouped.begin(),grouped.end(),[](const QVariant &a,const QVariant &b){return a.toMap().value("countryCode").toString().compare(b.toMap().value("countryCode").toString(),Qt::CaseInsensitive)<0;});
    else grouped.clear();
    auto groupedLibrary=library;
    if(savedList())std::stable_sort(groupedLibrary.begin(),groupedLibrary.end(),[](const QVariant &a,const QVariant &b){return a.toMap().value("countryCode").toString().compare(b.toMap().value("countryCode").toString(),Qt::CaseInsensitive)<0;});
    else groupedLibrary.clear();
    m_library->sync(library);m_groupedLibrary->sync(groupedLibrary);m_ordered->sync(ordered);m_groupedRows->sync(grouped);refreshCountryLimits();emit changed();
}
void QuickRoster::setQuery(const QString &value){if(m_query==value)return;m_query=value;refresh();}
void QuickRoster::setOrderQuery(const QString &value){if(m_orderQuery==value)return;m_orderQuery=value;refresh();}
void QuickRoster::setCountry(int value){if(value<0||value>m_countryCodes.size()||value==m_country)return;m_country=value;refresh();}
Jumper *QuickRoster::jumper(const QString &id) const { for(auto *j:m_pool)if(key(j)==id)return j;return nullptr; }
void QuickRoster::write(const QVector<Jumper *> &value){
    if(locked())return;
    if(auto *manager=qobject_cast<SimulationSaveManagerWindow *>(m_source)){manager->setRosterMembers(m_seasonRosterId,value);return;}
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source)){
        if(teams()){config->setTeamEligibility(value);return;}
        auto &startList=config->type==CompetitionConfigWindow::SingleCompetition
            ? config->competitionJumpers : config->seasonCompetitionJumpers;
        const bool sameSize=startList.size()==value.size();
        startList=value;
        auto *model=config->jumpersListView->getListModel();
        if(sameSize && model && !value.isEmpty())
            emit model->dataChanged(model->index(0,0),model->index(value.size()-1,0));
        else if(!sameSize || !model)
            config->jumpersListView->setupListModel();
        if(config->usesCanonicalCatalog())config->updateCanonicalReadiness();
        else if(config->getWeatherSetup())config->updateCanonicalGateSuggestion();
        if(config->KOGroupsList && knockout()){
            auto &groups=config->seasonCompetition?config->seasonCompetitionGroups:config->competitionGroups;
            const auto rules=config->seasonCompetition?config->seasonCompetition->getRules():config->competitionRulesEditor->getCompetitionRulesFromWidgetInputs();
            auto round=rules.getRounds().first();
            const int choice=config->comboBox_groupsSelectionType->currentIndex();
            const int method=choice>0?choice-1:config->seasonCompetition?round.getKoGroupsSelectionType():-1;
            const auto assigned=KOGroup::getJumpersFromGroups(&groups);
            const QSet<Jumper *> assignedSet(assigned.cbegin(),assigned.cend());
            const QSet<Jumper *> selectedSet(value.cbegin(),value.cend());
            if(assigned.size()!=value.size() || assignedSet!=selectedSet){
                auto jumpers=value;
                groups=method>=0?KOGroup::constructKOGroups(&round,&jumpers,method,config->seasonCompetition,
                    [config](Jumper *j){return config->currentPotential(j);}):QVector<KOGroup>();
                config->KOGroupsList->fillListLayout();
            }
        }
    }else if(auto *list=qobject_cast<JumpersListEditorWindow *>(m_source)){
        list->setSelectedJumpers(value);list->updateUnselectedJumpers();list->getSelectedJumpersListView()->setupListModel();list->getUnselectedJumpersListView()->setupListModel();
    }else if(auto *team=qobject_cast<TeamEditorWidget *>(m_source))team->setJumpers(value);
}
void QuickRoster::apply(QVector<Jumper *> value){
    if(locked())return;
    const bool lineup=qobject_cast<TeamEditorWidget *>(m_source);if(lineup){for(int i=value.size()-1;i>=activeLimit();--i)if(!value[i])value.removeAt(i);}else value=unique(value);if(value==m_current)return;
    for(auto *j:value)if((j || !lineup) && !m_pool.contains(j))return;
    if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);config && teams()){m_undoTeams=config->competitionTeams;m_undoEligibility=true;}
    m_undo=m_current;m_undoLimits.clear();m_undoLimitChange=false;m_hasUndo=true;m_current=value;write(value);refresh();}
void QuickRoster::toggle(const QString &id){sync();if(!membership())return;auto *j=jumper(id);if(!j)return;auto next=m_current;if(next.contains(j))next.removeAll(j);else next.append(j);apply(next);}
void QuickRoster::addVisible(){sync();if(!membership())return;auto next=m_current;for(auto *j:visiblePool())if(!next.contains(j))next.append(j);apply(next);}
void QuickRoster::selectCandidate(const QString &id){auto *j=jumper(id);if(!j||m_current.contains(j))return;if(m_candidateMarked.contains(id))m_candidateMarked.remove(id);else m_candidateMarked.insert(id);refresh();}
void QuickRoster::addMarkedCandidates(){sync();if(!membership())return;auto next=m_current;for(auto *j:m_pool)if(m_candidateMarked.contains(key(j))&&!next.contains(j))next.append(j);apply(next);}
void QuickRoster::include(const QString &id){sync();if(!membership())return;auto *j=jumper(id);if(!j||m_current.contains(j))return;auto next=m_current;next.append(j);apply(next);}
void QuickRoster::removeVisible(){sync();if(!membership())return;auto next=m_current;for(auto *j:visiblePool())next.removeAll(j);apply(next);}
void QuickRoster::mark(const QString &id,int modifiers){
    auto *j=jumper(id);if(!j||!m_current.contains(j))return;
    if((modifiers&Qt::ShiftModifier)&&!m_anchor.isEmpty()){int a=0,b=m_current.indexOf(j);for(int i=0;i<m_current.size();++i)if(key(m_current[i])==m_anchor)a=i;m_marked.clear();for(int i=qMin(a,b);i<=qMax(a,b);++i)m_marked.insert(key(m_current[i]));}
    else if(modifiers&Qt::ControlModifier){if(m_marked.contains(id))m_marked.remove(id);else m_marked.insert(id);m_anchor=id;}
    else {m_marked={id};m_anchor=id;}refresh();
}
void QuickRoster::markAll(){m_marked.clear();for(const auto &row:m_current)if(row && matches(row,m_orderQuery))m_marked.insert(key(row));refresh();}
void QuickRoster::removeMarked(){sync();if(!membership())return;auto next=m_current;for(int i=next.size()-1;i>=0;--i)if(m_marked.contains(key(next[i])))next.removeAt(i);apply(next);}
void QuickRoster::moveBefore(const QString &id,const QString &target,bool after){
    sync();auto *source=jumper(id),*destination=jumper(target);
    if(source && target.startsWith("vacant:") && qobject_cast<TeamEditorWidget *>(m_source)){
        bool ok=false;const int slot=target.mid(7).toInt(&ok);if(ok && slot>=0 && slot<m_current.size() && !m_current[slot] && m_current.contains(source)){auto next=m_current;qSwap(next[next.indexOf(source)],next[slot]);apply(next);}return;
    }
    if(!source||!destination||!m_current.contains(source)||!m_current.contains(destination)||source==destination)return;
    if(qobject_cast<TeamEditorWidget *>(m_source)){auto next=m_current;qSwap(next[next.indexOf(source)],next[next.indexOf(destination)]);m_marked={id};apply(next);return;}
    if(!m_marked.contains(id))m_marked={id};if(m_marked.contains(target))return;
    QVector<Jumper *> remaining;for(auto *j:m_current)if(!m_marked.contains(key(j)))remaining.append(j);
    moveMarked(remaining.indexOf(destination)+(after?1:0)+1);
}
void QuickRoster::moveMarked(int position){
    sync();if(locked() || m_marked.isEmpty())return;
    QVector<Jumper *> block,next;for(auto *j:m_current)if(m_marked.contains(key(j)))block.append(j);else next.append(j);
    const int at=qBound(1,position,int(next.size())+1)-1;for(int i=0;i<block.size();++i)next.insert(at+i,block[i]);apply(next);
}
void QuickRoster::step(int direction){sync();if(direction!=-1&&direction!=1)return;auto next=m_current;if(direction<0){for(int i=1;i<next.size();++i)if(m_marked.contains(key(next[i]))&&!m_marked.contains(key(next[i-1])))qSwap(next[i],next[i-1]);}else for(int i=next.size()-2;i>=0;--i)if(m_marked.contains(key(next[i]))&&!m_marked.contains(key(next[i+1])))qSwap(next[i],next[i+1]);apply(next);}
void QuickRoster::sort(const QString &key){sync();if(locked())return;auto next=m_current;
    const auto positions=isolateSelection(next,[&](int i){return m_marked.contains(QuickRoster::key(next[i]));});
    if(key=="random"){std::mt19937 engine(std::random_device{}());std::shuffle(next.begin(),next.end(),engine);}else if(key=="overall-asc"||key=="overall-desc")std::stable_sort(next.begin(),next.end(),[&](auto *a,auto *b){const double left=a->getSimulationProfile()?a->getSimulationProfile()->overall:0;const double right=b->getSimulationProfile()?b->getSimulationProfile()->overall:0;return key=="overall-asc"?left<right:left>right;});else if(key=="name"||key=="country")std::stable_sort(next.begin(),next.end(),[&](auto *a,auto *b){return QString::localeAwareCompare(key=="name"?a->getNameAndSurname():a->getCountryCode(),key=="name"?b->getNameAndSurname():b->getCountryCode())<0;});else return;restoreSlots(next,m_current,positions);apply(next);}
void QuickRoster::undo(){sync();if(!m_hasUndo)return;if(m_undoLimitChange){writeCountryLimits(m_undoLimits);m_hasUndo=false;m_undoLimitChange=false;m_undoLimits.clear();refreshCountryLimits();emit changed();return;}const auto previous=m_undo;m_hasUndo=false;m_undo.clear();m_current=previous;write(previous);
    if(m_undoEligibility){if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_source)){config->competitionTeams=m_undoTeams;if(config->teamsSquadsModel)config->teamsSquadsModel->setupTreeItems();}m_undoTeams.clear();m_undoEligibility=false;}
    refresh();}
void QuickRoster::applyPreset(int index,int operation){if(operation==3){sync();if(index<0){apply(m_pool);return;}auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);if(config && config->simulationSave && index<config->simulationSave->getJumpersListsReference().size()){QVector<Jumper *> next;for(auto *j:config->simulationSave->getJumpersListsReference()[index].getJumpers())if(m_pool.contains(j))next.append(j);if(config->simulationSave->getJumpersListsReference()[index].getJumpers().isEmpty())next=m_pool;apply(next);}return;}sync();auto *config=qobject_cast<CompetitionConfigWindow *>(m_source);if(!config||!config->simulationSave||!membership()||index<0||index>=config->simulationSave->getJumpersListsReference().size())return;const auto members=config->simulationSave->getJumpersListsReference()[index].getJumpers();auto next=m_current;if(operation==0){for(auto *j:members)if(m_pool.contains(j)&&!next.contains(j))next.append(j);}else if(operation==1){for(auto *j:members)next.removeAll(j);}else if(operation==2){next.clear();for(auto *j:members)if(m_current.contains(j))next.append(j);for(auto *j:m_current)if(!next.contains(j))next.append(j);}else return;apply(next);}

bool QuickRoster::teams() const {
    auto *c=qobject_cast<CompetitionConfigWindow *>(m_source);if(!c)return false;
    return (c->seasonCompetition?c->seasonCompetition->getRules():c->competitionRulesEditor->getCompetitionRulesFromWidgetInputs()).getCompetitionType()==CompetitionRules::Team;
}
bool QuickRoster::knockout() const {
    auto *c=qobject_cast<CompetitionConfigWindow *>(m_source);if(!c||teams())return false;
    if(!c->seasonCompetition && c->checkBox_singleCompetitionQualifications && c->checkBox_singleCompetitionQualifications->isChecked())return false;
    const auto rules=c->seasonCompetition?c->seasonCompetition->getRules():c->competitionRulesEditor->getCompetitionRulesFromWidgetInputs();
    return !rules.getRounds().isEmpty() && rules.getRounds().first().getKO();
}
void QuickRoster::tool(const QString &operation) {
    sync();auto *c=qobject_cast<CompetitionConfigWindow *>(m_source);
    if(!c || locked() || knockout())return;
    try {
    const bool team=teams();auto next=m_current;auto teamList=c->competitionTeams;
    QVector<int> positions;
    if(operation!="copy-exact"){
        if(team && c->teamsTreeView){
            auto *selection=c->teamsTreeView->getTreeView()->selectionModel();
            if(selection)positions=isolateSelection(teamList,[&](int i){return selection->rowIntersectsSelection(i,{});});
        }else if(!team)positions=isolateSelection(next,[&](int i){return m_marked.contains(key(next[i]));});
    }
    QHash<QString,double> scores;QHash<QString,int> countries;
    const auto id=[&](Jumper *j){return c->simulationSave?(j?j->getIDStr():QString()):QuickResults::key(j);};
    const auto teamKey=[](const Team &t){return t.getCountryCode();};
    std::mt19937 random(std::random_device{}());
    if(operation=="countries-manual") {
        QDialog dialog(c);dialog.setWindowTitle(tr("Kolejność krajów"));auto *layout=new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel(tr("Przeciągnij kraje, aby ustalić kolejność."),&dialog));
        auto *list=new QListWidget(&dialog);list->setDragDropMode(QAbstractItemView::InternalMove);
        QStringList codes;for(auto *j:next)if(!codes.contains(j->getCountryCode()))codes.append(j->getCountryCode());
        list->addItems(codes);layout->addWidget(list);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        if(dialog.exec()!=QDialog::Accepted)return;
        for(int i=0;i<list->count();++i)countries[list->item(i)->text()]=i;
    } else if(operation=="copy-order" || operation=="copy-exact" || operation=="results" || operation=="classification") {
        if(!c->simulationSave){
            const auto files=QuickResults::files(team);
            const int index=property("toolSourceIndex").toInt();
            if(operation=="classification" || index<0 || index>=files.size())return;
            const auto saved=QuickResults::read(files[index]);
            const auto results=saved["results"].toObject();
            QStringList order;
            for(auto item:saved["order"].toArray())order.append(item.toString());
            if(operation=="results"){
                for(auto it=results.begin();it!=results.end();++it){
                    const int rank=it.value().toObject()["position"].toInt();
                    if(rank>0)scores[it.key()]=-rank;
                }
            }else{
                for(int i=0;i<order.size();++i)scores[order[i]]=i;
                if(operation=="copy-exact"){
                    if(team){
                        const auto count=c->competitionRulesEditor->getJumpersCountInTeam();
                        for(const auto &candidate:Team::constructTeamsVectorByJumpersList(m_current,count))
                            if(!Team::containsTeamByCode(teamList,teamKey(candidate)))teamList.append(candidate);
                        for(int i=teamList.size()-1;i>=0;--i)if(!scores.contains(teamKey(teamList[i])))teamList.removeAt(i);
                    }else{
                        next.clear();
                        for(auto *j:m_pool)if(j && scores.contains(id(j)))next.append(j);
                    }
                }
            }
            bool matched=false;
            if(team){for(const auto &t:teamList)if(scores.contains(teamKey(t)))matched=true;}
            else for(auto *j:next)if(scores.contains(id(j)))matched=true;
            if(!matched){QMessageBox::information(c,tr("Lista startowa"),tr("Brak wspólnych uczestników z tym konkursem."));return;}
        }else{
        QDialog dialog(c);dialog.setWindowTitle(operation=="classification"?tr("Wybierz klasyfikację"):tr("Wybierz konkurs"));
        auto *layout=new QVBoxLayout(&dialog);auto *season=new QComboBox(&dialog);auto *source=new QComboBox(&dialog);layout->addWidget(season);layout->addWidget(source);
        QVector<CompetitionInfo *> events;QVector<Classification *> classes;
        auto &seasons=c->simulationSave->getSeasonsReference();int current=0;
        for(int i=0;i<seasons.size();++i){season->addItem(tr("Sezon %1").arg(seasons[i].getSeasonNumber()));if(&seasons[i]==c->simulationSave->getActualSeason())current=i;}
        const auto fill=[&] {
            source->clear();events.clear();classes.clear();if(season->currentIndex()<0)return;
            for(auto *calendar:seasons[season->currentIndex()].getCalendars()) {
                if(!calendar)continue;
                if(operation=="classification") {
                    for(auto *entry:calendar->getClassifications())if(entry->getClassificationType()==(team?CompetitionRules::Team:CompetitionRules::Individual)){classes.append(entry);source->addItem(entry->getName());}
                } else {
                    const auto all=calendar->getCompetitions();
                    for(int i=all.size()-1;i>=0;--i){auto *event=all[i];if(!event || !event->getPlayed() || event->getCancelled() || event->getRules().getCompetitionType()!=(team?CompetitionRules::Team:CompetitionRules::Individual))continue;
                        events.append(event);auto *hill=event->getHill();QString name=hill?hill->getName()+" HS"+QString::number(hill->getHSPoint()):tr("Brak skoczni");
                        QStringList details;
                        if(event->getScheduledDate().isValid())details.append(QLocale().dayName(event->getScheduledDate().dayOfWeek(),QLocale::ShortFormat));
                        if(team)details.append("TEAM");
                        if(event->getSerieType()==CompetitionInfo::Qualifications)details.append("Q");
                        if(!details.isEmpty())name+=" ("+details.join(" ")+")";
                        source->addItem(hill?QIcon(CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower())):QIcon(),name);
                    }
                }
            }
        };
        connect(season,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[&]{fill();});season->setCurrentIndex(property("toolSourceProvided").toBool()?property("toolSourceSeason").toInt():current);fill();
        if(property("toolSourceProvided").toBool())source->setCurrentIndex(property("toolSourceIndex").toInt());
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        dialog.resize(440,160);if((!property("toolSourceProvided").toBool() && dialog.exec()!=QDialog::Accepted) || source->currentIndex()<0)return;
        if(operation=="classification") {
            if(source->currentIndex()>=classes.size())return;
            for(auto *result:classes[source->currentIndex()]->getRankedResults())if(result)scores[team?result->getTeamCode():id(result->getJumper())]=result->getPointsSum();
        } else {
            if(source->currentIndex()>=events.size())return;
            auto *event=events[source->currentIndex()];
            if(operation=="results") {
                auto standings=event->getResultsReference();
                standings.sortInDescendingOrder();
                for(const auto &result:qAsConst(standings.getResultsReference())){
                    const auto key=team?(result.getTeam()?teamKey(*result.getTeam()):QString()):id(result.getJumper());
                    if(!key.isEmpty() && result.getPosition()>0)scores.insert(key,-result.getPosition());
                }
            } else {
                QStringList order;
                if(team){for(const auto &t:event->getTeams())order.append(teamKey(t));}
                else for(auto *j:event->getStartList())order.append(id(j));
                if(operation=="copy-exact") {
                    if(!property("toolSourceProvided").toBool() && QMessageBox::question(c,tr("Zastąp listę startową"),tr("Zastąpić uczestników i kolejność listy startowej?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
                    if(team){
                        const auto rules=c->seasonCompetition?c->seasonCompetition->getRules():c->competitionRulesEditor->getCompetitionRulesFromWidgetInputs();
                        for(const auto &candidate:Team::constructTeamsVectorByJumpersList(m_current,rules.getJumpersInTeamCount()))
                            if(!Team::containsTeamByCode(teamList,teamKey(candidate)))teamList.append(candidate);
                        QVector<Team> copied;
                        for(const auto &key:order)for(const auto &t:teamList)if(teamKey(t)==key){copied.append(t);break;}
                        if(copied.isEmpty())return;
                        teamList=copied;
                    } else {
                        QVector<Jumper *> copied;
                        for(const auto &key:order)for(auto *j:m_pool)if(id(j)==key){copied.append(j);break;}
                        if(copied.isEmpty())return;
                        next=copied;
                    }
                }
                for(int i=0;i<order.size();++i)scores[order[i]]=i;
            }
        }
    }
    } else if(operation=="ovr" || operation=="strength") {
        const auto strength=[&](Jumper *j) {
            if(!j)return 0.;
            const auto profile=j->getSimulationProfile();
            return operation=="ovr"?(profile?double(profile->overall):0.):c->currentPotential(j,true);
        };
        if(team) {
            const int lineupSize=c->seasonCompetition?c->seasonCompetition->getRules().getJumpersInTeamCount():c->competitionRulesEditor->getJumpersCountInTeam();
            for(const auto &t:teamList){
                const auto lineup=t.getJumpers();
                const int starters=qMin(lineupSize,int(lineup.size()));
                double value=0;
                for(int i=0;i<starters;++i)value+=strength(lineup[i]);
                scores[teamKey(t)]=lineupSize>0?value/lineupSize:0;
            }
        }
        else for(auto *j:next)scores[id(j)]=strength(j);
    }
    const bool ranked=!scores.isEmpty() || operation=="results" || operation=="classification" || operation=="copy-order";
    if(team) {
        if(operation=="reverse")std::reverse(teamList.begin(),teamList.end());
        else if(operation=="random")std::shuffle(teamList.begin(),teamList.end(),random);
        else if(ranked){std::shuffle(teamList.begin(),teamList.end(),random);std::stable_sort(teamList.begin(),teamList.end(),[&](const Team &a,const Team &b){return scores.value(teamKey(a),-1e100)<scores.value(teamKey(b),-1e100);});}
        else if(operation=="name")std::stable_sort(teamList.begin(),teamList.end(),[&](const Team &a,const Team &b){return QString::localeAwareCompare(teamKey(a),teamKey(b))<0;});
        m_undo=m_current;
        m_undoTeams=c->competitionTeams;
        m_undoEligibility=true;
        m_undoLimitChange=false;
        m_hasUndo=true;
        restoreSlots(teamList,c->competitionTeams,positions);
        c->competitionTeams=teamList;
        if(c->teamsSquadsModel)c->teamsSquadsModel->setupTreeItems();
        emit changed();return;
    }
    if(operation=="reverse")std::reverse(next.begin(),next.end());
    else if(operation=="random")std::shuffle(next.begin(),next.end(),random);
    else if(ranked){std::shuffle(next.begin(),next.end(),random);std::stable_sort(next.begin(),next.end(),[&](Jumper *a,Jumper *b){return scores.value(id(a),-1e100)<scores.value(id(b),-1e100);});}
    else if(operation=="name")std::stable_sort(next.begin(),next.end(),[](Jumper *a,Jumper *b){return QString::localeAwareCompare(a->getSurname()+" "+a->getName(),b->getSurname()+" "+b->getName())<0;});
    else if(operation=="country" || operation=="countries-manual")std::stable_sort(next.begin(),next.end(),[&](Jumper *a,Jumper *b){return operation=="country"?QString::localeAwareCompare(a->getCountryCode(),b->getCountryCode())<0:countries.value(a->getCountryCode())<countries.value(b->getCountryCode());});
    restoreSlots(next,m_current,positions);
    apply(next);
    } catch(const std::exception &) {
        QMessageBox::warning(c,tr("Nie można ustalić kolejności"),tr("Sprawdź skocznię i ustawienia konkursu."));
    }
}

int QuickRoster::participantList() const {
    auto *c=qobject_cast<CompetitionConfigWindow *>(m_source);if(!c || !c->simulationSave)return 0;
    const auto &lists=c->simulationSave->getJumpersListsReference();
    const auto matches=[&](const SaveJumpersList &list){QSet<Jumper *> members;for(auto *j:list.getJumpers())if(m_pool.contains(j))members.insert(j);if(list.getJumpers().isEmpty())for(auto *j:m_pool)members.insert(j);QSet<Jumper *> selected;for(auto *j:m_current)selected.insert(j);return members==selected;};
    for(int i=0;i<lists.size();++i)if(lists[i].getId()==c->simulationSave->activeJumpersListId() && matches(lists[i]))return i+1;
    if(m_current.size()==m_pool.size())return 0;
    for(int i=0;i<lists.size();++i)if(matches(lists[i]))return i+1;
    return -1;
}
void QuickRoster::orderCountries(const QStringList &countries) {
    sync();if(locked())return;
    auto next=m_current;
    const auto positions=isolateSelection(next,[&](int i){return m_marked.contains(key(next[i]));});
    std::stable_sort(next.begin(),next.end(),[&](Jumper *a,Jumper *b){return countries.indexOf(a->getCountryCode())<countries.indexOf(b->getCountryCode());});
    restoreSlots(next,m_current,positions);
    apply(next);
}


void QuickRoster::sourceTool(const QString &operation,int season,int source) {
    if(operation!="copy-order" && operation!="copy-exact" && operation!="results" && operation!="classification")return;
    setProperty("toolSourceProvided",true);setProperty("toolSourceSeason",season);setProperty("toolSourceIndex",source);
    tool(operation);
    setProperty("toolSourceProvided",false);
}
QVariantMap QuickRoster::toolSources(const QString &operation,int chosen) const {
    auto *c=qobject_cast<CompetitionConfigWindow *>(m_source);
    QVariantList entries;QStringList names;
    if(c && !c->simulationSave && operation!="classification"){
        for(const auto &file:QuickResults::files(teams()))
            entries.append(QVariantMap{{"label",QuickResults::read(file)["name"].toString()},{"flag",QString()}});
    }
    if(!c || !c->simulationSave)return {{"seasons",names},{"seasonIndex",-1},{"entries",entries}};
    const auto &seasons=c->simulationSave->getSeasonsReference();int current=0;
    for(int i=0;i<seasons.size();++i){names.append(tr("Sezon %1").arg(seasons[i].getSeasonNumber()));if(&seasons[i]==c->simulationSave->getActualSeason())current=i;}
    if(chosen<0)chosen=current;
    if(chosen>=seasons.size())return {};
    for(auto *calendar:seasons[chosen].getCalendars()) {
        if(!calendar)continue;
        if(operation=="classification") {
            for(auto *entry:calendar->getClassifications())if(entry->getClassificationType()==(teams()?CompetitionRules::Team:CompetitionRules::Individual))
                entries.append(QVariantMap{{"label",entry->getName()},{"flag",QString()}});
        } else {
            const auto all=calendar->getCompetitions();
            for(int i=all.size()-1;i>=0;--i) {
                auto *event=all[i];if(!event || !event->getPlayed() || event->getCancelled() || event->getRules().getCompetitionType()!=(teams()?CompetitionRules::Team:CompetitionRules::Individual))continue;
                auto *hill=event->getHill();QString name=hill?hill->getName()+" HS"+QString::number(hill->getHSPoint()):tr("Brak skoczni");
                QStringList details;
                if(event->getScheduledDate().isValid())details.append(QLocale().dayName(event->getScheduledDate().dayOfWeek(),QLocale::ShortFormat));
                if(teams())details.append("TEAM");if(event->getSerieType()==CompetitionInfo::Qualifications)details.append("Q");
                if(!details.isEmpty())name+=" ("+details.join(" ")+")";
                entries.append(QVariantMap{{"label",name},{"flag",hill?flagSource(hill->getCountryCode()):QString()}});
            }
        }
    }
    return {{"seasons",names},{"seasonIndex",chosen},{"entries",entries}};
}

QVariantList QuickRoster::orderingCountries() const {
    QVariantList rows;QSet<QString> seen;
    for(auto *jumper:m_current)if(jumper && !seen.contains(jumper->getCountryCode())) {
        const auto code=jumper->getCountryCode();seen.insert(code);
        rows.append(QVariantMap{{"code",code},{"flag",flagSource(code)}});
    }
    return rows;
}

QVariantList QuickRoster::mcpRows()
{
    QVariantList rows;
    if(!qobject_cast<CompetitionConfigWindow *>(m_source) || teams() || knockout() || locked())return rows;
    sync();
    for(auto *j:m_current){
        if(!j)return {};
        rows.append(QVariantMap{{"id",j->getIDStr()},{"position",rows.size()+1},{"name",j->getNameAndSurname()},
            {"country",j->getCountryCode()},{"selected",m_marked.contains(key(j))}});
    }
    return rows;
}

void QuickRoster::mcpOrder(const QVector<int> &indices)
{
    if(indices.size()!=m_current.size())return;
    QVector<Jumper *> next;
    for(int index:indices)next.append(m_current.at(index));
    apply(next);
}
