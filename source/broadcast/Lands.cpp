#include "Lands.h"
#include <QHash>
#include <QLocale>

namespace Broadcast {
namespace Lands {
namespace {
struct Land {const char *polish,*ofPolish,*english,*czech,*ofCzech;};
const QHash<QString,Land> &lands()
{
    static const QHash<QString,Land> all{
        {"ALB",{"Albania","Albanii","Albania","Albánie","Albánie"}},{"AND",{"Andora","Andory","Andorra","Andorra","Andorry"}},
        {"ARG",{"Argentyna","Argentyny","Argentina","Argentina","Argentiny"}},{"ARM",{"Armenia","Armenii","Armenia","Arménie","Arménie"}},
        {"AUS",{"Australia","Australii","Australia","Austrálie","Austrálie"}},{"AUT",{"Austria","Austrii","Austria","Rakousko","Rakouska"}},
        {"BEL",{"Belgia","Belgii","Belgium","Belgie","Belgie"}},{"BIH",{"Bośnia i Hercegowina","Bośni i Hercegowiny","Bosnia and Herzegovina","Bosna a Hercegovina","Bosny a Hercegoviny"}},
        {"BLR",{"Białoruś","Białorusi","Belarus","Bělorusko","Běloruska"}},{"BRA",{"Brazylia","Brazylii","Brazil","Brazílie","Brazílie"}},
        {"BUL",{"Bułgaria","Bułgarii","Bulgaria","Bulharsko","Bulharska"}},{"CAN",{"Kanada","Kanady","Canada","Kanada","Kanady"}},
        {"CHI",{"Chile","Chile","Chile","Chile","Chile"}},{"CHN",{"Chiny","Chin","China","Čína","Číny"}},
        {"CRO",{"Chorwacja","Chorwacji","Croatia","Chorvatsko","Chorvatska"}},{"CYP",{"Cypr","Cypru","Cyprus","Kypr","Kypru"}},
        {"CZE",{"Czechy","Czech","Czechia","Česko","Česka"}},{"DEN",{"Dania","Danii","Denmark","Dánsko","Dánska"}},
        {"ESP",{"Hiszpania","Hiszpanii","Spain","Španělsko","Španělska"}},{"EST",{"Estonia","Estonii","Estonia","Estonsko","Estonska"}},
        {"FIN",{"Finlandia","Finlandii","Finland","Finsko","Finska"}},{"FRA",{"Francja","Francji","France","Francie","Francie"}},
        {"GBR",{"Wielka Brytania","Wielkiej Brytanii","Great Britain","Velká Británie","Velké Británie"}},{"GEO",{"Gruzja","Gruzji","Georgia","Gruzie","Gruzie"}},
        {"GER",{"Niemcy","Niemiec","Germany","Německo","Německa"}},{"GRE",{"Grecja","Grecji","Greece","Řecko","Řecka"}},
        {"HUN",{"Węgry","Węgier","Hungary","Maďarsko","Maďarska"}},{"IND",{"Indie","Indii","India","Indie","Indie"}},
        {"IRL",{"Irlandia","Irlandii","Ireland","Irsko","Irska"}},{"ISL",{"Islandia","Islandii","Iceland","Island","Islandu"}},
        {"ISR",{"Izrael","Izraela","Israel","Izrael","Izraele"}},{"ITA",{"Włochy","Włoch","Italy","Itálie","Itálie"}},
        {"JPN",{"Japonia","Japonii","Japan","Japonsko","Japonska"}},{"KAZ",{"Kazachstan","Kazachstanu","Kazakhstan","Kazachstán","Kazachstánu"}},
        {"KGZ",{"Kirgistan","Kirgistanu","Kyrgyzstan","Kyrgyzstán","Kyrgyzstánu"}},{"KOR",{"Korea Południowa","Korei Południowej","South Korea","Jižní Korea","Jižní Koreje"}},
        {"KOS",{"Kosowo","Kosowa","Kosovo","Kosovo","Kosova"}},{"LAT",{"Łotwa","Łotwy","Latvia","Lotyšsko","Lotyšska"}},
        {"LIE",{"Liechtenstein","Liechtensteinu","Liechtenstein","Lichtenštejnsko","Lichtenštejnska"}},{"LTU",{"Litwa","Litwy","Lithuania","Litva","Litvy"}},
        {"LUX",{"Luksemburg","Luksemburga","Luxembourg","Lucembursko","Lucemburska"}},{"MDA",{"Mołdawia","Mołdawii","Moldova","Moldavsko","Moldavska"}},
        {"MEX",{"Meksyk","Meksyku","Mexico","Mexiko","Mexika"}},{"MGL",{"Mongolia","Mongolii","Mongolia","Mongolsko","Mongolska"}},
        {"MKD",{"Macedonia Północna","Macedonii Północnej","North Macedonia","Severní Makedonie","Severní Makedonie"}},{"MNE",{"Czarnogóra","Czarnogóry","Montenegro","Černá Hora","Černé Hory"}},
        {"NED",{"Holandia","Holandii","Netherlands","Nizozemsko","Nizozemska"}},{"NOR",{"Norwegia","Norwegii","Norway","Norsko","Norska"}},
        {"NZL",{"Nowa Zelandia","Nowej Zelandii","New Zealand","Nový Zéland","Nového Zélandu"}},{"POL",{"Polska","Polski","Poland","Polsko","Polska"}},
        {"POR",{"Portugalia","Portugalii","Portugal","Portugalsko","Portugalska"}},{"PRK",{"Korea Północna","Korei Północnej","North Korea","Severní Korea","Severní Koreje"}},
        {"ROU",{"Rumunia","Rumunii","Romania","Rumunsko","Rumunska"}},{"RSA",{"Południowa Afryka","Południowej Afryki","South Africa","Jihoafrická republika","Jihoafrické republiky"}},
        {"RUS",{"Rosja","Rosji","Russia","Rusko","Ruska"}},{"SLO",{"Słowenia","Słowenii","Slovenia","Slovinsko","Slovinska"}},
        {"SRB",{"Serbia","Serbii","Serbia","Srbsko","Srbska"}},{"SUI",{"Szwajcaria","Szwajcarii","Switzerland","Švýcarsko","Švýcarska"}},
        {"SVK",{"Słowacja","Słowacji","Slovakia","Slovensko","Slovenska"}},{"SWE",{"Szwecja","Szwecji","Sweden","Švédsko","Švédska"}},
        {"TUR",{"Turcja","Turcji","Türkiye","Turecko","Turecka"}},{"UKR",{"Ukraina","Ukrainy","Ukraine","Ukrajina","Ukrajiny"}},
        {"USA",{"Stany Zjednoczone","Stanów Zjednoczonych","United States","Spojené státy","Spojených států"}},{"UZB",{"Uzbekistan","Uzbekistanu","Uzbekistan","Uzbekistán","Uzbekistánu"}}
    };
    return all;
}
QString text(const char *t) {return QString::fromUtf8(t);}
}

QString name(const QString &code,const QString &known)
{
    const auto it=lands().constFind(code);if(it==lands().cend() || (!known.isEmpty() && known!=code && known!=text(it->polish)))return known; // renamed by the user
    const auto language=QLocale().language();
    return text(language==QLocale::Polish?it->polish:language==QLocale::Czech?it->czech:it->english);
}

QString team(const QString &code,const QString &known)
{
    const auto it=lands().constFind(code);const auto language=QLocale().language();
    const bool usual=it!=lands().cend() && (known.isEmpty() || known==text(it->polish) || known==text(it->english) || known==text(it->czech));
    if(language==QLocale::Polish)return usual?QString::fromUtf8("drużyna ")+text(it->ofPolish):QString::fromUtf8("drużyna kraju ")+known;
    if(language==QLocale::Czech)return usual?QString::fromUtf8("tým ")+text(it->ofCzech):QString::fromUtf8("tým země ")+known;
    return usual?text(it->english):known;
}
}
}
