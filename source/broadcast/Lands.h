#pragma once
#include <QString>

namespace Broadcast {

// Countries in the languages of the programme. The database knows only one name of a country, and in Polish
// or Czech a sentence about a team needs another case: "wygrywa drużyna Niemiec", never "wygrywa Niemcy".
namespace Lands {
QString name(const QString &code,const QString &known); // the name of the database stays when nothing better is known
QString team(const QString &code,const QString &known); // who jumps for it, for the middle of a sentence
}

}
