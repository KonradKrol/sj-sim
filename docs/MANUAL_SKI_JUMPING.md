# Ręczne skakanie w Sj.Simie

**Koncepcja do prototypowania w trybie skoków próbnych 3D.** Docelowo także do rywalizacji z komputerem i własnej kariery. Opisane sterowanie, asysty i wartości liczbowe są propozycjami do sprawdzenia w grze.

> „Wczoraj świetnie mi się skakało w Lillehammer. Dzisiaj w Ruce kompletnie nie mogę się odnaleźć na progu. Próbowałem szybciej przechodzić do lotu, ale wtedy zaczyna mi uciekać lewa narta. Zmieniłem trochę pozycję dojazdową i w końcu siadło”.

Chciałbym, żeby gracz mógł tak opisać swój trening i pokazać na powtórce, co faktycznie poprawił.

**Najważniejsza decyzja projektowa — gracz steruje zawodnikiem, który sam potrafi skakać.** Skoczek ma własną technikę, możliwości fizyczne i odruchy. Gracz decyduje, kiedy i jak wykorzystać te możliwości. Czasem najlepszą decyzją jest pozwolić zawodnikowi dokończyć ruch.

[Asysty i poziomy trudności](#asysty) · [Sterowanie](#sterowanie) · [Przebieg skoku](#skok) · [Zawodnicy i progres](#zawodnicy) · [Trening](#trening) · [Silnik](#silnik) · [Ocena i prototyp](#ocena)

<a id="asysty"></a>

## 1. Poziomy trudności i asysty

Proponuję rozwiązanie podobne do gier piłkarskich. Przy pierwszym skoku wybierasz, ile czynności przejmie gra. Później możesz osobno dostosować każdą fazę. Kto świetnie radzi sobie na progu, a wciąż gubi równowagę przy telemarku, może zostawić sobie tylko pomoc w lądowaniu.

### Cztery gotowe ustawienia

| Ustawienie | Co robisz sam | Kiedy warto wybrać |
|---|---|---|
| **Pierwsze skoki** | Rozpoczynasz wybicie, prowadzisz skoczka w locie i decydujesz, jak lądować. Gra pomaga zgrać ruchy w czasie. | Chcesz w kilka minut poczuć, jak się skacze. |
| **Sportowe** | Sam wybierasz moment i przebieg wybicia, prowadzisz lot i rozpoczynasz lądowanie. Gra pomaga przy silnych przechyłach i końcowej amortyzacji. | Chcesz samodzielnie oddać cały skok. Proponowane ustawienie domyślne. |
| **Zaawansowane** | Sam pracujesz na rozbiegu, wybijasz się, stabilizujesz lot i lądujesz. Gra pomaga tylko w wyjątkowo trudnym do opanowania przechyle. | Chcesz ćwiczyć technikę i szukać granicy ryzyka. |
| **Bez asyst** | Sam podejmujesz wszystkie decyzje dostępne w modelu sterowania. Zostają naturalne odruchy i ograniczenia ciała danego skoczka. | Chcesz pełnej odpowiedzialności za przebieg próby. |

Zmiana jednej opcji przełącza zestaw na **Własne**. Gracz może wrócić do gotowego zestawu jednym kliknięciem. Gra zapamiętuje wybór.

### Co dokładnie może robić gra

Każda asysta ma trzy ustawienia. **Pełna** pomaga przez całą daną czynność. **Częściowa** reaguje na określony problem. **Wyłączona** pozostawia wykonanie graczowi i naturalnym odruchom skoczka.

| Asysta | Pełna | Częściowa |
|---|---|---|
| Pozycja na rozbiegu | Prowadzi ciężar ciała przez łuk i ustawia biodra do odbicia. | Koryguje tylko duże odchylenie od naturalnej pozycji. |
| Wybicie | Po sygnale gracza lekko koryguje początek wyprostu i prowadzi nacisk nóg. | Gracz sam wybiera moment. Gra pomaga dokończyć wyprost po zbyt krótkim naciśnięciu. |
| Wejście w lot | Po odbiciu prowadzi przejście do naturalnego stylu skoczka. | Ogranicza groźną rotację tułowia w pierwszej fazie lotu. |
| Pochylenie w locie | Utrzymuje stabilną pozycję właściwą dla zawodnika. Gracz może ją pogłębić lub otworzyć. | Pomaga wyprowadzić skoczka z nadmiernego nurkowania lub odchylenia. |
| Równowaga boczna | Reaguje na boczne podmuchy i nierówną pracę nart. | Wkracza przy dużym, narastającym przechyle, którego zawodnik sam nie opanował. |
| Lądowanie | Gracz wybiera telemark lub dwie nogi. Gra dobiera moment przygotowania i prowadzi amortyzację. Przy braku decyzji próbuje wylądować na dwie nogi. | Gracz wybiera sposób i moment. Gra pomaga ustawić ciężar przy kontakcie i ustabilizować odjazd. |

| Asysta | Pierwsze skoki | Sportowe | Zaawansowane | Bez asyst |
|---|---|---|---|---|
| Pozycja na rozbiegu | Pełna | Częściowa | Wyłączona | Wyłączona |
| Wybicie | Pełna | Wyłączona | Wyłączona | Wyłączona |
| Wejście w lot | Pełna | Częściowa | Wyłączona | Wyłączona |
| Pochylenie w locie | Częściowa | Wyłączona | Wyłączona | Wyłączona |
| Równowaga boczna | Pełna | Częściowa | Częściowa | Wyłączona |
| Lądowanie | Pełna | Częściowa | Wyłączona | Wyłączona |

### Granica między odruchem a asystą

Skoczkowi ucieka lewa narta. Nawet przy wyłączonych asystach zawodnik instynktownie pracuje ramionami i biodrami. Reakcja zależy od jego umiejętności, obciążenia i stanu równowagi.

- **Bez asysty** sam oceniasz, czy odruch wystarczy. Możesz go wspomóc, przesadzić z kontrą albo poczekać.
- **Z częściową asystą** gra przy narastającej utracie kontroli sama zaczyna wykonywać część kontry dostępnej graczowi.
- **Z pełną asystą** gra stale prowadzi balans boczny. Możesz skupić się na pochyleniu i energii lotu.

Asysta korzysta z tych samych możliwości ruchu co człowiek. Im więcej korekty wykonał już gracz, tym mniej dodaje automat. Oba sygnały razem mieszczą się w fizycznym zakresie zawodnika. Pomoc ustępuje płynnie, żeby skoczek nie szarpnął tułowiem przy oddawaniu kontroli.

**Wspólne zasady dla wszystkich poziomów**

- Ta sama grawitacja, siła nóg, aerodynamika, geometria, wiatr i punktacja. Poziom pomocy nie daje premii ani kary w metrach.
- Asysta reaguje na bieżący stan zawodnika i dostępne sygnały. Nie zna przyszłych podmuchów. Przy wybiciu działa od chwili otrzymania sygnału, bez cofania czasu. Spóźnionego odbicia po opuszczeniu progu nie da się odzyskać.
- Pełna pomoc preferuje powtarzalne, bezpieczne wykonanie. Samodzielna gra daje swobodę wyboru bardziej ryzykownej techniki. Jej przewaga musi wynikać z lepszego wykonania.
- Wskazówki treningowe, kamera, czułość myszy i dostępność pozostają niezależne od asyst. Gracz może ćwiczyć bez asyst i jednocześnie korzystać z trenera.
- Zestaw asyst zapisujemy przy próbie. W przyszłości rekordy można filtrować według użytej pomocy. W treningu ustawienia można zmieniać przed każdą próbą.

### Jak gracz poznaje asysty

W skoku próbnym wystarczy jeden wybór **Asysty · Sportowe** i dyskretna akcja **Dostosuj**. Po rozwinięciu pokazujemy sześć krótkich wierszy w kolejności przebiegu skoku. Opis działania pojawia się przy wybranej opcji.

Po udanym treningu gracz może z powtórki przejąć tylko jedną fazę, np. pięć razy samodzielnie wylądować po identycznym locie. To naturalny sposób na wyłączanie kolejnych ułatwień. Gra może podpowiedzieć następną rzecz do przećwiczenia, a decyzja o zmianie asyst należy do gracza.

<a id="sterowanie"></a>

## 2. Sterowanie

### Porównanie wariantów

Wstępna ocena projektowa w skali 1–10. Najwięcej zależy od wyczucia ruchu w działającym prototypie.

| Model | Intuicyjność | Realizm | Rozwój umiejętności | Odporność na schematy |
|---|---:|---:|---:|---:|
| Kliknięcie i regulowanie kąta lotu | 10 | 4 | 5 | 3 |
| Gest myszą odwzorowujący całe wybicie | 6 | 7 | 9 | 5 |
| Osobna kontrola nóg, tułowia, rąk i nart | 2 | 6 | 9 | 7 |
| **Balans ciała i niezależna praca nóg** | **8** | **9** | **10** | **9** |

Ostatni wariant daje dwóm rękom różne zadania. Lewa prowadzi wyprost nóg, prawa kontroluje położenie ciężaru. Można świetnie trafić w próg, a jednocześnie pozostawić biodra z tyłu. Gracz ma szansę zauważyć tę różnicę już na pierwszej powtórce.

### Domyślny układ

| Sterowanie | Działanie |
|---|---|
| Mysz do przodu | Przeniesienie ciężaru do przodu, większe pochylenie |
| Mysz do tyłu | Cofnięcie ciężaru, otwarcie sylwetki |
| Mysz w lewo i prawo | Balans boczny |
| Spacja | Rozpoczęcie i prowadzenie wyprostu nóg |
| Lewy przycisk myszy | Przygotowanie do telemarku |
| Prawy przycisk myszy | Przygotowanie do lądowania na dwie nogi |

Mysz działa względnie, bez widocznego kursora. Gracz zmienia zamierzone ułożenie ciężaru. Po zatrzymaniu ręki zawodnik próbuje utrzymać wybraną pozycję, więc długi lot nie wymaga ciągłego przesuwania myszy do krawędzi podkładki. Zakres polecenia jest ograniczony. Pierwszy ruch w przeciwnym kierunku od razu zmienia polecenie, nawet po bardzo dużym ruchu do przodu.

Rezultat zależy od bezwładności, prędkości, obciążenia i aktualnej rotacji. Przesunięcie myszy o centymetr w dwóch różnych sytuacjach może dać zupełnie inny efekt.

Docelowo warto sprawdzić dwa dodatkowe układy. Na samej klawiaturze kierunki płynnie zwiększają lub zmniejszają wychylenie. Na samej myszy można użyć lewego przycisku do wybicia i po zakończeniu wyprostu do telemarku, z wymaganym zwolnieniem między czynnościami. W prototypie pierwszeństwo ma mysz ze spacją.

### Kto odpowiada za ruch

| Warstwa | Odpowiedzialność |
|---|---|
| Gracz | Intencja ruchu, moment wybicia, balans, prowadzenie lotu, ryzyko |
| Układ ruchowy zawodnika | Koordynacja, reakcje mięśni, opóźnienie, naturalna stabilizacja |
| Fizyka | Prędkość, rotacja, opór, siła nośna, wiatr, kontakt ze śniegiem |

Gdy gracz gwałtownie pochyla zawodnika, ciało potrzebuje czasu na wykonanie ruchu. W tym czasie zmienia się aerodynamika, która wywołuje dalszą rotację. Zawodnik zaczyna ją odruchowo kompensować. Gracz może tę reakcję wesprzeć albo przesadzić z korektą.

<a id="skok"></a>

## 3. Rozbieg

Po zejściu z belki skoczek przyjmuje swoją naturalną pozycję dojazdową. Gracz może ją korygować myszą. Dobry zawodnik powinien potrafić całkiem dobrze przejechać rozbieg samodzielnie.

| Pozycja | Potencjalna korzyść | Ryzyko |
|---|---|---|
| Bardziej zwarta | Mniejszy opór powietrza | Trudniejsze przejście do wyprostu |
| Naturalna | Dobra równowaga i powtarzalność | Niewielka utrata prędkości względem najlepszego ustawienia |
| Bardziej otwarta | Łatwiejsze przygotowanie wybicia | Większy opór |
| Mocno wychylona do przodu | Agresywne wyjście z progu | Trudniejsza kontrola rotacji |

Najciekawsze jest **przejście przez łuk**. Zmieniają się nachylenie torów i obciążenie nóg. Zawodnik może nieznacznie usiąść, stracić właściwe ustawienie bioder, przesunąć ciężar za daleko do przodu lub wejść w próg doskonale przygotowany.

Gracz widzi pracę ciała i słyszy zmianę dźwięku nart. W kamerze z oczu odczuwa też subtelny ruch głowy. Wykorzystanie rzeczywistej krzywizny torów daje szansę, by rozbieg w Bischofshofen wymagał innego wyczucia niż w Lahti. Optymalną pozycję warto uzależnić od indywidualnych predyspozycji. [Badanie aerodynamiki rozbiegu](https://journals.sagepub.com/doi/abs/10.1177/17543371221133907)

## 4. Wybicie

Wciśnięcie spacji rozpoczyna wyprost nóg. Zawodnik rozwija siłę stopniowo. Gracz prowadzi ciężar ciała myszą. Zwolnienie spacji kończy aktywny wyprost i pozwala swobodniej przejść do pozycji lotnej.

W uproszczeniu impuls od podłoża zależy od całego przebiegu siły do momentu utraty kontaktu.

$$
J = \int_{t_0}^{t_{\mathrm{oderwania}}} F(t)\,dt
$$

Kierunek działania siły i jej położenie względem środka masy wpływają na rotację. Po utracie kontaktu z progiem zawodnik może dalej prostować nogi, ale zyskuje wtedy możliwość zmiany sylwetki i rozłożenia rotacji. Impuls od podłoża już się zakończył.

Przy 90 km/h skoczek pokonuje 2,5 m w 0,1 s. Timing ma duże znaczenie. O wyniku decydują też ugięcie nóg, ustawienie bioder, kierunek siły, tempo ruchu tułowia, obciążenie nóg, prędkość dojazdowa i symetria odbicia. W badaniach zawodnicy uzyskiwali podobny całkowity impuls przy różnych przebiegach siły. [Pomiary wybicia podczas zawodów](https://www.jstage.jst.go.jp/article/jjbse/3/4/3_1999_009/_article/-char/en)

| Wykonanie | Co gracz może zauważyć |
|---|---|
| Za wcześnie | Część wyprostu kończy się jeszcze przed krawędzią. |
| Za późno | Brakuje czasu na rozwinięcie nacisku. |
| Za bardzo do góry | Wysoki tor, większy opór i utrata prędkości. |
| Za mocno do przodu | Agresywne wyjście z ryzykiem nadmiernej rotacji. |
| Biodra z tyłu | Skoczek długo nie może położyć się na nartach. |
| Nierówny nacisk | Jedna narta szybciej się otwiera, pojawia się przechylenie. |
| Znakomite wybicie | Zawodnik zachowuje prędkość i płynnie wchodzi w swój styl. |

### Ograniczenia biomechaniczne

Każdy ruch ma zakres wynikający z budowy stawów, maksymalnego tempa wyprostu, zdolności rozwijania siły, bezwładności części ciała i kontaktu z podłożem. Wyprost zużywa dostępny zakres pracy nóg. Kolejne naciśnięcie spacji nie odnawia tego zakresu. Gwałtowny ruch myszą może wywołać zbyt agresywną próbę pochylenia, a rzeczywisty ruch nadal zajmuje czas.

Dopuszczamy nietypowe, skuteczne techniki, jeśli model człowieka i zasady fizyki na nie pozwalają.

## 5. Przejście do lotu

Po odbiciu zawodnik ma już określoną prędkość, rotację, ustawienie bioder i ramion, stopień wyprostu i rozbieżność nart. Pierwsze ułamki sekundy lotu wynikają w dużej mierze z ruchu rozpoczętego na progu.

W analizach biomechanicznych opisywano zasadnicze wejście w pozycję lotną w czasie około pół sekundy. To punkt odniesienia do kalibracji. Czas wejścia powinien różnić się między skoczkami. [Opracowanie biomechaniki skoków narciarskich](https://stillmed.olympics.com/media/Document%20Library/OlympicOrg/IOC/Who-We-Are/Commissions/Medical-and-Scientific-Commission/Encyclopaedia/2011_Komi.pdf#page=109)

Gracz jeszcze na progu może zacząć prowadzić tułów do przodu. Skoczek otwiera narty i próbuje wejść w swój styl. Czasem od razu dobrze położy się na nartach. W innej próbie musi poczekać, przepada nad bulą, styka tyły nart, nierówno je otwiera albo gwałtownie ratuje się ramionami.

Warto wykorzystać istniejące atrybuty szybkości wejścia, asymetrii nart, wysokości rąk, pochylenia i stabilności. Nagłe szarpnięcie powinno wynikać z rotacji, nacisku i reakcji zawodnika.

## 6. Lot

### Prowadzenie sylwetki

Pogłębienie pozycji może poprawić aerodynamikę. Przy zbyt dużym wychyleniu skoczek zaczyna nurkować lub traci stabilność. Otwarcie sylwetki może pomóc odzyskać kontrolę kosztem prędkości.

Optymalna pozycja zmienia się wraz z prędkością względem powietrza, kątem toru lotu, wysokością nad zeskokiem i techniką zawodnika. W badaniach rozważano zarówno ustawienia optymalne w kolejnych fazach, jak i pozycje wybaczające niewielkie błędy. [Badanie dynamiki lotu w tunelu aerodynamicznym](https://journals.sagepub.com/doi/full/10.1177/17543371221111625)

### Równowaga boczna

Wiatr unosi lewą nartę. Skoczek odruchowo pracuje biodrami i rękami. Gracz chwilę później kontruje myszą. Jeżeli obie reakcje okażą się zbyt silne, skoczek przechodzi przez pozycję równowagi i przechyla się w drugą stronę.

To przykład sytuacji, w której wyczucie momentu odpuszczenia ma takie samo znaczenie jak szybka reakcja.

### Zarządzanie energią

Gracz może poprowadzić lot płasko i szybko, szukać wyższego toru z większą rezerwą nad zeskokiem, utrzymać stabilną sylwetkę albo pogłębić pozycję na granicy utraty kontroli. Strategia wynika z ruchów podczas skoku. Na mamutach szczególnie ważne będzie zachowanie prędkości na drugą część lotu.

## 7. Wiatr

Wykorzystujemy ciągłe pole wiatru Sj.Sima. W każdym kroku symulacji sprawdzamy wiatr w aktualnym miejscu i czasie. Podmuch zmienia prędkość przepływu powietrza wokół skoczka, siłę nośną, opór, moment obrotowy i stabilność nart. Zmiana sylwetki wpływa następnie na to, jak zawodnik wykorzysta dalszą część tego samego podmuchu.

### Przykład na K125

| Odcinek | Wiatr | Sytuacja |
|---|---|---|
| 0–20 m | 0,5 m/s w plecy | Trochę spóźnione wybicie, niski tor. |
| 20–45 m | 1,1 m/s w plecy | Zawodnik zaczyna przepadać. |
| 45–65 m | Przejście przez ciszę | Gracz próbuje zachować prędkość. |
| 65–85 m | 1,8 m/s pod narty | Skoczek odzyskuje wysokość względem zeskoku. |
| 85–105 m | 2,3 m/s pod narty z boku | Jedna narta się unosi. Trzeba ocenić, czy potrzebna jest kontra. |
| 105–130 m | 1,0 m/s pod narty | Jeśli udało się utrzymać prędkość i równowagę, można jeszcze powalczyć o dobry wynik. |

Słabsza próba może skończyć się przed korzystnym podmuchem. Dwie osoby, które do niego dolecą, mogą wykorzystać go zupełnie inaczej.

W badaniu siedmiu scenariuszy wiatrowych optymalizacja kąta natarcia nart dała w modelu badaczy do 1,8 m na dużej skoczni i do 6,4 m na mamucie. To skala do porównania podczas kalibracji, bez sztywnych limitów dla gry. [Optimization of the flight technique in ski jumping](https://www.sciencedirect.com/science/article/pii/S0021929019302015)

Obecny system pomiarów i rekompensat otrzymuje rzeczywisty czas lotu i przebytą trasę. Wiatr odczuty przez zawodnika i oficjalny pomiar mogą się różnić, tak jak w obecnym Sj.Simie.

## 8. Napięcie i swoboda ruchu

Jak oddać sytuację, w której zawodnik próbuje kontrolować wszystko naraz i zaczyna się spinać?

Proponuję obliczać napięcie na podstawie pracy wykonywanej przez zawodnika. Wpływają na nie gwałtowne korekty, szybkie odwracanie kierunku ruchu, jednoczesne próby maksymalnego wykorzystania kilku możliwości, niestabilna pozycja i długie utrzymywanie sylwetki na granicy zakresu ruchu.

Krótkie napięcie może pomóc usztywnić pozycję. Przy nadmiernym napięciu zawodnik gorzej amortyzuje zaburzenia, trudniej mu wykonać delikatną kontrę, a przy lądowaniu brakuje swobody. Kiedy obciążenie maleje, swoboda stopniowo wraca.

Gracz zauważa to w aktywniejszej pracy rąk, ruchach nart i mniej płynnej sylwetce. Osobny pasek napięcia jest zbędny. Liczy się rzeczywista praca ciała. Ruch myszą poza zakresem możliwej korekty nie powinien naliczać dodatkowej kary.

To hipoteza projektowa do sprawdzenia. Jeżeli sama bezwładność i ograniczenia ruchu wystarczą, warto zachować prostsze rozwiązanie.

## 9. Lądowanie i odjazd

**Lewy przycisk myszy rozpoczyna telemark.** Zawodnik otwiera sylwetkę, ustawia narty względem zeskoku, wysuwa preferowaną nogę i przygotowuje się do amortyzacji. Gracz nadal prowadzi ciężar ciała myszą.

**Prawy przycisk myszy rozpoczyna lądowanie na dwie nogi.** Proponuję, żeby było łatwiejsze do przygotowania w ostatniej chwili i gorzej oceniane przez sędziów. Można zrezygnować z rozpoczętego telemarku i spróbować uratować skok. Szansa na udaną zmianę maleje wraz z wysunięciem nogi i zbliżaniem się do śniegu.

Na wynik wpływają przygotowanie nóg, prędkość prostopadła do powierzchni zeskoku, ustawienie nart względem stoku, symetria, położenie środka ciężkości, zdolność amortyzacji i wcześniejsza utrata równowagi.

Możliwy jest piękny telemark na 143. metrze skoczni HS140 i podpórka na 117. metrze po źle przygotowanym lądowaniu. Sposób ustawienia nart przed kontaktem wpływa również na aerodynamikę i obciążenia przy lądowaniu. [Badanie przygotowania do lądowania](https://pmc.ncbi.nlm.nih.gov/articles/PMC6603655/)

Po dotknięciu śniegu gracz przez chwilę nadal kontroluje równowagę. Może uratować zachwianie, dotknąć śniegu dłonią lub upaść po pozornie udanym telemarku. Po ustabilizowaniu pozycji dalszy odjazd przejmuje zawodnik.

<a id="zawodnicy"></a>

## 10. OVR, forma i idealny skok słabszego zawodnika

Idealnie wykonana próba powinna być znakomitym skokiem **tego konkretnego zawodnika**. Może przy tym przegrać z przeciętną próbą światowej czołówki. Gracz powinien móc zrozumieć różnicę, oglądając prędkość, odbicie i przebieg lotu.

OVR określa potencjał ruchowy. Forma zmienia bieżącą dostępność tych możliwości. Kalibrujemy zdolność do rozwijania siły, koordynację i utrzymanie sprawnej sylwetki.

| Właściwość | Słabszy zawodnik | Wybitny zawodnik |
|---|---|---|
| Rozwijanie siły | Mniejszy dostępny impuls | Większy dostępny impuls |
| Wyprost | Trudniej wykorzystać cały ruch | Sprawniejsze wykorzystanie zakresu |
| Koordynacja | Trudniej połączyć ruch nóg i bioder | Większy margines poprawnego wykonania |
| Pozycja aerodynamiczna | Trudniejsza do utrzymania | Stabilniejsza |
| Odruchy | Częściej niedokładne | Zwykle skuteczniejsze |
| Ratowanie skoku | Mniej dostępnych korekt | Więcej możliwości odzyskania kontroli |

Trzeba uważać na wielokrotne naliczanie przewagi OVR. Jeżeli lepsze parametry fizyczne dają już odpowiednią różnicę, dodatkowe pogarszanie sterowności słabszego zawodnika byłoby frustrujące. Najpierw kalibrujemy możliwości, potem sprawdzamy, ile różnic w koordynacji warto dodać.

### Przykładowy cel kalibracji na K120

Ta sama belka, forma 50, bezwietrzne warunki. Liczby ilustrują zamierzony układ wyników. Nie są pomiarami z prototypu ani limitami odległości.

| OVR | Słaby skok | Przyzwoity | Bardzo dobry | Niemal idealny |
|---:|---:|---:|---:|---:|
| 60 | 91 m | 105 m | 111 m | 116 m |
| 70 | 98 m | 111 m | 117 m | 122 m |
| 80 | 105 m | 117 m | 123 m | 128 m |
| 90 | 112 m | 123 m | 129 m | 134 m |
| 95 | 115 m | 126 m | 132 m | 137 m |
| 100 | 118 m | 129 m | 135 m | 140 m |

W Sj.Simie 2.8.0 domyślny współczynnik na K120 daje około 5,56 m różnicy w początkowej rezerwie na każde 10 punktów jakości. To dobry punkt wyjścia do porównywania rozkładów wyników. W przyszłej karierze równolegle rozwijałyby się umiejętności gracza i możliwości sportowe prowadzonego skoczka.

## 11. Indywidualność skoczków

| Cecha | Proponowane odczucie podczas sterowania |
|---|---|
| Regularny IV | Przewidywalna reakcja na polecenia, łatwiejsze powtarzanie dobrych prób |
| Nieprzewidywalny IV | Większe różnice między wykonaniami, trudniejsza stabilizacja |
| Lotnik | Naturalna łatwość prowadzenia długiego lotu |
| Specjalista małych skoczni | Sprawniejsze wykorzystanie wybicia |
| Szybkie wejście w lot | Ryzyko zbyt wczesnego pogłębienia pozycji |
| Powolne wejście w lot | Potrzeba cierpliwości po wybiciu |
| Duża asymetria nart | Charakterystyczny sposób balansowania |
| Wysoko prowadzone ręce | Inny przebieg korekt tułowia i reakcji na zaburzenia |
| Stylista | Większa swoboda wykonania telemarku |

Suwaki stylu w obecnej grze służą wizualizacji. W sterowaniu ręcznym warto wykorzystać ich wpływ na **sposób wykonania ruchu**, pilnując porównywalnego potencjału sportowego różnych stylów. Gdy jeden zestaw ustawień daje każdemu pięć metrów przewagi, znika sens różnicowania techniki.

Można sprawdzić również drobne, stałe różnice reakcji wynikające z identyfikatora zawodnika. Jeden szybciej reaguje biodrami, drugi wolniej uspokaja narty, trzeci dobrze wykorzystuje trochę wcześniejszy wyprost. Gracz poznaje te cechy podczas treningu, bez konieczności ustawiania kolejnych parametrów w edytorze.

## 12. Pamięć i zmienność dyspozycji

Na początku wystarczą trzy skale czasu.

| Poziom | Czas trwania | Co się zmienia |
|---|---|---|
| Charakterystyka zawodnika | Stała | Naturalna technika i reakcje |
| Dyspozycja treningowa | Kilka lub kilkanaście skoków | Niewielkie zmiany dynamiki i koordynacji |
| Wykonanie próby | Jeden skok | Drobne odchylenia ruchu i reakcji |

Dyspozycja w sesji zmienia się płynnie. Przez sześć prób skoczek wyjątkowo dobrze wychodzi z progu, później trochę gorzej. Gracz może zauważyć różnicę i dostosować technikę. Przebieg dyspozycji jest niezależny od bicia rekordów. Trwałe uczenie zawodnika nawyków zostawiłbym do rozważenia przy projektowaniu kariery.

### Trzy sposoby treningu

| Tryb | Co dostajesz |
|---|---|
| **Naturalny** | Zmienne warunki i wykonanie. Dobre sprawdzenie, czy opanowana technika sprawdza się w różnych sytuacjach. |
| **Powtarzalny** | Identyczny stan początkowy, przebieg pola wiatru i dyspozycja. Zmieniasz jeden element własnego ruchu i porównujesz wynik. |
| **Stałe warunki** | Ten sam wiatr z naturalną zmiennością zawodnika. Dobre ćwiczenie powtarzalności wybicia. |

W trybie powtarzalnym identyczne pole wiatru dalej może dać inną ekspozycję. Po zmianie toru lub prędkości zawodnik dociera do kolejnych podmuchów w innych chwilach.

## 13. Mistrzostwo i odporność na schematy

Po stu godzinach gracz powinien móc niemal perfekcyjnie opanować konkretną próbę w spokojnych warunkach. Prawdziwym sprawdzianem będzie przejście na inną skocznię, innego zawodnika lub zmienny wiatr.

Odporność na jeden uniwersalny schemat budują różnice geometrii, wpływ rozbiegu na wybicie, indywidualne reakcje, dyspozycja, wiatr, bezwładność i zależność każdej fazy od poprzedniej.

Odrzuciłbym losowe przesuwanie idealnego momentu odbicia, zmienianie czułości myszy, ukryte kary za powtarzanie techniki, pogarszanie dyspozycji po rekordach, losowanie upadku w oderwaniu od lądowania i sztywne limity odległości według OVR.

**Próba kontrolna dla projektu** — nagrywamy wejścia z rekordowego skoku i odtwarzamy je w wielu warunkach. Jeżeli na większości skoczni i zawodników ten sam przebieg ruchów regularnie pokonuje gracza reagującego na sytuację, trzeba znaleźć uproszczenie modelu, które to umożliwia. W identycznej próbie kontrolnej te same wejścia powinny dawać ten sam wynik.

## 14. Kamery, HUD i dźwięk

### Z oczu skoczka

Na rozbiegu widać tory, ręce i fragmenty nart. Na łuku zmienia się obciążenie i położenie głowy. Przy wybiciu przesuwa się pole widzenia względem zeskoku. W locie widać pracę nart i zmianę horyzontu podczas zachwiania. Przed lądowaniem gracz obserwuje zbliżającą się powierzchnię stoku.

Głowa i wzrok wymagają częściowej stabilizacji. Warto umożliwić ograniczenie kołysania bez zmiany mechaniki. To najbardziej obiecująca kamera pod względem wrażenia obecności na skoczni.

### Dron FPV

Proponowana kamera domyślna do nauki. Widać całego zawodnika, obie narty, kierunek lotu i zeskok. Podczas aktywnego sterowania ograniczamy niezależne przechyły i opóźnienie drona, żeby ruch kamery łatwo było odróżnić od utraty równowagi skoczka.

### Transmisja telewizyjna i inne ujęcia

Kamera boczna świetnie pokazuje wysokość lotu i położenie ciała względem profilu. Warto udostępnić też pozostałe kamery. Kierunki sterowania odnoszą się do zawodnika niezależnie od strony, z której patrzy kamera. Zmiana ujęcia nie może nagle odwrócić działania myszy.

Podczas próby mysz prowadzi skoczka. Edycja kamery wymaga osobnego trybu na pauzie. Na czas nauki gracz może zablokować jedno ujęcie, aby uniknąć cięcia na progu.

### Dźwięk i informacje na ekranie

- Narastający szum rozbiegu, zmiana dźwięku nart na łuku i odciążenie przy wyjściu z progu.
- Szum powietrza zależny od pozycji, kierunkowy podmuch w słuchawkach i delikatne trzepotanie kombinezonu przy zaburzeniu.
- Oddzielne odgłosy kontaktu obu nart ze śniegiem.

Zachowujemy obecny HUD z możliwością ograniczenia szczegółów. Obraz zawodnika i dźwięk dają podstawowe informacje o stanie skoku. Wskazówki dotyczące techniki trafiają głównie do analizy po próbie. Bez celownika, paska równowagi i zielonej strefy wybicia.

<a id="trening"></a>

## 15. Trzy funkcje treningowe

### Przejmij sterowanie w dowolnym momencie powtórki

Po skoku na 128 m gracz wraca do 65. metra i wybiera **Przejmij sterowanie**. Gra odtwarza krótki fragment przed wybranym momentem, a następnie przekazuje kontrolę z zachowaniem prędkości, rotacji, sylwetki, wiatru, napięcia i trwających odruchów.

Można piętnaście razy ćwiczyć samo lądowanie po rekordowym locie. Oryginał zostaje dostępny do porównania. Przy przejęciu kontrolę myszy trzeba płynnie powiązać z aktualną pozycją skoczka, żeby pierwszy ruch nie powodował skoku sylwetki.

### Porównaj dwie próby

Obie próby oglądamy jednocześnie. Jeden zawodnik jest półprzezroczysty. Można zsynchronizować skoki względem wybicia, konkretnego metra lub lądowania. Na bocznym ujęciu widać utratę wysokości, na ujęciu zza pleców moment, w którym zaczęła uciekać narta.

### Wirtualny trener

Po skoku silnik może powtórzyć symulację, zmieniając pojedynczy fragment sterowania. Do takiej analizy wystarczą obliczenia gry. Pokazujemy jedną konkretną wskazówkę i umożliwiamy obejrzenie porównania.

Tak mogłyby wyglądać dwie przykładowe wskazówki.

> **131,5 m**<br>
> Bardzo dobre wyjście z progu. Przy 78. metrze za mocno skontrowałeś boczny podmuch. W próbie z łagodniejszą korektą zachowałeś o 1,2 km/h więcej.

> **124,0 m**<br>
> Pod koniec rozbiegu biodra zostały z tyłu. W tych samych warunkach wcześniejsze rozpoczęcie wyprostu dało 128,5 m.

W grze każda liczba musi wynikać z faktycznego przeliczenia. Jeżeli różne korekty dają sprzeczne wyniki, lepiej pokazać samo porównanie. Trener może też zaproponować przejęcie sterowania tuż przed błędem.

<a id="silnik"></a>

## 16. Integracja z Sj.Simem

### Jak działa wersja 2.8.0

W [Jump3DTrial.cpp](../source/UI/Quick/Jump3DTrial.cpp) skok próbny przechodzi przez [JumpSimulator](../source/simulator/JumpSimulator.cpp). Gra zna wynik przed rozpoczęciem odtwarzania 3D.

[Engine.cpp](../source/simulation-v2/Engine.cpp) i [FlightModel.cpp](../source/simulation-v2/FlightModel.cpp) wyznaczają jakość skoku, początkową rezerwę odległości i jej zużycie w kolejnych fragmentach lotu. Uwzględniają wiatr, zaburzenia i opór geometrii. Następnie silnik oblicza lądowanie, noty i rekompensaty.

[JumpAnimation.cpp](../source/jump3d/JumpAnimation.cpp) ma już obliczenia prędkości na rozbiegu, tarcia, krzywizny torów, składowych prędkości po odbiciu, siły nośnej, oporu, ruchu bocznego i stabilizacji sylwetki. Symulacja ruchu korzysta z kroku 1/240 s. Dziś wielokrotnie przelicza trajektorię, dobierając parametry do docelowej odległości. W skrajnych sytuacjach dodatkowo koryguje wysokość lotu, aby trafić w wyznaczone miejsce.

### Jak liczyć interaktywny skok

W trybie ręcznym musimy znać warunki początkowe i rozwijać skok do chwili kontaktu ze stokiem. Konkretna odległość pojawia się dopiero po lądowaniu.

~~~mermaid
flowchart TD
    A["OVR, forma, perki i styl"] --> D["Ruch i reakcje skoczka"]
    B["Gracz i wybrane asysty"] --> D
    C["Sterowanie rywala komputerowego"] --> D
    D --> E["Fizyka w czasie rzeczywistym"]
    F["Wiatr i geometria skoczni"] --> E
    E --> D
    E --> G["Obecny renderer 3D, HUD i kamery"]
    E --> H["Kontakt ze śniegiem"]
    H --> I["Odległość, lądowanie, noty i rekompensaty"]
~~~

Dla danego zawodnika polecenia dostarcza gracz z wybranymi asystami albo komputer. Wspólna fizyka pozwoli oglądać rywali i samemu skakać w tym samym konkursie.

| Element | Plan |
|---|---|
| OVR, forma, perki | Wykorzystać [QualityModel](../source/simulation-v2/QualityModel.cpp) do określenia potencjału. Rozdzielić dyspozycję i błędy wykonania, żeby tej samej pomyłki nie naliczać dwukrotnie. |
| Rozbieg i profil | Wykorzystać [HillGeometry](../source/jump3d/HillGeometry.h), geometrię belki, nachylenie, krzywiznę i obecne obliczenia prędkości. Powiązać opór i nacisk z pozycją. |
| Wybicie i lot | Wydzielić obliczenia wykonywane w pojedynczym kroku. Zastąpić zależności od przyszłej odległości aktualnym stanem ruchu. Powiązać siły i rotację z ułożeniem ciała i nart. |
| Wiatr | Próbkować istniejące pole wiatru według rzeczywistej pozycji i czasu. Rejestrować przebieg do pomiarów, analizy i powtórek. |
| Lądowanie | Wykrywać kontakt nart z profilem i oceniać przebieg amortyzacji. Rodzaj lądowania i zachwiania wynikają z wykonania. |
| Noty i rekompensaty | Wykorzystać [LandingModel](../source/simulation-v2/LandingModel.cpp), [FieldWindMeasurement](../source/simulation-v2/FieldWindMeasurement.cpp) i [Scoring](../source/simulation-v2/Scoring.cpp). Dostosować ocenę stylu do zaobserwowanych błędów. |
| Obraz | Dostarczać aktualną klatkę ruchu do [Jump3DView](../source/UI/Quick/Jump3DView.cpp). Zachować model, stroje, skocznie, pogodę, HUD, dźwięk i efekty. |
| Kamery | [Część obecnych kamer](../source/jump3d/Cameras.cpp) odczytuje przyszłe położenie i czas lądowania. W locie użyć krótkiej, aktualizowanej prognozy. W powtórce dostępna jest cała trasa. |
| Powtórki | Zapisywać warunki początkowe, wersję modelu, sterowanie, asysty i okresowe stany ruchu. Zachować ścieżkę odtwarzania starszych skoków. |

Fizyka powinna pracować w stałym kroku czasowym niezależnie od liczby klatek obrazu. Wejścia muszą mieć znaczniki czasu, żeby różnice między 30, 60 i 144 FPS nie decydowały o momencie wybicia. Dla taniego odtwarzania i przejmowania sterowania warto zapisywać stan okresowo i odtwarzać tylko brakujący fragment.

### Jak pogodzić skoki gracza i rywali

Najpierw wprowadzamy ręczne skoki próbne. Obecny silnik daje punkt odniesienia do kalibracji wyników na różnych skoczniach, przy różnych belkach, wietrze i poziomach zawodników.

Przed dopuszczeniem ręcznej gry w konkursach rywale powinni korzystać z identycznego modelu ruchu. Komputer wydaje polecenia w tych samych granicach, z opóźnieniem reakcji i bez wiedzy o przyszłych podmuchach. Jego skok można obliczyć z wyprzedzeniem bez renderowania i potem obejrzeć w 3D.

W rozgrywkach w pełni symulowanych nadal można korzystać z szybkiego modelu. Najtrudniejsze będzie zbliżenie rozkładów wyników obu modeli, zwłaszcza na mamutach, w silnym wietrze i na skoczniach o nietypowym profilu. Porównujemy średnie, rozrzut, skrajne próby, częstość błędów i różnice między poziomami OVR.

<a id="ocena"></a>

## 17. Surowa ocena koncepcji

Oceny dotyczą potencjału po dobrej implementacji. Grywalność i wyczucie sterowania wymagają sprawdzenia w działającym prototypie.

| Wymaganie | Ocena | Największa trudność |
|---|---:|---|
| Wykorzystanie obecnego 3D | 9,5/10 | Kamery i animacje zakładające znajomość wyniku |
| Odporność na wyuczone schematy | 8,5/10 | Możliwość znalezienia dominującej strategii |
| Realizm | 9/10 | Kalibracja aerodynamiki i biomechaniki |
| Kontrola całego skoku | 10/10 | Płynne przejścia między fazami |
| Satysfakcja i progres | 9,5/10 | Czytelność przyczyn porażki |
| Ograniczenie nadmiernej kontroli | 9/10 | Naturalna reakcja zawodnika na nadmiar korekt |
| Indywidualność skoczków | 9,5/10 | Balans między stylami |
| Odczuwalność wiatru | 9,5/10 | Wiarygodność zaburzeń aerodynamicznych |
| Integracja z obecnym silnikiem | 7/10 | Przejście od zadanej odległości do fizyki na żywo |
| Różnorodność błędów | 9,5/10 | Wiarygodne konsekwencje ruchu |
| Klawiatura i mysz | 9/10 | Brak fizycznego czucia nacisku i przeciążenia |
| Uczciwość i zrozumiałość wyniku | 9/10 | Rozróżnienie błędów sterowania i możliwości zawodnika |
| Przyjemność z wielokrotnego treningu | 10/10 | Powtórki i szybkie ponawianie prób |

Średnio około **9,2/10**. Największą niewiadomą po dodaniu asyst jest to, czy gracz wyczuje, kiedy sam opanował trudną sytuację. W analizie po próbie warto umożliwić podejrzenie, w którym momencie i jak mocno pomogła gra.

### Trzy kompromisy

1. **Realizm i kontrola.** Prawdziwy skoczek czuje obciążenie nóg, położenie ciała i przepływ powietrza. Gracz ma głównie obraz i dźwięk. Część odpowiedzialności muszą przejąć odruchy zawodnika. Asysty pozwalają regulować dodatkową pomoc.
2. **Powtarzalność i różnorodność.** Perfekcyjnie powtarzalne warunki umożliwiają opanowanie perfekcyjnej próby. Zmienność zwykłego treningu powinna mieć przyczyny, które gracz może rozpoznać.
3. **Fizyka i obecny balans.** Dzisiejszy Sj.Sim jest kalibrowany pod rozkłady wyników. Osiągnięcie podobnych rezultatów w fizyce interaktywnej będzie wymagało wielu porównań.

## 18. Kolejność prototypowania

Na początek wystarczą jedna skocznia K120, jeden zawodnik, cisza i obecna kamera FPV.

1. Prędkość rozbiegu i fizyczne wybicie.
2. Porównanie trzech prototypów wybicia na tej samej skoczni — kliknięcie, gest myszą oraz niezależny wyprost nóg i prowadzenie ciężaru.
3. Swobodny lot bez wcześniej ustalonej odległości.
4. Sterowanie pochyleniem, naturalne odruchy i pierwsze porównanie gry z pomocą i bez niej.
5. Fizyczne lądowanie, amortyzacja i odjazd.
6. Wiatr, asymetria, balans boczny i strojenie asyst.
7. OVR, forma, perki i indywidualne style.
8. Pozostałe skocznie i kamery.
9. Powtórki z przejmowaniem sterowania, porównanie prób i trener.
10. Kalibracja względem obecnej symulacji i próby z komputerowym rywalem.

### Co rozstrzygnie pierwszy prototyp

- Czy po pierwszym nieudanym skoku gracz potrafi wskazać jedną rzecz, którą chce poprawić?
- Czy po wyłączeniu pojedynczej asysty rozumie, za co właśnie przejął odpowiedzialność?
- Czy łagodniejszy ruch może uratować próbę, którą mocna kontra pogarsza?
- Czy ten sam zapis wejść przy identycznym stanie początkowym daje ten sam skok na różnych ustawieniach grafiki?
- Czy różne techniki bywają skuteczne w zależności od zawodnika, skoczni i warunków?

**Najważniejsze pytanie już po trzecim etapie** — czy na jednej skoczni, jednym zawodnikiem, w idealnej ciszy, bez kariery, rekordów i nagród masz ochotę oddać jeszcze jeden skok?
