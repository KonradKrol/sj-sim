#include "TeamResultsTreeModel.h"
#include "../../../competitions/PlaceMovement.h"
#include "../../../competitions/CompetitionAdvancement.h"
#include <QFont>
#include <QPixmap>
#include "../../../global/CountryFlagsManager.h"
#include "../../../global/Uuid.h"
#include "../../../global/GlobalDatabase.h"
#include "../../../utilities/functions.h"

extern Uuid globalIDGenerator;

TeamResultsTreeModel::TeamResultsTreeModel(TeamCompetitionManager * manager, QObject *parent)
    : QAbstractItemModel(parent), results(nullptr), teams(nullptr), manager(manager),
      teamsAdvanceStatuses(nullptr), lastTeam(nullptr)
{
    rootItem = new TreeItem({tr("Miejsce"), tr("Drużyna"), tr("Zawodnik"), tr("Punkty"), tr("Odległości (m)")});
    if(manager != nullptr)
    {
        results = manager->getResults();
        if(!manager->getRoundsTeamsReference().isEmpty())
            teams = &manager->getRoundsTeamsReference().first();
        teamsAdvanceStatuses = &manager->getTeamsAdvanceStatusesReference();
    }
}

QVariant TeamResultsTreeModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if(role == Qt::DisplayRole){
        if(orientation == Qt::Horizontal){
            return rootItem->data(section);
        }
    }
    else if(role == Qt::FontRole){
        QFont font("Quicksand Medium", 11);
        return font;
    }
    else if(role == Qt::ForegroundRole){
        return QColor(qRgb(0, 0, 0));
    }
    return QVariant();
}

QModelIndex TeamResultsTreeModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!hasIndex(row, column, parent))
        return QModelIndex();

    TreeItem *parentItem;

    if (!parent.isValid())
        parentItem = rootItem;
    else
        parentItem = static_cast<TreeItem*>(parent.internalPointer());

    TreeItem *childItem = parentItem->getChildItem(row);
    if (childItem)
        return createIndex(row, column, childItem);
    return QModelIndex();
}

QModelIndex TeamResultsTreeModel::parent(const QModelIndex &index) const
{
    if (!index.isValid())
        return QModelIndex();

    TreeItem *childItem = static_cast<TreeItem*>(index.internalPointer());
    TreeItem *parentItem = childItem->getParentItem();

    if (parentItem == rootItem)
        return QModelIndex();

    return createIndex(parentItem->row(), 0, parentItem);
}

int TeamResultsTreeModel::rowCount(const QModelIndex &parent) const
{
    TreeItem *parentItem;
    if (parent.column() > 0)
        return 0;

    if (!parent.isValid())
        parentItem = rootItem;
    else
        parentItem = static_cast<TreeItem*>(parent.internalPointer());


    return parentItem->childCount();
}

int TeamResultsTreeModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid()){
        return static_cast<TreeItem*>(parent.internalPointer())->columnCount();
    }
    return rootItem->columnCount();
}

