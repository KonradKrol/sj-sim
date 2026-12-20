# Sj.Sim

Sj.Sim to symulator skoków narciarskich. Rozgrywaj szybkie konkursy albo prowadź cały sezon z własnym kalendarzem, kwalifikacjami i klasyfikacjami.

[**Pobierz Sj.Sim**](https://github.com/KonradKrol/sj-sim/releases/latest) · [Co nowego w 2.6.0](docs/releases/2.6.0.md) · [Discord](https://discord.gg/PsumKAqDBt)

![Skok w Lillehammer w widoku 3D](docs/images/readme-flight.jpg)

## Konkurs w 3D

Przed startem wybierz „W 3D” albo „W tabelach”. W obu trybach ten sam silnik liczy odległości i punkty na podstawie umiejętności, formy, wiatru, belki i lądowania. W 3D możesz śledzić skoki z różnych kamer, oglądać powtórki, wejść na trybuny jako kibic albo oceniać skoki z kabiny sędziowskiej.

Zapowiedź pokazuje warunki, klasyfikację i listę startową. Między seriami obejrzysz wyniki i największe awanse. Po ostatnim skoku najpierw zobaczysz podsumowanie, a potem ceremonię na podium. Tempo i pokazywane plansze zmienisz przyciskiem „Dostosuj” w każdej części relacji.

![Zapowiedź telewizyjna przed konkursem](docs/images/readme-tv.jpg)

![Ceremonia na podium w Zakopanem](docs/images/readme-podium.jpg)

## Sezony i własne zasoby

- Rozgrywaj konkursy indywidualne, drużynowe i KO. Ustalaj kolejność startową, zasady serii oraz sposób naliczania punktów.
- Ułóż kalendarz z treningami, seriami próbnymi i kwalifikacjami. Przy włączonych datach możesz korzystać z automatycznej formy skoczków. Konkurs można zapisać po serii i dokończyć później.
- Edytuj skoczków, skocznie, zasady i punktacje. Ustaw styl lotu i strój skoczka z podglądem 3D. Zasoby możesz spakować do pliku `.sjsim-pack` i udostępnić innym graczom.
- Zacznij od przykładowego sezonu lub stwórz własny. Interfejs jest dostępny po polsku, angielsku i czesku, w jasnym i ciemnym wariancie.

![Przegląd sezonu z kolejnymi zawodami i klasyfikacją](docs/images/readme-season.png)

![Edycja stylu lotu i stroju zawodnika z podglądem 3D](docs/images/readme-athlete.png)

## Instalacja

| System | Pakiet |
| --- | --- |
| Windows 10/11, 64-bit | Instalator `Setup.exe` lub przenośne archiwum ZIP |
| Linux, x86-64 | AppImage. Nadaj plikowi prawo uruchamiania. |
| macOS 12 lub nowszy | Eksperymentalny pakiet DMG dla Apple Silicon i Intela |

Paczki i zapisy są domyślnie w folderze **Dokumenty/SjSimData**. [Instalacja i aktualizacje](docs/DISTRIBUTION.md) · [Import, eksport i foldery danych](docs/RESOURCE_LIBRARY.md).

## Rozwój

Projekt korzysta z C++17, Qt 6 i QML. Do budowania używa qmake. Parametry i wyniki symulacji można badać w laboratorium oraz w CLI. [Konfiguracja na Windowsie](docs/WINDOWS_SETUP.MD) · [Laboratorium balansu](docs/BALANCE_LAB.md) · [Playground i CLI](docs/PLAYGROUND_V2.md) · [Weryfikacja pakietów](docs/development/DEPLOY.md).

Teren, lasy, drogi i budynki wokół skoczni 3D korzystają z danych OpenStreetMap (© OpenStreetMap contributors, ODbL), Terrain Tiles na AWS Open Data oraz otwartych skanów laserowych i zdjęć lotniczych. Zasoby pobiera skrypt `scripts/fetch-hill-surroundings.py`. Gra odczytuje gotowe dane lokalnie. [Źródła i licencje](data/surroundings/SOURCES.md).
