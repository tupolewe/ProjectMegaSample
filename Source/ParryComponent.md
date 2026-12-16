# Rytmiczny blok w UParryComponent

Komponent rozstrzyga zgłoszone trafienia w czasie gry. Pauza zatrzymuje zegar, a spowolnienie gry wydłuża okno w czasie rzeczywistym. Tick działa tylko wtedy, gdy kolejka zawiera zgłoszenia. Komponent jest lokalny i nie replikuje stanu.

## Podłączenie w Blueprintach

1. Dodaj **Parry Component** do `BP_MainCharacter`. Zdarzenia wyniku podepnij raz w grafie postaci.
2. W `BP_Katana` pobierz komponent z właściciela. Po sprawdzeniu wyposażenia wywołaj `Start Block` z `IA_Aim → Started`. Wywołaj `Stop Block` z `Completed`, `Canceled` i przy zmianie wyposażenia, także gdy kontrola wyposażenia już zwraca false. Animację bloku możesz odtwarzać jak dotychczas.
3. W `BP_Enemy_Ranged → AttackSequence` zachowaj istniejący `Make S_DamageInfo`. Podłącz strukturę do `Make Instanced Struct`, a wynik do pinu Damage Info w `Register Incoming Attack From Damage Info` na komponencie gracza. Ustaw Source = Self, Delay Override = -1 dla domyślnego Hit Delay. Wykonaj tę operację raz dla potwierdzonego trafienia gracza, zastępując natychmiastowe wywołanie TakeDamage. Pozostaw poprzednią ścieżkę dla aktorów bez komponentu.
4. Komponent czyta Amount, CanBeBlocked i CanBeParried z kopii struktury. Zwraca ID lub -1, jeśli rejestracja się nie udała. Każde zgłoszenie ma własną kopię. Odpada mapa w Blueprincie.
5. Na zdarzeniach użyj `Break Parry Resolution`. Jeżeli istniejący węzeł nie pokazuje nowych pinów, użyj Refresh Node. `Damage Info` zawiera oryginał. `Resolved Damage Info` zawiera kopię z przeliczoną kwotą i obiema flagami obrony ustawionymi na false. Pozostałe pola, w tym HitResult, nadal opisują pierwotny kontakt. Podłącz `Resolved Damage Info` do `Get Instanced Struct Value`. Połącz wyjście Value z pinem typu S_DamageInfo, aby ustalić typ. Tylko na ścieżce powodzenia przekaż tę strukturę do odpowiedniego odbiorcy przez `TakeDamage`. Nie mnoż ponownie Amount. Przy odbiciu w razie potrzeby uaktualnij dane kontaktu dla nowego celu.

Stary węzeł `Register Incoming Attack` nadal przyjmuje liczby i flagi. Dla niego obie struktury w wyniku są puste i obowiązują kwoty z poniższej tabeli. Komponent nie wywołuje TakeDamage samodzielnie.

| Zdarzenie | Obsługa |
|---|---|
| On Perfect Parry | Incoming Amount = 0. Po Is Valid na Source użyj Reflected Amount w obsłudze kontry. Wyłącz możliwość kolejnego odbicia tego samego wyniku. |
| On Normal Block | Użyj Incoming Amount po redukcji. |
| On Block Failed | Użyj Incoming Amount bez redukcji. |

Przy unieważnieniu kontaktu wywołaj `Cancel Incoming Attack(ID)`. Zgłoszenie jest traktowane jako potwierdzone. Komponent nie sprawdza ponownie położenia aktorów. Przy odrodzeniu wywołaj `Reset Parry`. Samo puszczenie bloku pozostawia zgłoszenia w kolejce.

## Strojenie

Przy ustawieniach domyślnych trafienie jest rozstrzygane 0,50 s po zgłoszeniu. Początek okna to późniejszy z dwóch momentów, czyli max(0,20 s, 0,50 s − 0,18 s) = 0,32 s. Wciśnij w przedziale 0,32–0,50 s i trzymaj do chwili rozstrzygnięcia. Wcześniejsze przytrzymanie daje zwykły blok. Jeśli Parry Start Delay przekracza czas do trafienia, okna idealnego nie będzie.

Jedno naciśnięcie daje najwyżej jedno odbicie. Przy równych terminach decyduje kolejność rejestracji. Kolejne blokowalne trafienia podczas tego przytrzymania dają zwykły blok. Po odbiciu puść przycisk i naciśnij ponownie po Parry Cooldown (0,15 s). Naciśnięcie w trakcie cooldownu pozwala tylko na zwykły blok. Zwykły blok wymaga 0,03 s przygotowania, chyba że przy tym przytrzymaniu już wykonano odbicie.

`Is Parry Window Open` sprawdza okno czasowe danego ID. `Get Parry Remaining Time` mierzy czas do jego zamknięcia. `Evaluate Block` zwraca podgląd dla jednego zgłoszenia przy założeniu utrzymania stanu przycisku. Nie rezerwuje naciśnięcia i nie uwzględnia zużycia go przez inne oczekujące zgłoszenie. Ostateczny wynik przychodzi przez zdarzenie.

Test w Session Frontend → Automation nosi nazwę `ProjectMegaSample.Combat.Parry`.
