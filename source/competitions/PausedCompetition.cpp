#include "PausedCompetition.h"
#include "CompetitionInfo.h"
#include "CompetitionManagers/IndividualCompetitionManager.h"
#include "CompetitionManagers/TeamCompetitionManager.h"
#include <QCoreApplication>
#include <QJsonArray>

namespace {
constexpr int format=1;
QString tr(const char *text) {return QCoreApplication::translate("PausedCompetition",text);}

QJsonArray ids(const QVector<Jumper *> &jumpers) {
    QJsonArray result;
    for(const auto *jumper:jumpers)result.append(jumper->getIDStr());
    return result;
}

// The old engine keeps its wind in these settings.
QJsonArray windSettings(const QVector<WindGenerationSettings> &settings) {
    QJsonArray result;
    for(const auto &entry:settings) {
        QJsonObject traits;
        for(const auto &trait:entry.getCharacteristics())traits[trait.getType()]=trait.getLevel();
        result.append(QJsonObject{{"direction",entry.getBaseDirection()},{"direction-instability",entry.getWindDirectionInstability()},
            {"strength",entry.getBaseWindStrength()},{"strength-instability",entry.getWindStrengthInstability()},{"traits",traits}});
    }
    return result;
}
QVector<WindGenerationSettings> windSettings(const QJsonArray &saved) {
    QVector<WindGenerationSettings> result;
    for(const auto &value:saved) {
        const auto entry=value.toObject();WindGenerationSettings settings;
        settings.setBaseDirection(entry["direction"].toDouble());settings.setWindDirectionInstability(entry["direction-instability"].toDouble());
        settings.setBaseWindStrength(entry["strength"].toDouble());settings.setWindStrengthInstability(entry["strength-instability"].toDouble());
        const auto traits=entry["traits"].toObject();
        for(auto it=traits.begin();it!=traits.end();++it)settings.insertCharacteristic(it.key(),it.value().toDouble());
        result.append(settings);
    }
    return result;
}
}

QJsonObject PausedCompetition::capture(AbstractCompetitionManager &manager)
{
    auto &competition=*manager.getCompetitionInfo();
    const auto earlier=competition.paused;competition.paused={}; // no save within a save
    QJsonObject state{{"round",manager.getActualRound()},{"gate",manager.getActualGate()},{"dsq",manager.getBaseDSQProbability()},
        {"qualifiers",manager.getAltQualifiersLimit()},{"qualifiers-fixed",manager.qualificationLimitFixed()},
        {"winds",windSettings(manager.getWindGenerationSettingsReference())}};
    QJsonArray gates,statuses,rounds,athletes;
    for(const int gate:manager.getRoundsStartingGatesReference())gates.append(gate);
    for(const auto &status:manager.getStartListStatusesReference())
        statuses.append(QJsonArray{status.getJumper()->getIDStr(),status.getJumpStatus(),status.getAdvanceStatus(),status.getQualifiedBy95HSRule()});
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(&manager)) {
        state["group"]=teams->getActualGroup();
        auto &all=competition.getTeamsReference();
        for(const auto &round:teams->getRoundsTeamsReference()) {
            QJsonArray order;
            for(const auto *team:round)for(int i=0;i<all.size();++i)if(&all[i]==team)order.append(i);
            rounds.append(order);
        }
        for(auto &team:all)for(const auto *jumper:team.getJumpersReference())athletes.append(jumper->getIDStr());
    } else if(auto *single=dynamic_cast<IndividualCompetitionManager *>(&manager)) {
        for(const auto &round:single->getRoundsJumpersReference())rounds.append(ids(round));
        athletes=rounds.isEmpty()?QJsonArray():rounds.first().toArray();
    }
    state["gates"]=gates;state["statuses"]=statuses;state["rounds"]=rounds;state["athletes"]=athletes;
    const QJsonObject result{{"format",format},{"competition",CompetitionInfo::getJsonObject(competition)},{"manager",state}};
    competition.paused=earlier;
    return result;
}

int PausedCompetition::rounds(const QJsonObject &saved)
{
    return saved["manager"].toObject()["round"].toInt();
}

bool PausedCompetition::changedSince(const QJsonObject &saved,CompetitionInfo &competition)
{
    const auto before=saved["competition"].toObject();
    auto rules=before["rules"].toObject(),now=CompetitionRules::getJsonObject(competition.getRules());
    for(auto *side:{&rules,&now}){side->remove("id");side->remove("name");}
    return rules!=now || before["hill-id"].toString()!=(competition.getHill()?competition.getHill()->getIDStr():QString());
}

