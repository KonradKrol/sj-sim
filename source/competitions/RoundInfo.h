#ifndef ROUNDINFO_H
#define ROUNDINFO_H

#include <QVector>

class RoundInfo
{
public:
    RoundInfo(int count = 0, bool sortStartList = false);

    bool reverseBibs=false;
    bool renewBibs=false;
    int bib(int index,int size) const {return reverseBibs?size-index:index+1;}

    enum SortAfterGroupsType{
        BeforeLastGroup = 0,
        EachGroup,
        AfterFirstGroup,
        Never
    };

private:
    //Ogólne
    int count; //liczba zawodników/drużyn w danej rundzie
    bool sortStartList;
    bool resetPoints = false;
    QVector<double> previousRoundsWeights;

    //Konkursy drużynowe
    int sortAfterGroups;

    //Tryb K.O
    bool KO; //Określa czy ta runda jest rundą K.O
    int countInKOGroup; //Ilość zawodników w grupie K.O
    int advancingFromKOGroup; //Ilość zawodników awansujących z grupy K.O
    int koGroupsSelectionType; //Jak mają być ustalane grupy po przejściu do rundy KO. Manual sprawia że wyświetla się okno z doborem grup przez użytkownika.
    bool koWaitTogether = false; // in a round of pairs the first athlete waits for the other one at the bottom (3D view)
    //Ilość lucky looserów jest obliczana automatycznie na podstawie następnej rundy/następnego konkursu dla którego K.O jest kwalifikacjami
public:
    bool getResetPoints() const;
    void setResetPoints(bool reset);
    QVector<double> getPreviousRoundsWeights() const;
    void setPreviousRoundsWeights(const QVector<double> &weights);
    int getCount() const;
    void setCount(int newCount);
    bool getSortStartList() const;
    void setSortStartList(bool newSortStartList);
    int getSortAfterGroups() const;
    void setSortAfterGroups(int newSortAfterGroups);
    bool getKO() const;
    void setKO(bool newKO);
    int getAdvancingFromKOGroup() const;
    void setAdvancingFromKOGroup(int newAdvancingFromKOGroup);
    int getCountInKOGroup() const;
    void setCountInKOGroup(int newCountInKOGroup);
    int getKoGroupsSelectionType() const;
    void setKoGroupsSelectionType(int newKoGroupsSelectionType);
    bool getKoWaitTogether() const {return koWaitTogether;}
    void setKoWaitTogether(bool wait) {koWaitTogether=wait;}
};

#endif // ROUNDINFO_H
