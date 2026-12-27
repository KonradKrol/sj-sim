# Jak połączyć Sj.Sim z asystentem AI

MCP pozwala asystentowi odczytać dane z otwartej gry i zaproponować zmiany. Piszesz w swojej aplikacji, a w Sj.Simie sprawdzasz, co się zmieni, i wybierasz **Zastosuj** lub **Odrzuć**.

1. W Sj.Simie otwórz **Ustawienia → Baza danych i narzędzia → Połączenia z aplikacjami**.
2. Przy pierwszym połączeniu wybierz zainstalowaną aplikację, np. Claude Desktop lub Codex. Uruchom ją ponownie. W ChatGPT wybierz tryb Codex. Dla Claude Code i Gemini CLI potrzebne jest odpowiednie polecenie dostępne na komputerze. W sekcji **Inne aplikacje** możesz skopiować konfigurację JSON dla klientów obsługujących lokalne serwery MCP przez stdio.
3. Włącz **Udostępnij dane do zamknięcia gry**. Otwórz sezon lub odpowiedni edytor i przejdź do czatu. Przy kolejnym uruchomieniu gry wystarczy ponownie włączyć udostępnianie.

**Prywatność.** Gdy udostępnianie jest włączone, lokalne aplikacje na Twoim koncie mogą odczytać dane gry bez osobnej zgody na każdy odczyt. Asystent może przesłać je dostawcy usługi. Wyłączenie dostępu nie usuwa konfiguracji aplikacji.

## Co możesz zlecić

- **Kalendarz** — „Dodaj kwalifikacje i konkurs w Kuopio przed Planicą. Jeśli są dwa weekendy w Planicy, zapytaj mnie, który wybrać. Sprawdź daty i powiązania”.
- **Klasyfikacje** — „Przenieś Puchar Globu na pierwsze miejsce i ustaw żółty plastron lidera”.
- **Lista startowa** — „Ustaw zaznaczonych od ostatniego do pierwszego według załączonej tabeli. Dopytaj o niejednoznaczne nazwiska”. Załącznik odczytuje asystent. Otwórz listę indywidualną bez KO. Bez zaznaczenia zmiana obejmie całą listę.
- **Grupy KO** — „Rozdziel rodaków między grupy, zachowując skład uczestników i liczebność grup”.
- **Statystyki** — „Porównaj wyniki tych dwóch skoczków na dużych skoczniach w tym sezonie. Pomiń treningi”.
- **Forma** — „Zaplanuj stopniowy wzrost formy za 18 dni, a na 6 stycznia szczyt formy”.

Planowanie wymaga dat i automatycznej formy. Dni liczą się od następnego wydarzenia. Gra stosuje zmianę w wybranym dniu, także gdy między konkursami jest przerwa. Dla jednego skoczka możesz ustalić jedną zmianę dziennie, zastąpić ją lub usunąć. Do wyboru masz stopniowy lub gwałtowny wzrost i spadek, kryzys, szczyt oraz konkretną wartość. Potem forma dalej zmienia się automatycznie.

## Konfiguracja ręczna

Serwer uruchamia się poleceniem `sj-sim --mcp`. Po przeniesieniu gry zaktualizuj ścieżkę w kliencie.

- Odczyt i analiza — `calendar_read`, `calendar_check`, `start_list_read`, `ko_read`, `season_read`, `athlete_compare`.
- Propozycje zmian — `edit_calendar`, `calendar_sort_preview`, `start_list_preview`, `ko_preview`, `form_plan_preview`. Użyj `revision` z bieżącego odczytu. Po odpowiedzi `pending_player_confirmation` poczekaj na decyzję gracza i odczytaj dane ponownie.
