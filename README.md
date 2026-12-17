# Sj.Sim

Symulator skoków narciarskich. Układasz sezon, wybierasz skoczków i skocznie, rozgrywasz konkursy. Wyniki zależą od umiejętności, formy, perków, wiatru, belki i lądowania.

![Nocny lot w Planicy](docs/images/readme-planica-noc.jpg)

- Sezony z własnym kalendarzem, kwalifikacjami i klasyfikacjami.
- Konkursy indywidualne, KO i drużynowe oraz pojedyncze skoki.
- Podgląd każdego skoku w 3D: 132 skocznie z listy FIS, pory roku i dnia, pogoda, kamery i powtórki jak w telewizji, ceremonia na podium.
- Zapowiedzi jak w telewizji: faworyt, kursy, ciekawostki, wiatr, klasyfikacje i lista startowa, a po konkursie wyniki ze zmianami miejsc.
- Edytory skoczków, skoczni, zasad i punktacji. Paczki można importować i udostępniać.
- Laboratorium do porównywania wyników i dostrajania symulacji.
- Polski, angielski i czeski. Jasny i ciemny motyw.

## Konkurs w 3D

Skok liczy symulacja. Widok 3D pokazuje go na skoczni zbudowanej według jej certyfikatu, z tym samym wiatrem, belką i odległością.

W przeglądzie sezonu wybierz „Rozegraj na żywo (3D)”. Zawody zaczyna zapowiedź, w przerwie i na końcu są wyniki z awansami. Kursy i ciekawostki powstają tylko z wyników, nie z ukrytej formy zawodników. Styl, tempo, plansze i ujęcia wybierzesz w „Dostosuj” w widoku 3D, z podglądem. Zapowiedź możesz też wyłączyć.

![Zawodnik na belce, nocny konkurs w Zakopanem](docs/images/readme-konkurs-belka.jpg)

![Lądowanie z wynikiem i prędkościami lotu](docs/images/readme-konkurs-lot.jpg)

![Vikersund o zachodzie słońca](docs/images/readme-vikersund.jpg)

![Zbliżenie nocą w Zakopanem](docs/images/readme-zakopane-noc.jpg)

## Program

![Menu główne](docs/images/menu.png)

![Wyniki konkursu](docs/images/readme-wyniki.png)

![Edytor bazy danych](docs/images/baza-danych.png)

![Wygląd i styl lotu zawodnika](docs/images/readme-wyglad.png)

## Uruchomienie

Windows: pobierz i uruchom instalator `SjSim-…-Setup.exe`. Linux: pobierz jeden plik `SjSim-….AppImage`, nadaj mu prawo uruchamiania i otwórz. Paczki i zapisy pozostają w `Dokumenty/SjSimData`. [Instalacja, aktualizacje i budowanie wydań](docs/DISTRIBUTION.md).

## Development

C++17, Qt 6 i QML; build przez qmake. [Przygotowanie Windows](docs/WINDOWS_SETUP.MD), [laboratorium](docs/BALANCE_LAB.md), [playground i CLI](docs/PLAYGROUND_V2.md).

GitHub Actions buduje instalator Windows i AppImage dla Linuksa po pushu. Są dostępne w artefaktach workflow; tag `v…` dodatkowo tworzy wydanie. [Lokalna weryfikacja deployu](docs/development/DEPLOY.md).

Paczkę ze zdjęciami i zależnościami udostępnisz jako jeden plik `.sjsim-pack`. [Foldery danych, import i tryb przenośny](docs/RESOURCE_LIBRARY.md).

Teren, lasy, drogi i budynki wokół skoczni 3D pochodzą z map: © współtwórcy [OpenStreetMap](https://www.openstreetmap.org/copyright) (licencja ODbL), [Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) na AWS Open Data oraz otwarte skany laserowe i zdjęcia lotnicze urzędów geodezyjnych. Pełna lista źródeł i licencji: [data/surroundings/SOURCES.md](data/surroundings/SOURCES.md). Mapy pobiera `scripts/fetch-hill-surroundings.py`; gra nie łączy się z siecią.