QVariant TeamResultsTreeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    TreeItem *item = static_cast<TreeItem*>(index.internalPointer());

    auto *header=item;
    while(header && header->getParentItem()!=rootItem)header=header->getParentItem();
    auto *result=header && results && header->row()>=0 && header->row()<results->getResultsReference().size()?&results->getResultsReference()[header->row()]:nullptr;
    auto *team=result?result->getTeam():nullptr;
    if(role==CompetitionAdvancement::LatestJumpRole){
        if(!result || !results)return false;
        if(item==header)return results->containsLatestJump(*result);
        if(!team)return false;
        int row=0;
        for(auto *jumper:team->getJumpersReference())if(auto *member=result->getTeamJumperResult(jumper)){
            if(row++==item->row())return results->containsLatestJump(*member);
        }
        return false;
    }
    if(role==CompetitionAdvancement::PlaceChangeRole)return result && results && item==header?PlaceMovement::sincePreviousRound(*results,*result):0;
    const int roundStatus=result && result->isTeamDisqualified()?StartListCompetitorStatus::SureDroppedOut:manager && result && manager->getAdvanceStatusOfTeam(team)<0 && result->getScoringRound()<manager->getActualRound()?StartListCompetitorStatus::SureDroppedOut
        :manager && manager->getActualRound()<manager->effectiveRoundsCount()?manager->getAdvanceStatusOfTeam(team):-1;
    const int qualificationStatus=manager?manager->qualificationStatus(team):-1;
    if(role==CompetitionAdvancement::RoundStatusRole)return roundStatus;
    if(role==CompetitionAdvancement::QualificationStatusRole)return qualificationStatus==StartListCompetitorStatus::SureAdvanced && item!=header?-1:qualificationStatus;
    if(role==CompetitionAdvancement::QualificationTargetRole) {
        auto *target=manager?manager->nearestQualificationTarget():nullptr;
        return target && target->getHill()?target->getHill()->getName():QString();
    }
    if(role == Qt::DisplayRole)
    {
        return item->data(index.column());
    }
    else if(role == Qt::ToolTipRole)
    {
        return item->data(index.column());
    }
    else if(role == Qt::DecorationRole)
    {
        if(index.column() == 1 && item->getParentItem() == rootItem){
            QPixmap flagPixmap = CountryFlagsManager::getFlagPixmap(results->getResultsReference()[index.row()].getTeam()->getCountryCode().toLower()).scaled(QSize(24, 14));
            if(item->getParentItem() == rootItem)
            {
                flagPixmap = flagPixmap.scaled(QSize(35, 21));
            }
            return flagPixmap;
        }
    }
    else if(role == Qt::FontRole){
        QFont font("Quicksand Medium");
        font.setPointSize(8);
        if(item->getParentItem() == rootItem){ //jeśli jest to nagłówek drużyny
            font.setPointSize(11);
            if(index.column() == 3)
                font.setBold(true);
        }
        return font;
    }
    else if(role == Qt::ForegroundRole){
        if(roundStatus==StartListCompetitorStatus::SureDroppedOut || qualificationStatus==StartListCompetitorStatus::SureDroppedOut)return QColor(108,116,128);
        if(item->getParentItem() == rootItem)
            return QColor(qRgb(0, 0, 0));
        else
            return QColor(qRgb(30, 30, 30));
    }
    else if(role == Qt::BackgroundRole){
        if(item==header && result && (!manager || manager->checkCompetitionEnd())) {
            const int place=result->getPosition();
            if(place==1)return QColor(255,247,205);
            if(place==2)return QColor(232,232,232);
            if(place==3)return QColor(255,232,215);
        }
        if(roundStatus==StartListCompetitorStatus::SureDroppedOut || qualificationStatus==StartListCompetitorStatus::SureDroppedOut)return QColor(238,240,242);
        if(roundStatus==StartListCompetitorStatus::SureAdvanced)return QColor(245,255,248);
        if(lastTeam != nullptr && results != nullptr && item->getParentItem() == rootItem
            && index.row() < results->getResultsReference().count())
        {
            if(results->getResultByIndex(index.row())->getTeam() == lastTeam)
                return QColor(qRgb(232, 243, 255));
        }
        return QColor(253,253,249);
    }

    return QVariant();
}

Team *TeamResultsTreeModel::getLastTeam() const
{
    return lastTeam;
}

void TeamResultsTreeModel::setLastTeam(Team *newLastTeam)
{
    if(newLastTeam)lastTeam = newLastTeam;
}

CompetitionResults *TeamResultsTreeModel::getResults() const
{
    return results;
}

void TeamResultsTreeModel::setResults(CompetitionResults *newResults)
{
    results = newResults;
}

QVector<Team *> *TeamResultsTreeModel::getTeams() const
{
    return teams;
}

void TeamResultsTreeModel::setTeams(QVector<Team *> *newTeams)
{
    teams = newTeams;
}

TeamCompetitionManager *TeamResultsTreeModel::getManager() const
{
    return manager;
}

