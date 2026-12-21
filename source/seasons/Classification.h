#ifndef ABSTRACTCLASSIFICATION_H
#define ABSTRACTCLASSIFICATION_H

#include <QMap>
#include "ClassificationScoring.h"
#include <QString>
#include <QJsonObject>
#include "../utilities/Identifiable.h"
#include "ClassificationSingleResult.h"
#include "../seasons/SeasonCalendar.h"
#include <memory>
#include <vector>

class Season;
class SimulationSave;

class Classification : public Identifiable
{
public:
    Classification(QString name = "");
    ~Classification();

    enum PunctationType{
        PointsForPlaces,
        CompetitionPoints
    };

    enum ClassificationType{
        Individual,
        Team
    };

    struct Contribution { Jumper *jumper=nullptr; QString country; double points=0; CompetitionSingleResult *result=nullptr; };
    // places: other places than the ones of the results, for standings that are only a forecast
    QVector<Contribution> contributions(CompetitionInfo *competition,const QHash<const CompetitionSingleResult *,int> &places={}) const;
    QVector<ClassificationSingleResult *> getRankedResults() const;
    ClassificationOptions getOptions() const { return options; }
    void setOptions(const ClassificationOptions &value) { options=value; }
    void copyConfiguration(const Classification &source);
    QString leaderBib() const { return bibColour; }
    void setLeaderBib(const QString &hex);
    void updatePositions();
    void updatePointsSums();
    void sortInDescendingOrder();
    void sortInAscendingOrder();

    ClassificationSingleResult * getResultOfIndividualJumper(Jumper * jumper);
    ClassificationSingleResult * getResultOfTeam(QString teamCode);
    ClassificationSingleResult * getResultByIndex(int index);

    static QVector<Classification *> getSpecificTypeClassifications(QVector<Classification *> classifications, int type);

    static Classification *getFromJson(QJsonObject obj, IdentifiableObjectsStorage * storage, int * oldId = nullptr);
    static QJsonObject getJsonObject(Classification *classification);

    QHash<Jumper *, QHash<CompetitionInfo *, int> > constructJumpersArchiveResults(Season * season, SeasonCalendar *calendar);
    QHash<QString, QHash<CompetitionInfo *, int> > constructTeamsArchiveResults(Season * season, SeasonCalendar *calendar);


private:
    ClassificationOptions options;
    QString bibColour = QStringLiteral("#FFD700"); // empty disables the leader bib
    QString name;
    short classificationType;
    short punctationType;
    QMap<int, double> pointsForPlaces;
    QMap<int, double> altPointsForPlaces;

    QVector<ClassificationSingleResult *> results;
    std::vector<std::shared_ptr<ClassificationSingleResult>> ownedResults;

public:
    short getClassificationType() const;
    void setClassificationType(short newClassificationType);
    QMap<int, double> getPointsForPlaces() const;
    QMap<int, double> &getPointsForPlacesReference();
    void setPointsForPlaces(const QMap<int, double> &newPointsForPlaces);
    QString getName() const;
    void setName(const QString &newName);
    short getPunctationType() const;
    void setPunctationType(short newPunctationType);
    QVector<ClassificationSingleResult *> getResults() const;
    QVector<ClassificationSingleResult *> & getResultsReference();
    // setResults/getResultsReference may borrow rows; heap rows use ownResult.
    void setResults(const QVector<ClassificationSingleResult *> &newResults);
    ClassificationSingleResult *ownResult(std::unique_ptr<ClassificationSingleResult> result);
    QMap<int, double> getAltPointsForPlaces() const;
    QMap<int, double> & getAltPointsForPlacesReference();
    void setAltPointsForPlaces(const QMap<int, double> &newAltPointsForPlaces);
};

#endif // ABSTRACTCLASSIFICATION_H
