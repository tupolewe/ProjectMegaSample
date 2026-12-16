# Combo z osobnych montaży

## Podłączenie w Blueprintach

1. W `BP_MainCharacter` dodaj jeden `Combo Component`. Domyślnie używa `Character.Mesh`. Jeżeli animacje odtwarzasz na oddzielnych rękach FPS, przypisz ten komponent do `Mesh Override` przed pierwszym wywołaniem. Mesh musi należeć do tej samej postaci.
2. W `Attack Montages` umieść kolejno `A_FP_Slash_RL_v2_Montage`, `A_FP_Combo02_LR_Montage` i `A_FP_Combo03_RL_Up_Montage`. Użyj tego samego slotu w AnimGraph, bez pętli, z włączonym Auto Blend Out.
3. W `BP_Katana` pobierz z właściciela `Get Component by Class (ComboComponent)`. Zostaw `IA_Fire → Started` oraz warunki wyposażenia i staminy. Po nich wywołuj `Request Combo Attack` z dotychczasowym mnożnikiem Play Rate. Każde naciśnięcie musi dotrzeć do komponentu, także podczas animacji. Odłącz poprzedni łańcuch Play Montage.
4. Wynik true oznacza przyjęcie polecenia, również do bufora. Koszt pojedynczego kroku rozliczaj przy `On Combo Step Started` (indeksy 0, 1, 2). Podłącz zdarzenie raz. Przy utracie możliwości kontynuowania, np. przy zmianie wyposażenia, wywołaj `Cancel Combo`. Komponent sam nie sprawdza staminy.
5. `On Combo Finished` zgłasza koniec całej serii. Flaga Interrupted oznacza przerwanie lub anulowanie. Brak kolejnego kliknięcia pozwala dokończyć animację. Po zakończeniu Combo Index wynosi -1.

## Kalibracja

W edytorze **Anim Montage** na dwóch ścieżkach Notifies wybierz **Add Notify State**. Dodaj po jednym `ANS_ComboInputBuffer` i `ANS_ComboWindow` na krok z kontynuacją. Na ostatnim pomiń oba. Są to natywne Branching Points. Nie umieszczaj dwóch granic w tej samej chwili, ponieważ silnik może pominąć jeden znacznik.

| Montaż | Długość | Input Buffer | Combo Window |
|---|---:|---:|---:|
| Slash RL v2 | 0,70 s | 0,10–0,32 s | 0,30–0,50 s |
| Combo02 LR | 0,45 s | 0,06–0,20 s | 0,18–0,32 s |
| Combo03 RL Up | 0,65 s | brak | brak |

To wartości startowe do oceny w FPS przy Blend In i Blend Out około 0,06 s. Okno przejścia powinno kończyć się przed automatycznym wygaszaniem montażu. Czasy ustawiasz na osi animacji. Zmiana Play Rate automatycznie zmienia czas oczekiwania w grze.

Niebieski bufor zapamiętuje jedno naciśnięcie do otwarcia zielonego okna. Zielone okno ma pierwszeństwo, więc krótkie nałożenie przedziałów eliminuje przerwę w obsłudze wejścia. Przesuń początek zielonego okna do pierwszej pozy pasującej do początku kolejnego ruchu. Jeśli przejście jest gwałtowne tylko przy późnym kliknięciu, przesuń koniec okna wcześniej.

## Okno kontaktu w combo

1. Na ścieżce Notifies każdego aktywnego montażu dodaj **Add Notify State → ANS_ComboHitWindow** (pomarańczowy). Umieść je w czasie właściwego ruchu, zwykle przed najwcześniejszym przejściem do następnego kroku. Unikaj identycznych czasów granic z innymi Branching Points. Używaj jednego aktywnego okna kontaktu naraz.
2. Włącz **Draw Debug** na czas testu w PIE. Pomarańczowy oznacza bieżący odcinek, turkusowy ruch od poprzedniej pozy, zielony zaakceptowany kontakt. Domyślne **Attachment Socket** to `KatanaSocket` na meshu odtwarzającym combo. Komponent szuka widocznego Skeletal Mesh Component bezpośrednio przypiętego do tego socketu. Nie wymaga symulacji fizyki ani zdarzeń Hit.
3. **Use Mesh Bounds** przybliża odcinek za pomocą najdłuższej osi lokalnego pudełka ograniczającego mesh. Aby skorygować przesunięcie, wyłącz opcję i wpisz **Start Local** i **End Local** w lokalnych współrzędnych przypiętego komponentu. **Radius** jest w centymetrach świata. Testowane są obiekty typu Pawn z włączonymi zapytaniami kolizji. **Check Visibility** odrzuca kontakt, jeżeli coś blokuje Visibility od pozycji postaci do punktu kontaktu.
4. W `BP_MainCharacter` zaznacz komponent `Combo` i dodaj zdarzenie **On Combo Hit**. Zastosuj filtr przeciwników (np. Cast To BP_Enemy_Base) i użyj istniejącego `BPI_Damagable → TakeDamage (Message)`. Przy tworzeniu `S_DamageInfo` przekaż `Hit` do HitResult, `Break Hit Result → Hit Component` do HitComponent i `Hit Direction` do HitVector. Amount wylicz z danych bieżącego przedmiotu i mnożnika Damage Multiplier. Step Index zaczyna się od zera.
5. Zdarzenie jest emitowane najwyżej raz na aktora w każdym oknie. Dwa osobne okna mogą zgłosić tę samą postać dwukrotnie. Unikaj równoległego naliczania obrażeń z poprzednich notify i trace'ów. Przy zmianie wyposażenia wywołaj Cancel Combo.

## Test

W Session Frontend → Automation uruchom `ProjectMegaSample.Animation.Combo`. Test korzysta z tymczasowych kopii montaży i syntetycznych okien. Weryfikuje obsługę wejścia, zmianę tempa, przerwania i restart. Ostateczne pozy i blending oceń w PIE.