void TeamResultsTreeModel::setManager(TeamCompetitionManager *newManager)
{
    manager = newManager;
}

TreeItem *TeamResultsTreeModel::getRootItem() const
{
    return rootItem;
}

void TeamResultsTreeModel::setupTreeItems()
{
    TreeItem::deleteAllTreeItemsRecursively(rootItem);
    QVector<QVariant> headers{tr("Miejsce"),tr("Drużyna"),tr("Zawodnik"),tr("Punkty"),tr("Odległości (m)")};
    const int rounds=manager?manager->effectiveRoundsCount():results && results->getCompetition()?results->getCompetition()->getRules().getRounds().size():0;
    for(int round=1;round<=rounds;++round)headers.append(tr("%1 · pkt").arg(round));
    rootItem = new TreeItem(headers);
    if(results == nullptr)
        return;
    results->sortInDescendingOrder();
    for(auto & res : results->getResultsReference()){
        if(res.getTeam() == nullptr)
            continue;
        Country *country = GlobalDatabase::get()->getCountryByAlpha3(res.getTeam()->getCountryCode());
        const QString teamName = country != nullptr ? country->getName() : res.getTeam()->getCountryCode();
        QVector<QVariant> teamCells{res.isTeamDisqualified()?QString("DSQ"):QString::number(res.getPosition()),teamName,"",res.isTeamDisqualified()?QString::fromUtf8("—"):QString::number(res.getPointsSum(),'f',1),""};
        const int teamSize=results->getCompetition()?qMax(1,results->getCompetition()->getRules().getJumpersInTeamCount()):qMax(1,int(res.getTeam()->getJumpers().size()));
        for(int round=0;round<rounds;++round){double points=0;const int end=qMin((round+1)*teamSize,int(res.getJumps().size()));for(int j=round*teamSize;j<end;++j)points+=res.getJumps().at(j).getPoints();teamCells.append(end>round*teamSize?QVariant(QString::number(points,'f',1)):QVariant());}
        TreeItem * teamHeaderItem = new TreeItem(teamCells,rootItem);
        for(auto & jumper : res.getTeam()->getJumpersReference()){
            //Czy w resultsach jest już ten zawodnik?
            bool resultsContainsJumper = false;
            for(auto & jump : res.getJumps())
                if(jump.getJumper() == jumper){
                    resultsContainsJumper = true;
                    break;
                }
            if(resultsContainsJumper == true){
                double jumperPointsSum = 0;
                QStringList distances;
                for(auto & jump : res.getJumps()){
                    if(jump.getJumper() == jumper) {
                        jumperPointsSum += jump.getPoints();
                        distances.append((jump.getDSQ()?QString("DSQ"):QString::number(jump.getDistance(), 'f', 1))+(jump.getLanding().getType()==Landing::Fall?"*":""));
                    }
                }
                if(auto *member=res.getTeamJumperResult(jumper))jumperPointsSum=member->getPointsSum();
                QVector<QVariant> cells{"","",jumper->getNameAndSurname(),QString::number(jumperPointsSum,'f',1),distances.join(" · ")};
                QStringList series;for(const auto &jump:res.getJumps())if(jump.getJumper()==jumper)series.append(jump.getDNS()?QStringLiteral("DNS"):jump.getDSQ()?QStringLiteral("DSQ"):QString::number(jump.getPoints(),'f',1));
                for(int round=0;round<rounds;++round)cells.append(round<series.size()?QVariant(series[round]):QVariant());
                new TreeItem(cells,teamHeaderItem);
            }
        }
    }
}

QVector<QPair<Team *, int> > *TeamResultsTreeModel::getTeamsAdvanceStatuses() const
{
    return teamsAdvanceStatuses;
}

void TeamResultsTreeModel::setTeamsAdvanceStatuses(QVector<QPair<Team *, int> > *newTeamsAdvanceStatuses)
{
    teamsAdvanceStatuses = newTeamsAdvanceStatuses;
}
