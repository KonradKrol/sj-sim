#pragma once
#include "QuickCalendar.h"
#include "../Seasons/CalendarEditor/CalendarEditorWidget.h"
#include "../../global/GlobalDatabase.h"
#include <QJsonArray>
#include <QRegularExpression>

// A proposal contains values and IDs only. Resolve pointers again on acceptance.
struct McpCalendar {
    using Obj=QJsonObject;
    using Arr=QJsonArray;
    QuickCalendar &c;
    QHash<QString,Obj> rows,original;
    QStringList order,priority;
    QHash<QString,QString> names,bibs;
    QSet<QString> touched;
    QString name,roster;
    Obj defaults;
    explicit McpCalendar(QuickCalendar &calendar):c(calendar){}
    static QDate date(QString s){return QDate::fromString(s,Qt::ISODate);}
    static QString iso(CompetitionInfo *e){return e->getScheduledDate().toString(Qt::ISODate);}
    static QString id(CompetitionInfo *e){return e?e->getIDStr():QString();}
    auto hills()const{return c.m_editor->getModel()->getHillsList();}
    auto rules()const{return c.m_editor->getModel()->getRulesList();}
    int ruleIndex(CompetitionInfo *e)const{
        for(int i=0;i<rules()->size();++i)if(rules()->at(i).getIDStr()==e->getRules().getIDStr())return i+1;
        return 0;
    }
    Obj read(){
        if(!c.m_calendar || !c.m_editor)return {};
        name=c.calendarName();roster=c.rosterId();defaults=c.m_calendar->defaultRules;
        Arr events,definitions;
        int n=0;
        for(const auto &rule:*rules())definitions.append(Obj{{"index",++n},{"name",rule.getName()},
            {"team",rule.getCompetitionType()==CompetitionRules::Team},{"id",rule.getIDStr()}});
        for(auto *cl:c.m_calendar->getClassificationsReference()){
            const auto key=cl->getIDStr();priority<<key;names[key]=cl->getName();bibs[key]=cl->leaderBib();
        }
        for(auto *e:c.mains()){
            Arr classes,trainingDates;
            for(auto *cl:e->getClassificationsReference())if(cl)classes.append(cl->getIDStr());
            for(auto *training:e->getTrainingsReference())trainingDates.append(iso(training));
            auto *source=e->getAdvancementCompetition();
            if(!source)source=e->getPendingAdvancementCompetition();
            Obj row{{"id",id(e)},{"number",int(order.size()+1)},{"selected",c.m_selected.contains(id(e))},
                {"played",e->getPlayed()},{"locked",c.locked(e)},{"cancelled",e->getCancelled()},
                {"title",c.hills().value(hills()->indexOf(e->getHill()))},{"hill",hills()->indexOf(e->getHill())},
                {"rules",ruleIndex(e)},{"ruleName",e->getRules().getName()},{"team",e->getRules().getCompetitionType()==CompetitionRules::Team},
                {"type",e->getSerieType()==CompetitionInfo::Qualifications?"qualification":"competition"},
                {"date",iso(e)},{"trainingDates",trainingDates},{"trainings",trainingDates.size()},
                {"trainingRules",trainingDates.isEmpty()?0:ruleIndex(e->getTrainingsReference().first())},
                {"trial",bool(e->getTrialRound())},{"trialDate",e->getTrialRound()?iso(e->getTrialRound()):QString()},
                {"trialRules",e->getTrialRound()?ruleIndex(e->getTrialRound()):0},
                {"source",source?id(source):e->getAdvancementClassification()?e->getAdvancementClassification()->getIDStr():QString()},
                {"classes",classes},{"sortMode",e->startListSortMode},
                {"sortId",e->startListSortMode==2?e->startListSortCompetitionId:e->startListSortMode==3?e->startListSortClassificationId:QString()}};
            rows.insert(id(e),row);order<<id(e);events.append(row);
        }
        original=rows;
        return {{"calendarId",c.m_calendar->getIDStr()},{"calendar",name},{"datesEnabled",c.datesEnabled()},
                {"events",events},{"hills",Arr::fromStringList(c.hills())},{"rules",definitions},
                {"classifications",Arr::fromVariantList(c.classEntries())},{"rosters",Arr::fromVariantList(c.rosterChoices())},
                {"roster",roster},{"defaults",defaults},{"hasSource",c.selection().value("hasQualificationSource").toBool()}};
    }
    QString label(const QString &key)const{
        const auto row=rows.value(key,original.value(key));
        if(row.isEmpty())return names.value(key,key);
        return (row["type"]=="qualification"?QStringLiteral("Q · "):QString())+
            c.hills().value(row["hill"].toInt(-1))+" · "+row["date"].toString();
    }
    QString show(const QString &key,const QJsonValue &v)const{
        if(v.isUndefined() || v.isNull())return {};
        if(v.isBool())return v.toBool()?"Tak":"Nie";
        if(key=="sortMode")return QStringList{"Domyślnie","Źródło kwalifikacji","Konkurs","Klasyfikacja"}.value(v.toInt());
        if(key=="hill")return c.hills().value(v.toInt());
        if(key=="rules" || key.endsWith("Rules"))return v.toInt()?c.rules().value(v.toInt()):QString("Domyślne / własne");
        if(key=="type")return v=="qualification"?"Kwalifikacje":"Konkurs";
        if(v.isArray()){
            QStringList parts;for(auto val:v.toArray())parts<<label(val.toString());
            return parts.join(", ");
        }
        return label(v.toVariant().toString());
    }
    QString stage(const Arr &ops,QVariantList &preview){
        if(!c.m_calendar || !c.m_editor || c.m_rulesPending || c.m_classPending)return "Otwórz kalendarz i zakończ bieżącą edycję.";
        if(ops.isEmpty() || ops.size()>500)return "Podaj od 1 do 500 zmian.";
        const auto line=[&](QString title,QString before,QString after){
            if(before!=after)preview<<QVariantMap{{"label",title},{"before",before.isEmpty()?"—":before},{"after",after.isEmpty()?"—":after}};
        };
        const QMap<QString,QString> fields{{"date","Data"},{"hill","Skocznia"},{"rules","Zasady"},{"type","Wydarzenie"},
            {"trainings","Treningi"},{"trainingDates","Daty treningów"},{"trial","Seria próbna"},{"trialDate","Data próbnej"},
            {"trainingRules","Zasady treningów"},{"trialRules","Zasady próbnej"},{"source","Źródło kwalifikacji"},
            {"sortMode","Sortowanie"},{"sortId","Źródło sortowania"},{"classes","Klasyfikacje"}};
        for(auto value:ops){
            const auto op=value.toObject();
            const auto action=op["op"].toString(),key=op["id"].toString(),before=op["before"].toString();
            if(!value.isObject() || !op["op"].isString() || (op.contains("id") && !op["id"].isString()) ||
                (op.contains("before") && !op["before"].isString()))return "Nieprawidłowa operacja.";
            if(action=="rename"){
                auto title=op["name"].toString().trimmed();
                if(title.isEmpty() || title.size()>100)return "Nieprawidłowa nazwa.";
                if(key.isEmpty()){line("Kalendarz",name,title);name=title;}
                else if(names.contains(key)){line("Klasyfikacja",names[key],title);names[key]=title;}
                else return "Nieznana klasyfikacja.";
                continue;
            }
            if(action=="roster"){
                QHash<QString,QString> choices;
                for(auto option:c.rosterChoices()){const auto m=option.toMap();choices[m["id"].toString()]=m["label"].toString();}
                if(!op["id"].isString() || !choices.contains(key))return "Nieznana lista zawodników.";
                line("Lista zawodników",choices.value(roster),choices[key]);roster=key;continue;
            }
            if(action=="defaultRule"){
                const int index=op["rules"].toInt(-1);
                const auto roles=DataPack::ruleRoles();
                if(!roles.contains(key) || index<0 || index>rules()->size())return "Nieznana rola lub zasady.";
                if(index && rules()->at(index-1).getCompetitionType()!=(key.startsWith("team")?CompetitionRules::Team:CompetitionRules::Individual))return "Niezgodny rodzaj zasad.";
                QString old="Z paczki";
                for(const auto &r:*rules())if(r.getIDStr()==defaults[key].toString())old=r.getName();
                const QStringList labels{"Konkurs","Kwalifikacje","Próbna","Trening","Drużyny","Próbna drużynowa"};
                line("Domyślne zasady · "+labels.value(roles.indexOf(key),key),old,index?rules()->at(index-1).getName():"Z paczki");
                if(index)defaults[key]=rules()->at(index-1).getIDStr();else defaults.remove(key);
                continue;
            }
            if(action=="bib"){
                const auto hex=op["color"].toString();
                if(!names.contains(key) || !op["color"].isString() || (!hex.isEmpty() && !QRegularExpression("^#[0-9a-fA-F]{6}$").match(hex).hasMatch()))return "Podaj kolor #RRGGBB lub pusty tekst.";
                line(names[key]+" · Plastron",bibs[key],hex);bibs[key]=hex;continue;
            }
            if(action=="priority"){
                QStringList list;
                for(const auto &v:op["classes"].toArray())if(names.contains(v.toString()) && !list.contains(v.toString()))list<<v.toString();
                if(list.size()!=priority.size() || list.size()!=op["classes"].toArray().size())return "Podaj wszystkie klasyfikacje dokładnie raz.";
                for(int i=0;i<list.size();++i)line(QString("Priorytet %1").arg(i+1),names[priority[i]],names[list[i]]);
                priority=list;continue;
            }
            const bool add=action=="add";
            if(add){
                if(!QRegularExpression("^new[0-9A-Za-z_-]{1,48}$").match(key).hasMatch() || rows.contains(key) || original.contains(key) ||
                    !op.contains("hill") || !op.contains("rules"))return "Nowe wydarzenie wymaga unikalnego id new…, skoczni i zasad.";
                rows[key]=Obj{{"id",key},{"type","competition"},{"source",""},{"sortMode",0},{"sortId",""},{"trainings",0},
                    {"trainingDates",Arr{}},{"trial",false},{"trialDate",""},{"date",""},{"classes",Arr{}}};
            }else if(!rows.contains(key) || rows[key]["locked"].toBool())return "Nieznane lub zablokowane wydarzenie.";
            const auto old=rows[key];
            if(action=="remove"){
                if(!original.contains(key))return "Nie można usuwać dopiero dodanego wydarzenia.";
                line("Usuń wydarzenie",label(key),"");rows.remove(key);order.removeAll(key);continue;
            }
            if(action=="move" || add){
                if(!before.isEmpty() && (!order.contains(before) || rows[before]["locked"].toBool() || before==key))return "Nieprawidłowa pozycja docelowa.";
                const int previous=order.indexOf(key)+1;
                order.removeAll(key);order.insert(before.isEmpty()?order.size():order.indexOf(before),key);
                if(!add){line(label(key)+" · Pozycja",QString::number(previous),QString::number(order.indexOf(key)+1));continue;}
            }
            if(!add && action!="edit")return "Nieznana operacja.";
            auto &r=rows[key];
            for(auto it=op.begin();it!=op.end();++it){
                if(it.key()=="op" || it.key()=="id" || (add && it.key()=="before"))continue;
                if(!fields.contains(it.key()))return "Nieznane pole: "+it.key();
                r[it.key()]=it.value();
            }
            const int h=r["hill"].toInt(-1);
            if(h<0 || h>=hills()->size() || !hills()->at(h))return "Nieznana skocznia.";
            for(auto field:{"rules","trainingRules","trialRules"})if(op.contains(field)){
                const int n=op[field].toInt();if(n<1 || n>rules()->size())return "Nieznane zasady.";
            }
            if(op.contains("rules")){
                const auto rule=rules()->at(r["rules"].toInt()-1);
                r["team"]=rule.getCompetitionType()==CompetitionRules::Team;
                r["ruleName"]=rule.getName();
            }
            if(r["type"]!="competition" && r["type"]!="qualification")return "Nieznany typ wydarzenia.";
            if(!r["trialDate"].isString() || !r["date"].isString() || (!r["date"].toString().isEmpty() && !date(r["date"].toString()).isValid()))return "Podaj datę YYYY-MM-DD.";
            const int count=r["trainings"].toInt(-1);
            if(count<0 || count>30 || !r["trial"].isBool() || !r["classes"].isArray())return "Sprawdź treningi, próbną i klasyfikacje.";
            if(!r["source"].isString() || !r["sortId"].isString())return "Podaj identyfikator źródła.";
            if(op.contains("trainingDates") && (!op["trainingDates"].isArray() || op["trainingDates"].toArray().size()!=count))return "Podaj datę każdego treningu.";
            const auto shift=[&](QString day){
                if(day.isEmpty() || !date(old["date"].toString()).isValid())return r["date"].toString();
                return date(day).addDays(date(old["date"].toString()).daysTo(date(r["date"].toString()))).toString(Qt::ISODate);
            };
            Arr training;
            for(int i=0;i<count;++i)training.append(op.contains("trainingDates")?op["trainingDates"].toArray().at(i).toString():
                shift(old["trainingDates"].toArray().at(i).toString()));
            r["trainingDates"]=training;
            if(!r["trial"].toBool())r["trialDate"]="";
            else if(!op.contains("trialDate"))r["trialDate"]=shift(old["trialDate"].toString());
            if(!count && op.contains("trainingRules"))return "Najpierw dodaj trening.";
            if(!r["trial"].toBool() && (op.contains("trialRules") || op.contains("trialDate")))return "Najpierw dodaj serię próbną.";
            const int mode=r["sortMode"].toInt(-1);
            if(mode<0 || mode>3)return "Nieznany tryb sortowania.";
            if(mode<2)r["sortId"]="";
            touched.insert(key);
            const auto title=add?label(key):labelFromOld(key);
            if(add){
                QStringList details{r["ruleName"].toString()};
                for(auto field:{"classes","trainingDates","trialDate","source","sortMode","sortId"}){
                    const auto value=show(field,r[field]);
                    if(!value.isEmpty() && !(QString(field)=="sortMode" && !mode))
                        details<<fields[field]+" · "+value;
                }
                if(count)details<<QString("Treningi · %1").arg(count);
                if(r["trial"].toBool())details<<"Seria próbna";
                for(auto field:{"trainingRules","trialRules"})if(op.contains(field))details<<fields[field]+" · "+show(field,r[field]);
                preview<<QVariantMap{{"label",title},{"before",QString()},{"after",details.join("\n")},
                                    {"add",true},{"position",order.indexOf(key)+1}};
                continue;
            }
            for(auto it=fields.begin();it!=fields.end();++it){
                if(add && (it.key()=="date" || it.key()=="hill" || it.key()=="type"))continue;
                if(old[it.key()]!=r[it.key()])line(title+" · "+it.value(),show(it.key(),old[it.key()]),show(it.key(),r[it.key()]));
            }
        }
        return validate();
    }
    QString labelFromOld(const QString &key)const{
        const auto r=original.value(key);
        return r.isEmpty()?label(key):QString("%1. %2 · %3").arg(r["number"].toInt()).arg(r["title"].toString(),r["date"].toString());
    }
    QString validate()const{
        QHash<QString,bool> team;
        for(auto *cl:c.m_calendar->getClassificationsReference())team[cl->getIDStr()]=cl->getClassificationType()==Classification::Team;
        QDate previous;
        QSet<QString> earlier;
        for(const auto &key:order){
            const auto r=rows[key];
            const bool isTeam=r["team"].toBool();
            const auto source=r["source"].toString(),sort=r["sortId"].toString();
            const auto compatible=[&](QString target){return earlier.contains(target) && rows[target]["team"].toBool()==isTeam;};
            const auto matching=[&](QString target){return team.contains(target) && team[target]==isTeam;};
            if(!source.isEmpty() && !matching(source) && !compatible(source))return "Źródło kwalifikacji musi pasować do rodzaju konkursu i go poprzedzać: "+label(key);
            const int mode=r["sortMode"].toInt();
            if((mode==1 && source.isEmpty() && touched.contains(key)) || (mode==2 && !compatible(sort)) || (mode==3 && !matching(sort)))
                return "Brak zgodnego źródła sortowania: "+label(key);
            QSet<QString> used;
            for(auto v:r["classes"].toArray()){
                if(!team.contains(v.toString()) || used.contains(v.toString()))return "Nieznana lub powtórzona klasyfikacja.";
                used.insert(v.toString());
            }
            if(r["trial"].toBool() && r["trialRules"].toInt()>0 && touched.contains(key)){
                const auto &rule=rules()->at(r["trialRules"].toInt()-1);
                if((rule.getCompetitionType()==CompetitionRules::Team)!=isTeam)return "Rodzaj próbnej musi pasować do konkursu.";
            }
            auto dates=r["trainingDates"].toArray();
            if(r["trial"].toBool())dates.append(r["trialDate"]);
            dates.append(r["date"]);
            for(auto value:dates){
                const auto d=date(value.toString());
                if(!d.isValid() && (!value.toString().isEmpty() || (c.datesEnabled() && touched.contains(key))))return "Uzupełnij datę: "+label(key);
                if(!c.datesEnabled() || !d.isValid())continue;
                if(previous.isValid() && d<previous)return "Nieprawidłowa kolejność dat: "+label(key);
                previous=d;
            }
            earlier.insert(key);
        }
        for(auto *e:c.mains())if(c.referencedByHistory(e) &&
            (!rows.contains(id(e)) || rows[id(e)]["team"]!=original[id(e)]["team"]))return "Wydarzenie jest powiązane z historią.";
        return {};
    }
    void apply(){
        auto *calendar=c.m_calendar;
        QHash<QString,CompetitionInfo *> events;
        for(auto *e:c.mains())events[id(e)]=e;
        QHash<QString,Classification *> classes;
        for(auto *cl:calendar->getClassificationsReference())classes[cl->getIDStr()]=cl;
        c.mutate([&]{
            calendar->setName(name);
            calendar->setJumpersListId(roster);
            calendar->defaultRules=defaults;
            QVector<Classification *> sorted;
            for(const auto &key:priority){
                auto *cl=classes[key];sorted<<cl;
                cl->setName(names[key]);cl->setLeaderBib(bibs[key]);
            }
            calendar->setClassifications(sorted);
            QVector<CompetitionInfo *> result;
            for(auto *old:c.mains())if(!rows.contains(id(old))){
                c.m_selected.removeAll(id(old));
                c.m_retired.insert(old);
                for(auto *t:old->getTrainingsReference())c.m_retired.insert(t);
                if(old->getTrialRound())c.m_retired.insert(old->getTrialRound());
            }
            for(const auto &key:order){
                const auto r=rows[key],old=original.value(key);
                if(!events.contains(key))events[key]=new CompetitionInfo(hills()->at(r["hill"].toInt()));
                auto *e=events[key];
                result<<e;
                if(!touched.contains(key))continue;
                auto *hill=hills()->at(r["hill"].toInt());
                e->setHill(hill);
                if(r["rules"]!=old["rules"])e->setRules(rules()->at(r["rules"].toInt()-1));
                e->setSerieType(r["type"]=="qualification"?CompetitionInfo::Qualifications:CompetitionInfo::Competition);
                e->setScheduledDate(date(r["date"].toString()));
                auto training=e->getTrainings();
                const auto dates=r["trainingDates"].toArray();
                while(training.size()>dates.size())c.m_retired.insert(training.takeLast());
                for(int i=0;i<dates.size();++i){
                    const bool create=i>=training.size();
                    if(create)training.append(new CompetitionInfo(hill));
                    auto *t=training[i];t->setHill(hill);t->setSerieType(CompetitionInfo::Training);
                    t->setScheduledDate(date(dates[i].toString()));
                    if(create || r["trainingRules"]!=old["trainingRules"]){
                        const auto n=r["trainingRules"].toInt();
                        t->setRules(n?rules()->at(n-1):i?training.first()->getRules():c.defaultRule("training"));
                    }
                }
                e->setTrainings(training);
                if(r["trial"].toBool()){
                    auto *trial=e->getTrialRound();
                    const bool create=!trial;
                    if(create){trial=new CompetitionInfo(hill);e->setTrialRound(trial);}
                    trial->setSerieType(CompetitionInfo::TrialRound);trial->setHill(hill);
                    trial->setScheduledDate(date(r["trialDate"].toString()));
                    if(create || r["trialRules"]!=old["trialRules"] || r["rules"]!=old["rules"]){
                        const auto n=r["trialRules"].toInt();
                        auto rule=n?rules()->at(n-1):c.defaultRule(r["team"].toBool()?"teamTrial":"trial");
                        if(r["team"].toBool())rule.setJumpersInTeamCount(e->getRules().getJumpersInTeamCount());
                        trial->setRules(rule);
                    }
                }else if(e->getTrialRound()){c.m_retired.insert(e->getTrialRound());e->setTrialRound(nullptr);}
                QVector<Classification *> linked;
                for(auto v:r["classes"].toArray())linked<<classes[v.toString()];
                e->setClassifications(linked);
                const auto src=r["source"].toString();
                if(r["source"]!=old["source"]){
                    e->setAdvancementCompetition(events.value(src));e->setAdvancementClassification(classes.value(src));
                }
                e->startListSortMode=r["sortMode"].toInt();
                const auto sort=r["sortId"].toString();
                e->startListSortCompetitionId=e->startListSortMode==2?id(events.value(sort)):QString();
                e->startListSortClassificationId=e->startListSortMode==3?sort:QString();
            }
            c.setOrder(result);
        });
        c.loadClass();
    }
};