std::unique_ptr<AbstractCompetitionManager> PausedCompetition::restore(const QJsonObject &saved,CompetitionInfo &competition,IdentifiableObjectsStorage &storage,QString &error)
{
    const auto stored=saved["competition"].toObject(),state=saved["manager"].toObject();
    const auto roundList=state["rounds"].toArray(),statusList=state["statuses"].toArray(),gateList=state["gates"].toArray(),athletes=state["athletes"].toArray();
    const int round=state["round"].toInt();
    if(saved["format"].toInt()!=format || round<1 || roundList.size()!=round || gateList.size()<round || statusList.isEmpty() || athletes.isEmpty()){error=tr("Zapis konkursu jest niepełny.");return {};}
    for(const auto &id:athletes)if(!storage.get(id.toString())){error=tr("W bazie nie ma już zawodnika, który skakał w tym konkursie.");return {};}
    if(!storage.get(stored["hill-id"].toString())){error=tr("W bazie nie ma już skoczni tego konkursu.");return {};}

    auto rebuilt=CompetitionInfo::getFromJson(stored,&storage);
    if(round>=rebuilt.getRulesPointer()->getRoundsReference().size()){error=tr("Zapis konkursu jest niepełny.");return {};}
    competition.setHill(rebuilt.getHill());
    competition.setRules(rebuilt.getRules());
    competition.setExceptionalRoundsCount(rebuilt.getExceptionalRoundsCount());
    competition.setJumpsImportance(rebuilt.getJumpsImportance());
    competition.simulationBalance=rebuilt.simulationBalance;competition.simulationModelRevision=rebuilt.simulationModelRevision;
    competition.setTeams(rebuilt.getTeams());competition.getTeamsReference().detach();
    competition.setRoundsKOGroups(rebuilt.getRoundsKOGroups());competition.getRoundsKOGroupsReference().detach();
    QVector<Jumper *> startList;
    for(const auto &id:stored["start-list"].toArray())if(auto *jumper=static_cast<Jumper *>(storage.get(id.toString())))startList.append(jumper);
    competition.setStartList(startList);
    competition.setResults(rebuilt.getResults());competition.linkResults(stored["results"].toObject());

    const bool team=competition.getRulesPointer()->getCompetitionType()==CompetitionRules::Team;
    std::unique_ptr<AbstractCompetitionManager> manager;
    if(team)manager=std::make_unique<TeamCompetitionManager>();else manager=std::make_unique<IndividualCompetitionManager>();
    manager->setCompetitionInfo(&competition);
    manager->setCompetitionRules(competition.getRulesPointer());
    manager->setResults(&competition.getResultsReference());
    manager->setActualGate(state["gate"].toInt());
    manager->setActualRound(round);
    manager->setBaseDSQProbability(state["dsq"].toInt());
    manager->setAltQualifiersLimit(state["qualifiers"].toInt());
    manager->setQualificationFixedLimit(state["qualifiers-fixed"].toBool());
    manager->setWindGenerationSettings(windSettings(state["winds"].toArray()));
    for(const auto &gate:gateList)manager->getRoundsStartingGatesReference().append(gate.toInt());
    for(const auto &value:statusList) {
        const auto entry=value.toArray();
        StartListCompetitorStatus status(static_cast<Jumper *>(storage.get(entry.at(0).toString())),entry.at(1).toInt(),entry.at(2).toInt());
        status.setQualifiedBy95HSRule(entry.at(3).toBool());
        if(!status.getJumper()){error=tr("W bazie nie ma już zawodnika, który skakał w tym konkursie.");return {};}
        manager->getStartListStatusesReference().append(status);
    }
    if(team) {
        auto *teams=static_cast<TeamCompetitionManager *>(manager.get());auto &all=competition.getTeamsReference();
        for(const auto &value:roundList) {
            QVector<Team *> order;
            for(const auto &index:value.toArray())if(index.toInt(-1)>=0 && index.toInt()<all.size())order.append(&all[index.toInt()]);
            teams->getRoundsTeamsReference().append(order);
        }
        teams->setActualGroup(state["group"].toInt());
        if(teams->getActualGroup()<1 || teams->getActualRoundTeamsReference().size()!=statusList.size()){error=tr("Zapis konkursu jest niepełny.");return {};}
    } else {
        auto *single=static_cast<IndividualCompetitionManager *>(manager.get());auto &groups=competition.getRoundsKOGroupsReference();
        for(const auto &value:roundList) {
            QVector<Jumper *> order;
            for(const auto &id:value.toArray())if(auto *jumper=static_cast<Jumper *>(storage.get(id.toString())))order.append(jumper);
            single->getRoundsJumpersReference().append(order);
        }
        if(groups.size()<round || single->getActualRoundJumpersReference().size()!=statusList.size()){error=tr("Zapis konkursu jest niepełny.");return {};}
        // Earlier rounds of a qualification may stand before the groups of this competition.
        for(int i=groups.size()-round;i<groups.size();++i)single->getRoundsKOGroupsReference().append(&groups[i]);
    }
    if(!manager->checkRoundEnd() || manager->checkCompetitionEnd()){error=tr("Zapis konkursu jest niepełny.");return {};}
    manager->setActualStartListIndex(manager->getStartListStatusesReference().size()-1);
    return manager;
}
