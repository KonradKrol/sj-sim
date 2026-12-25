# Sj.Sim i AI przez MCP

1. W **Ustawieniach → Baza danych i narzędzia → Połącz z AI (MCP)…** wybierz **Dodaj do Codexa** albo **Dodaj do Claude Code**. Potrzebny jest zainstalowany klient z poleceniem `codex` lub `claude` dostępnym dla gry. Uruchom klienta ponownie. Dla innych klientów stdio możesz skopiować JSON.
2. Przy kolejnych uruchomieniach gry włącz udostępnianie w tym samym oknie. Otwórz edytor kalendarza albo indywidualną listę startową bez KO. Pozostaw grę otwartą.
3. Poproś asystenta o zmianę. Sprawdź propozycję w grze i wybierz **Zastosuj** lub **Odrzuć**. Po zmianie zaznaczenia poproś o nowy odczyt.

## Przykładowe polecenia

- „Sprawdź daty w otwartym kalendarzu. Pokaż konflikty i nazwy skoczni”.
- „Dla zaznaczonych konkursów zaproponuj sortowanie według źródła kwalifikacji”. Możesz też wybrać domyślną klasyfikację.
- „Na podstawie załączonej tabeli ustaw zaznaczonych od najsłabszego do najlepszego. Jeśli nie jesteś pewien nazwiska, zapytaj”. Załącznik odczytuje klient AI. Bez zaznaczenia zmiana obejmie całą listę.

## Zakres dostępu

Do zamknięcia gry lokalne aplikacje tego użytkownika mają dostęp do odczytu przez MCP. Klient może wysłać dane do swojego dostawcy. Wyłączenie udostępniania zamyka połączenie z grą, wpis klienta zostaje. Po przeniesieniu gry zaktualizuj ścieżkę do programu.

Serwer stdio uruchamia się przez `sj-sim --mcp`. Narzędzia odczytu to `calendar_read`, `calendar_check` oraz `start_list_read`. Do `calendar_sort_preview` i `start_list_preview` podaj `revision` z ostatniego odczytu. Odpowiedź `pending_player_confirmation` oznacza oczekiwanie na gracza. Po zatwierdzeniu ponownie odczytaj dane, aby potwierdzić efekt.
