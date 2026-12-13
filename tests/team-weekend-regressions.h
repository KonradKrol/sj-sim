#pragma once
static void teamWeekendRegressions() {
    CompetitionRules rules;rules.setCompetitionType(CompetitionRules::Team);rules.setJumpersInTeamCount(2);rules.setRounds({RoundInfo(10,true)});
    CompetitionInfo main,qualifier,trial,training,other;
    for(auto *event:{&main,&qualifier,&trial,&training,&other})event->setRules(rules);
    qualifier.setSerieType(CompetitionInfo::Qualifications);trial.setSerieType(CompetitionInfo::TrialRound);training.setSerieType(CompetitionInfo::Training);
    main.setAdvancementCompetition(&qualifier);main.setTrialRound(&trial);main.setTrainings({&training});
    Jumper first("A","One","POL"),second("B","Two","POL");Team squad("POL");squad.setJumpers({&second,&first});
    SeasonCalendar calendar;calendar.setCompetitions({&training,&qualifier,&trial,&main,&other});
    training.setTeams({squad});training.setPlayed(true);
    check(!calendar.teamSquadLock(&main) && calendar.previousTeamTraining(&main)==&training,"team trainings suggest squads without locking competition entries");
    qualifier.setTeams({squad});qualifier.setPlayed(true);
    check(calendar.teamSquadLock(&main)==&qualifier && calendar.teamSquadLock(&trial)==&qualifier,"team qualifications lock the entire linked competition and trial");
    check(!calendar.teamSquadLock(&training) && !calendar.teamSquadLock(&other),"training and unrelated events remain editable");
    qualifier.setCancelled(true);check(!calendar.teamSquadLock(&main),"cancelled qualifiers do not establish a squad lock");
    qualifier.setPlayed(false);qualifier.setCancelled(false);trial.setTeams({squad});trial.setPlayed(true);
    check(calendar.teamSquadLock(&main)==&trial && trial.getTeams().first().getJumpers()==QVector<Jumper *>({&second,&first}),"the first played team trial locks the exact member order");
    qualifier.setPlayed(true);
    check(calendar.teamSquadLock(&main)==&trial,"the main event uses its own trial before an older qualifier");
    {
        GlobalDatabase::get()->ensurePacks();
        SimulationSave save;save.setEngineVersion(1);
        auto *hill=new Hill("Trial inheritance","POL",120,134);
        save.setHills({hill});save.setCompetitionRules({rules});
        QVector<Jumper *> athletes{new Jumper("A","One","POL"),new Jumper("B","Two","POL"),
            new Jumper("C","Three","AUT"),new Jumper("D","Four","AUT")};
        save.setJumpers(athletes);
        auto *calendar=new SeasonCalendar("Team order");
        auto *training=new CompetitionInfo(hill);training->setRules(rules);training->setSerieType(CompetitionInfo::Training);
        auto *trial=new CompetitionInfo(hill);trial->setRules(rules);trial->setSerieType(CompetitionInfo::TrialRound);
        auto *main=new CompetitionInfo(hill);main->setRules(rules);main->setTrialRound(trial);main->setTrainings({training});
        Team pol("POL"),aut("AUT");pol.setJumpers({athletes[1],athletes[0]});aut.setJumpers({athletes[3],athletes[2]});
        training->setTeams({aut,pol});training->setPlayed(true);
        calendar->setCompetitions({training,trial,main});
        Season season;season.setSeasonNumber(2026);season.setCalendars({calendar});season.setActualCalendar(calendar);
        save.setSeasons({season});save.setActualSeason(&save.getSeasonsReference().first());save.updateNextCompetitionIndex();
        {
            CompetitionConfigWindow setup(CompetitionConfigWindow::SeasonCompetition,nullptr,&save);
            QuickRoster roster(&setup,&setup);
            check(roster.toolSources("copy-order",0).value("entries").toList().size()==1,"played team training is an eligible source");
            roster.sourceTool("copy-order",0,0);
            check(setup.getCompetitionTeams().size()==2 && setup.getCompetitionTeams().first().getCountryCode()=="AUT","copying team training applies the start order");
            roster.tool("reverse");
            check(setup.getCompetitionTeams().first().getCountryCode()=="POL","team ordering action changes the start list");
            roster.undo();
            check(setup.getCompetitionTeams().first().getCountryCode()=="AUT","undo restores the most recent team ordering");
            training->setCancelled(true);
            check(roster.toolSources("copy-order",0).value("entries").toList().isEmpty(),"cancelled events cannot be chosen as a start-order source");
            training->setCancelled(false);
            training->setTeams({Team("JPN")});
            roster.sourceTool("copy-exact",0,0);
            check(setup.getCompetitionTeams().size()==2 && setup.getCompetitionTeams().first().getCountryCode()=="AUT",
                "copying a start list with no eligible teams preserves the current field");
            training->setTeams({aut,pol});
        }
        {
            auto koRules=rules;
            koRules.setCompetitionType(CompetitionRules::Individual);
            RoundInfo round(4,true);round.setKO(true);round.setCountInKOGroup(2);
            round.setKoGroupsSelectionType(CompetitionRules::Classic);
            koRules.setRounds({round});trial->setRules(koRules);
            CompetitionConfigWindow setup(CompetitionConfigWindow::SeasonCompetition,nullptr,&save);
            QuickRoster roster(&setup,&setup);
            check(!setup.getSeasonCompetitionGroups().isEmpty(),"seasonal KO groups start with the method from the rules");
            roster.removeVisible();
            check(setup.getSeasonCompetitionGroups().isEmpty(),"bulk removal clears stale KO groups");
            roster.addVisible();
            auto groups=setup.getSeasonCompetitionGroups();
            check(KOGroup::getJumpersFromGroups(&groups).size()==athletes.size(),"bulk selection restores complete KO groups");
            trial->setRules(rules);
        }
        trial->setTeams({aut,pol});trial->setPlayed(true);save.updateNextCompetitionIndex();
        {
            CompetitionConfigWindow setup(CompetitionConfigWindow::SeasonCompetition,nullptr,&save);
            check(setup.teamSquadsLocked() && setup.getCompetitionTeams().size()==2
                && setup.getCompetitionTeams().first().getCountryCode()=="AUT"
                && setup.getCompetitionTeams().last().getJumpers()==pol.getJumpers(),"the team event locks both order and squad from the trial");
        }
        auto individual=rules;individual.setCompetitionType(CompetitionRules::Individual);
        trial->setRules(individual);main->setRules(individual);
        const QVector<Jumper *> trialOrder{athletes[2],athletes[0],athletes[3]};
        trial->setStartList(trialOrder);
        {
            CompetitionConfigWindow setup(CompetitionConfigWindow::SeasonCompetition,nullptr,&save);
            QuickRoster roster(&setup,&setup);
            roster.mark(QuickRoster::key(athletes[0]));roster.moveMarked(1);
            check(roster.locked() && setup.getSeasonCompetitionJumpers()==trialOrder,"the individual event locks the exact trial start order");
        }
    }
    {
        GlobalDatabase::get()->ensurePacks();
        SimulationSave fixture;fixture.setEngineVersion(1);fixture.setHills({new Hill("Planning","POL",120,134)});fixture.setCompetitionRules({rules});
        auto *plan=new SeasonCalendar("Undated planning");Season season;season.setSeasonNumber(2026);season.setCalendars({plan});season.setActualCalendar(plan);fixture.setSeasons({season});fixture.setActualSeason(&fixture.getSeasonsReference().first());
        CalendarEditorTableModel model(plan,&fixture.getHillsReference(),&fixture.getCompetitionRulesReference());CalendarEditorWidget editor(&model,&plan->getClassificationsReference());editor.setSave(&fixture);QuickCalendar planner(&editor,&editor);
        check(!planner.datesEnabled(),"undated season fixture");planner.previewWeekend("",0,0,false,false);
        check(planner.weekendPreview().size()==3 && planner.applyWeekend(),"competition packages can be planned without dates");
        int competitions=0,qualifications=0;
        for(auto *event:plan->getCompetitions()) {
            check(!event->getScheduledDate().isValid(),"undated planning never stores its internal date anchor");
            if(event->getSerieType()==CompetitionInfo::Competition){++competitions;check(event->getAdvancementCompetition() && event->getAdvancementCompetition()->getRules().getCompetitionType()==CompetitionRules::Team,"team competitions receive team qualification links");}
            if(event->getSerieType()==CompetitionInfo::Qualifications)++qualifications;
            if(event->getSerieType()==CompetitionInfo::TrialRound)check(event->getRules().getCompetitionType()==CompetitionRules::Team && event->getRules().getJumpersInTeamCount()==2,"planned team trials use the main event team size");
        }
        check(competitions==2 && qualifications==2,"undated package contains both competitions and their qualifiers");
    }
    qInfo()<<"PASS: team event families, fixed squads, training suggestions and undated planning";
}
