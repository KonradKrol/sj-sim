#include "../source/form-engine/FormSession.h"
#include "../source/simulator/Jumper.h"
#include <QApplication>
#include <QJsonArray>
#include <algorithm>
#include <iostream>
#include <cmath>
#include <cstdlib>
static void check(bool ok,const char *message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
int main(int argc,char **argv){
 QApplication app(argc,argv);QString error;Jumper athlete;auto profile=AthleteProfile::create();profile.name="Test";profile.surname="Athlete";profile.form=50;check(athlete.setSimulationProfile(profile,error),"valid athlete");
 AutoForm::Session session;session.config=AutoForm::Config{};session.enabled=true;session.anchorPending=false;
 AutoForm::State initial;initial.form=50;initial.base=50;initial.regime=3;initial.visited=8;initial.remainingDays=100;initial.date=QDate(2026,11,23);initial.randomState=42;
 const auto key=athlete.getIDStr();session.states[key]=initial;
 check(session.steer(athlete,0,0,error),"gradual rise succeeds");
 check(session.states[key].regime==4 && session.states[key].form==50,"gradual changes the target");
 check(session.steer(athlete,0,0,error) && session.states[key].regime==5,"a second gradual rise can follow on the same day");
 check(session.steer(athlete,4,73,error) && session.steer(athlete,4,71,error) && athlete.getSimulationProfile()->form==71
       && session.states[key].date==initial.date,"precise changes can follow each other without advancing time");
 auto legacy=session.toJson();
 auto legacyState=session.states[key].toJson();
 legacyState["gradualSteeringLocked"]=true;
 legacy["states"]=QJsonObject{{key,legacyState}};
 legacy["pendingSteeringLocks"]=QJsonArray{key};
 AutoForm::Session loaded;
 check(AutoForm::Session::fromJson(legacy,loaded,error) && loaded.steer(athlete,1,0,error),"old saves load with actions available");
 session.states[key]=initial;check(session.steer(athlete,2,0,error),"crisis succeeds");check(session.states[key].regime==0 && athlete.getSimulationProfile()->form==12,"crisis is immediate");
 session.states[key]=initial;check(session.steer(athlete,3,0,error),"peak succeeds");check(session.states[key].regime==6 && athlete.getSimulationProfile()->form==98,"peak is immediate");
 session.states[key]=initial;check(session.steer(athlete,4,73,error) && athlete.getSimulationProfile()->form==73,"exact value applied");const auto before=session.toJson();check(!session.steer(athlete,4,101,error) && before==session.toJson() && athlete.getSimulationProfile()->form==73,"invalid exact value is atomic");
 for(int action : {5,6}){
  bool seen[4]{};
  const int direction=action==5?1:-1;
  const double gap=std::abs(session.config.centers[3+direction]-50);
  for(int seed=1;seed<=3000;++seed){
   session.states[key]=initial;
   session.states[key].randomState=seed;
   check(session.steer(athlete,action,0,error),"sudden action succeeds");
   const auto result=session.states[key];
   const int steps=std::abs(result.regime-3);
   seen[steps]=true;

   SimulationV2::SeededRandom rng(seed);
   const double draw=rng.unit();
   const int expectedSteps=draw<.6?1:draw<.9?2:3;
   const double strength=direction>0 && expectedSteps==1 ? rng.uniform(1.30,1.55) : rng.uniform(.85,1.15);
   const double previousEffect=direction*expectedSteps*gap*strength;
   const double expectedForm=std::clamp(50+(direction>0 ? previousEffect*1.5*.42 : previousEffect),1.,100.);
   check(steps==expectedSteps && result.base==50 && std::abs(result.form-expectedForm)<1e-9,
         "upward shock is reduced by 58 percent, with the form cap");
  }
  check(seen[1]&&seen[2]&&seen[3],"shocks still draw one, two or three steps");
 }
 AutoForm::Session pending;
 check(pending.setEnabled(true,true,error),"enable automatic form for a new season");
 check(pending.steer(athlete,4,60,error) && pending.steer(athlete,4,70,error) && pending.states.isEmpty(),
       "precise changes work before the first event");
 check(pending.steer(athlete,3,0,error,initial.date) && pending.steer(athlete,2,0,error,initial.date)
       && athlete.getSimulationProfile()->form==12 && pending.states[key].regime==0,"quick actions initialize form before the first event");
 AutoForm::Session restored;
 check(AutoForm::Session::fromJson(pending.toJson(),restored,error)
       && restored.update(initial.date.addDays(8),{&athlete},true,error) && athlete.getSimulationProfile()->form==12
       && restored.states[key].regime==0,"editing and saving before the first event preserves the change if the date moves");
 session.states[key]=initial;
 session.plans[key][initial.date.addDays(3)]={0,0};
 session.plans[key][initial.date.addDays(6)]={4,72};
 check(AutoForm::Session::fromJson(session.toJson(),restored,error),"scheduled actions persist");
 check(restored.update(initial.date.addDays(5),{&athlete},true,error) && restored.states[key].regime==4 &&
       restored.plans[key].size()==1,"a skipped day runs a gradual change once");
 {
   const QVector<Jumper *> participants{&athlete};
   AutoForm::Checkpoint checkpoint(restored,participants);
   check(restored.update(initial.date.addDays(6),{&athlete},true,error) &&
         athlete.getSimulationProfile()->form==72 && restored.plans.isEmpty(),"exact action runs on the target date");
 }
 check(restored.plans.value(key).size()==1,"rollback restores the scheduled change");
 session.enabled=false;check(session.steer(athlete,4,1,error) && athlete.getSimulationProfile()->form==1,"exact works without automatic form");check(!session.steer(athlete,5,0,error),"dynamic action requires automatic form");
 std::cout<<"PASS: repeat form actions, pre-season initialization, legacy saves, exact bounds, and reduced upward shock\n";
}
