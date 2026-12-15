#include "../global/AppPaths.h"
#include "ProfileDraft.h"
#include "../global/GlobalDatabase.h"
#include "../global/CountryCodes.h"
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QJsonArray>
#include <QSet>
#include <QUrl>
#include <QTimer>

namespace {
QString flag(const QString &country) {return AppPaths::flagUrl(country);}
}
SimulationProfileDraft::SimulationProfileDraft(DataPack::Kind kind,QObject *parent):QObject(parent),kind(kind) {}
void SimulationProfileDraft::load(const Jumper &value,const QString &root) {athlete=originalAthlete=value;directory=root;loaded=kind==DataPack::Jumpers && bool(value.getSimulationProfile());error.clear();notifyChanged();}
void SimulationProfileDraft::load(const Hill &value) {hill=originalHill=value;loaded=kind==DataPack::Hills && bool(value.getSimulationProfile());error.clear();notifyChanged();}
void SimulationProfileDraft::clear() {loaded=false;directory.clear();error.clear();notifyChanged();}
void SimulationProfileDraft::setFormDiagnostic(const QVariantMap &value) {
    if(formDiagnostic==value)return;
    formDiagnostic=value;
    refreshView();
}
bool SimulationProfileDraft::valid() const {return loaded;}
double SimulationProfileDraft::realHs() const {return loaded && kind==DataPack::Hills?hill.getSimulationProfile()->realHs():0;}
QVariantMap SimulationProfileDraft::profile() const {
    if(!loaded)return {};
    if(m_profileView)return *m_profileView;
    auto values=kind==DataPack::Jumpers?athlete.getSimulationProfile()->toJson().toVariantMap():hill.getSimulationProfile()->toJson().toVariantMap();
    values["flag"]=flag(values["country"].toString());
    if(kind==DataPack::Jumpers) {
        values["formLocked"]=formDiagnostic.value("automatic",false);values["formDiagnostic"]=formDiagnostic;
        // Set per save by the season window; the database editor never hides the form.
        values["formHidden"]=formDiagnostic.value("hidden",false).toBool();
        const auto path=athlete.getImageFilePath();values["photo"]=path.isEmpty()?QString():QUrl::fromLocalFile(path).toString();values["photoAvailable"]=!path.isEmpty();
        if(values["photoPath"].toString().isEmpty())values["photoPath"]=values["portrait"];
    }
    m_profileView=std::move(values);
    return *m_profileView;
}
QVariantList SimulationProfileDraft::selectedPerks() const {return profile().value("perks").toList();}
QVariantList SimulationProfileDraft::countries() const {
    if(m_countries)return *m_countries;
    QVariantList values;QSet<QString> seen;
    for(const auto &country:GlobalDatabase::get()->getCountries()) {
        const auto code=CountryCodes::toFis(country.getAlpha3());if(code.size()!=3 || seen.contains(code))continue;seen.insert(code);
        values.append(QVariantMap{{"code",code},{"name",country.getName()+" · "+code},{"flag",flag(code)}});
    }
    m_countries=std::move(values);
    return *m_countries;
}
bool SimulationProfileDraft::apply(const QJsonObject &json) {
    if(kind==DataPack::Jumpers && formDiagnostic.value("automatic").toBool() && json["form"].toInt()!=athlete.getSimulationProfile()->form){error=tr("Wyłącz automatyczną formę, aby zmienić ją ręcznie.");notifyChanged();return false;}
    bool accepted=false;
    if(kind==DataPack::Jumpers) {AthleteProfile checked;accepted=AthleteProfile::fromJson(json,checked,error) && athlete.setSimulationProfile(checked,error);}
    else {HillProfile checked;accepted=HillProfile::fromJson(json,checked,error) && hill.setSimulationProfile(checked,error);}
    notifyChanged();return accepted;
}
void SimulationProfileDraft::setValue(const QString &key,const QVariant &value) {
    if(!loaded)return;
    const QSet<QString> athleteKeys{"name","surname","country","overall","form","landing","birthYear","personalBest","photoPath"};
    const QSet<QString> hillKeys{"name","country","k","hs","record","gatePoints","headwindPoints","geometry"};
    if(!(kind==DataPack::Jumpers?athleteKeys:hillKeys).contains(key))return;
    auto json=kind==DataPack::Jumpers?athlete.getSimulationProfile()->toJson():hill.getSimulationProfile()->toJson();
    if(json.value(key)==QJsonValue::fromVariant(value) && (key!="photoPath" || json["portrait"].toString().isEmpty())) {
        if(!error.isEmpty()){error.clear();notifyChanged();}
        return;
    }
    json[key]=QJsonValue::fromVariant(value);if(key=="photoPath")json["portrait"]="";
    if(key=="geometry"){
        const auto shape=json["geometry"].toObject();
        if(shape.isEmpty())json.remove("geometry");
        else if(shape["mode"]=="custom"){
            const auto parameters=shape["certificate"].toObject()["parameters"].toObject();
            json["k"]=parameters["K"];
            json["hs"]=parameters["HS"];
        }
    }
    apply(json);
}
QVariantList SimulationProfileDraft::profiles() const
{
    QVariantList values;
    if(!appearanceSources)return values;
    for(int i=0;i<appearanceSources->size();++i)
        if(auto *jumper=appearanceSources->at(i))
            values.append(QVariantMap{{"id",jumper->getIDStr()},{"label",jumper->getNameAndSurname()},{"index",i}});
    return values;
}

