#include "../source/form-engine/FormEngine.h"
#include "../source/form-engine/DailyForm.h"
#include "../source/form-engine/FormSimulation.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <cmath>
#include <cstdlib>
#include <iostream>

void check(bool ok,const char *message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);QTemporaryDir temporary;app.setProperty("formEngineStorageRoot",temporary.path());
    AutoForm::Config c,copy;QString error;
    check(AutoForm::regimeCount==7 && c.centers[0]==20 && c.centers[3]==50 && c.centers[6]==89,"seven regimes preserve extremes and neutral center");
    for(int r=0;r<AutoForm::regimeCount;++r){
        const auto probabilities=AutoForm::transitionProbabilities(r,0,c);double total=0;
        for(double v:probabilities){check(std::isfinite(v)&&v>=0,"valid transition probability");total+=v;}
        check(std::abs(total-1)<1e-12 && probabilities[r]==0,"normalized transitions exclude same regime");
    }
check(c.validate(error),"defaults validate");check(AutoForm::Config::fromJson(c.toJson(),copy,error) && copy.toJson()==c.toJson(),"config roundtrip");
    QFile calibrationFile(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath()+"/../docs/calibration/form-defaults-2026-11-10.json");
    check(calibrationFile.open(QIODevice::ReadOnly),"recorded local form calibration exists");
    check(AutoForm::Config::fromJson(QJsonDocument::fromJson(calibrationFile.readAll()).object(),copy,error) && copy.centers.front()==20 && copy.centers[3]==50 && copy.centers.back()==89 && copy.meanDays[3]==104,"legacy calibration migrates to seven regimes and shorter periods");
    QFile previousCalibration(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath()+"/../docs/calibration/form-defaults-2026-11-17.json");
    check(previousCalibration.open(QIODevice::ReadOnly),"previous calibration exists");
    const auto previous=QJsonDocument::fromJson(previousCalibration.readAll()).object();
    check(AutoForm::Config::fromJson(previous,copy,error) && copy.toJson()==previous,"saved seven-regime calibration keeps its original parameters");
    QFile currentCalibration(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath()+"/../docs/calibration/form-defaults-2026-11-27.json");
    check(currentCalibration.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(currentCalibration.readAll()).object()==c.toJson(),"hardcoded defaults exactly match current calibration");
    const std::array<double,7> expectedShares{{.02,.10,.23,.30,.23,.10,.02}};
    for(int perk=-4;perk<=4;++perk) {
        const auto shares=AutoForm::regimeTimeShares(perk,c);
        std::array<std::array<double,7>,7> rows{};
        std::array<double,7> days{};double intensity=0;
        for(int r=0;r<7;++r){rows[r]=AutoForm::transitionProbabilities(r,perk,c);days[r]=AutoForm::meanRegimeDays(r,perk,c);intensity+=shares[r]/days[r];
            if(perk==0)check(std::abs(shares[r]-expectedShares[r])<1e-12,"neutral stationary time shares match requested percentages");
        }
        check(std::abs(1/intensity-72*c.duration[perk+4])<1e-8,"aggregate mean holding time follows perk duration exactly");
        for(int r=0;r<7;++r)for(int j=0;j<7;++j)check(std::abs(shares[r]*rows[r][j]/days[r]-shares[j]*rows[j][r]/days[j])<1e-12,"detailed balance gives exact target occupancy");
        for(int r=0;r<7;++r)check(std::abs(shares[r]-shares[6-r])<1e-12,"perk distribution remains symmetric");
        if(perk==-4 || perk==0 || perk==4) {
            SimulationV2::SeededRandom random(910+perk);int state=3;std::array<double,7> occupancy{};double total=0;
            for(int n=0;n<200000;++n){double held=-std::log(random.unit())*days[state];occupancy[state]+=held;total+=held;state=int(random.weightedIndex(std::vector<double>(rows[state].begin(),rows[state].end())));}
            for(int r=0;r<7;++r)check(std::abs(occupancy[r]/total-shares[r])<.012,"long run CTMC occupancy agrees with target");
        }
    }
    const auto stableShares=AutoForm::regimeTimeShares(-4,c),volatileShares=AutoForm::regimeTimeShares(4,c);
    check(stableShares[3]>.30 && volatileShares[3]<.30,"stable favors center and volatile avoids center");
    check(stableShares[2]+stableShares[3]+stableShares[4]>.76 && volatileShares[2]+volatileShares[3]+volatileShares[4]<.76,"perks move occupancy in all three central regimes");
    check(c.withVariability(2).toJson()==c.toJson(),"standard seasonal variability preserves calibration");
    for(int level=0;level<5;++level)check(c.withVariability(level).validate(error),"all seasonal variability levels remain valid");
    check(c.withVariability(0).meanDays[2]>c.meanDays[2] && c.withVariability(4).meanDays[2]<c.meanDays[2],"variability controls regime duration");
    check(c.withVariability(0).formDeviation<c.formDeviation && c.withVariability(4).formDeviation>c.formDeviation,"variability controls fluctuation strength");
    check(AutoForm::dailyBonus(5,"athlete")==AutoForm::dailyBonus(5,"athlete"),"daily form is stable throughout the same day");
    check(AutoForm::dailyBonus(5,"athlete")!=AutoForm::dailyBonus(6,"athlete") && AutoForm::dailyBonus(5,"athlete")!=AutoForm::dailyBonus(5,"other"),"daily form has independent days and athletes");
    double dailySum=0,dailySquares=0;
    for(int i=0;i<100000;++i){const double bonus=AutoForm::dailyBonus(i,"athlete");dailySum+=bonus;dailySquares+=bonus*bonus;check(AutoForm::dailyForm(1,i,"athlete")>=1 && AutoForm::dailyForm(100,i,"athlete")<=100,"daily form remains bounded");}
    check(std::abs(dailySum/100000)<.04 && std::abs(dailySquares/100000-12.5)<.4,"daily Laplace scale 2.5 has zero mean and variance 12.5");
    auto broken=c.toJson();auto values=broken["values"].toObject();values["days.0"]=0;broken["values"]=values;check(!AutoForm::Config::fromJson(broken,copy,error),"reject zero holding time");
    check(AutoForm::saveDefaultConfig(c,error) && AutoForm::defaultConfig().toJson()==c.toJson(),"default config atomic roundtrip");
    const QDate start(2026,11,1);
    for(int f:{1,20,50,90,100})for(int seed=0;seed<100;++seed){auto s=AutoForm::initialize(f,start,seed,c);check(s.form==f,"preserve F0 exactly");}
    for(int perk=-4;perk<=4;++perk){
        auto a=AutoForm::initialize(70,start,SimulationV2::Seed(100+perk),c),b=a;
        AutoForm::advance(a,start.addDays(150),perk,c);
        for(int day=1;day<=150;++day)AutoForm::advance(b,start.addDays(day),perk,c);
        check(a.toJson()==b.toJson(),"chunk-independent updates including CTMC");
        auto saved=QJsonDocument::fromJson(QJsonDocument(b.toJson()).toJson()).object();AutoForm::State restored;
        check(AutoForm::State::fromJson(saved,restored,error),"state load");
        AutoForm::advance(a,start.addDays(1000),perk,c);AutoForm::advance(restored,start.addDays(1000),perk,c);
        check(a.toJson()==restored.toJson(),"exact RNG and latent state continuation after save");
        const auto unchanged=a.toJson();AutoForm::advance(a,a.date,perk,c);check(a.toJson()==unchanged,"same-day update consumes no RNG");
        bool rejected=false;try{AutoForm::advance(a,start,perk,c);}catch(const std::invalid_argument &){rejected=true;}check(rejected,"reject backwards time");
        auto probabilities=AutoForm::transitionProbabilities(2,perk,c);double sum=0;for(double p:probabilities){check(std::isfinite(p) && p>=0,"finite transition probability");sum+=p;}check(std::abs(sum-1)<1e-12 && probabilities[2]==0,"normalized CTMC row");
    }
    const auto stable=AutoForm::transitionProbabilities(2,-4,c),neutral=AutoForm::transitionProbabilities(2,0,c),volatileForm=AutoForm::transitionProbabilities(2,4,c);
    check(stable[0]<neutral[0] && neutral[0]<volatileForm[0],"form perk changes crisis risk in correct direction");
    check(stable[6]<neutral[6] && neutral[6]<volatileForm[6],"form perk changes peak chance in correct direction");
    // Independent daily draws, away from boundaries; test the variance-normalized Laplace noise.
    c.baseDeviation=0;double sum=0,squares=0;
    for(int i=0;i<100000;++i){AutoForm::State s;s.date=start;s.remainingDays=1e8;s.randomState=SimulationV2::deriveSeed(77,i);AutoForm::advance(s,start.addDays(1),0,c);const double x=s.form-50;sum+=x;squares+=x*x;}
    const double variance=squares/100000-std::pow(sum/100000,2),expected=c.formDeviation*c.formDeviation*(1-std::exp2(-2/c.formHalfLife));
    check(std::abs(sum/100000)<.05 && std::abs(variance/expected-1)<.035,"daily noise has specified variance, not twice that variance");
    AutoForm::Experiment experiment;experiment.repeats=8;experiment.days=150;experiment.threads=1;
    for(int i=0;i<40;++i)experiment.athletes.append({QString::number(i),50.,i%9-4});
    auto control=std::make_shared<AutoForm::Control>();const auto serial=AutoForm::simulate(experiment,control);
    check(control->completed.load()==qint64(8)*150*40,"batch progress reaches exact total");
    experiment.threads=4;const auto threaded=AutoForm::simulate(experiment,std::make_shared<AutoForm::Control>());
    check(serial==threaded,"batch is deterministic across thread counts");
    experiment.compare=true;experiment.reference=experiment.config;
    const auto comparison=AutoForm::simulate(experiment,std::make_shared<AutoForm::Control>());
    const auto metrics=comparison["metrics"].toArray();check(metrics.size()==2 && metrics[0]==metrics[1],"identical A/B configs share identical samples");
    control=std::make_shared<AutoForm::Control>();control->cancelled=true;check(AutoForm::simulate(experiment,control)["cancelled"].toBool(),"batch cancellation");
    experiment.days=3650;experiment.repeats=10000;check(!experiment.validate(error),"batch bounds prevent unbounded work");
    AutoForm::Experiment calibration;calibration.days=150;calibration.repeats=30;calibration.threads=4;
    double stableMean=0,volatileMean=0;
    for(int perk:{-4,0,4}){
        calibration.athletes.clear();for(int i=0;i<100;++i)calibration.athletes.append({QString::number(i),50.,perk});
        const auto result=AutoForm::simulate(calibration,std::make_shared<AutoForm::Control>());const auto stats=result["metrics"].toArray()[0].toArray();
        const auto mean=stats[0].toObject()["mean"].toDouble();if(perk==-4)stableMean=mean;if(perk==4)volatileMean=mean;
        std::cout<<"perk="<<perk<<" mean F="<<mean<<" visited regimes="<<stats[3].toObject()["mean"].toDouble()<<'\n';
    }
    check(std::abs(stableMean-volatileMean)<3,"symmetric perks alter variability without imposing an average form advantage");
    std::cout<<"PASS: form initialization, CTMC normalization, daily invariance, persistence, RNG and Laplace variance\n";
}