void SimulationProfileDraft::copyAppearance(int index,bool includeColours)
{
    if(!appearanceSources || index<0 || index>=appearanceSources->size())return;
    const auto *source=appearanceSources->at(index);
    const auto profile=source?source->getSimulationProfile():std::nullopt;
    auto values=(profile?profile->appearance:AthleteAppearance{}).toJson().toVariantMap();
    if(!includeColours)for(const auto *key:{"suit","helmet","skiColour"})values.remove(key);
    setAppearance(values);
}

void SimulationProfileDraft::setAppearance(const QVariantMap &values)
{
    if(!loaded || kind!=DataPack::Jumpers)return;
    auto json=athlete.getSimulationProfile()->toJson();
    auto appearance=json["appearance"].toObject();
    for(auto it=values.cbegin();it!=values.cend();++it)appearance[it.key()]=QJsonValue::fromVariant(it.value());
    if(appearance==json["appearance"].toObject())return;
    json["appearance"]=appearance;
    apply(json);
}

void SimulationProfileDraft::setPerk(int pair,int side,int level,bool toggle) {
    if(!loaded || pair<0 || pair>=(kind==DataPack::Hills?5:4) || (side!=1 && side!=-1) || level<1 || level>4)return;
    auto json=kind==DataPack::Jumpers?athlete.getSimulationProfile()->toJson():hill.getSimulationProfile()->toJson();
    auto values=json["perks"].toArray();values[pair]=toggle && values[pair].toInt()*side>0?0:side*level;json["perks"]=values;apply(json);
}
void SimulationProfileDraft::reset() {if(!loaded)return;const auto current=athlete.getSimulationProfile();athlete=originalAthlete;hill=originalHill;if(kind==DataPack::Jumpers && current && formDiagnostic.value("automatic").toBool()){auto profile=*athlete.getSimulationProfile();profile.form=current->form;QString ignored;athlete.setSimulationProfile(profile,ignored);}error.clear();notifyChanged();}
void SimulationProfileDraft::choosePhoto() {
    if(!loaded || kind!=DataPack::Jumpers || directory.isEmpty())return;
    const auto path=QFileDialog::getOpenFileName(nullptr,tr("Zdjęcie w folderze paczki"),directory,tr("Obrazy (*.png *.jpg *.jpeg *.webp)"));
    if(!path.isEmpty())setValue("photoPath",QDir(directory).relativeFilePath(path));
}
void SimulationProfileDraft::clearPhoto() {setValue("photoPath",QString());}
void SimulationProfileDraft::openPackFolder() {if(!directory.isEmpty())QDesktopServices::openUrl(QUrl::fromLocalFile(directory));}

void SimulationProfileDraft::refreshView()
{
    m_profileView.reset();
    if(!m_changePending) {
        m_changePending=true;
        QTimer::singleShot(0,this,[this]{m_changePending=false;emit uiChanged();});
    }
}

void SimulationProfileDraft::notifyChanged()
{
    // Synchronize domain observers now; refresh QML after its input callback.
    refreshView();
    emit changed();
}
