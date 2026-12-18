# Combo z osobnych montaży

## Podłączenie w Blueprintach

1. W `BP_MainCharacter` dodaj jeden `Combo Component`. Domyślnie używa `Character.Mesh`. Jeżeli animacje odtwarzasz na oddzielnych rękach FPS, przypisz ten komponent do `Mesh Override` przed pierwszym wywołaniem. Mesh musi należeć do tej samej postaci.
2. W `Attack Montages` umieść kolejno `A_FP_Slash_RL_v2_Montage`, `A_FP_Combo02_LR_Montage` i `A_FP_Combo03_RL_Up_Montage`. Użyj tego samego slotu w AnimGraph, bez pętli, z włączonym Auto Blend Out.
3. W `BP_Katana` pobierz z właściciela `Get Component by Class (ComboComponent)`. Zachowaj warunki wyposażenia i staminy. Przy samym szybkim combo wywołuj `Request Combo Attack` z `IA_Fire → Started`. Przy wspólnym wejściu dla obu rodzajów ataków użyj poniższego rozróżnienia kliknięcia i przytrzymania.
4. Wynik true oznacza przyjęcie polecenia, również do bufora. Koszt pojedynczego kroku rozliczaj przy `On Combo Step Started` (indeksy 0, 1, 2). Podłącz zdarzenie raz. Przy utracie możliwości kontynuowania, np. przy zmianie wyposażenia, wywołaj `Cancel Combo`. Komponent sam nie sprawdza staminy.
5. `On Combo Finished` zgłasza koniec całej serii. Flaga Interrupted oznacza przerwanie lub anulowanie. Brak kolejnego kliknięcia pozwala dokończyć animację. Po zakończeniu Combo Index wynosi -1.

## Heavy Attack na tym samym IA_Fire

W komponencie `Combo` na `BP_MainCharacter` ustaw **Heavy Attack Montage** na `/Game/Characters/Mannequins/Animations/FP_Trials/HeavyAttack/AM_FP_Heavy`. Zostaw tabelę Attack Montages dla szybkiego combo. Na ścieżce Notifies dodaj **ANS_ComboHitWindow** w całości wewnątrz sekcji **Release**, po jej początku i przed wygaszaniem montażu. Wartość Damage Multiplier ustaw na tym oknie. Montaż uruchamiaj przez komponent. Wyłącz wcześniejsze ręczne Play Montage i Jump to Section dla tej akcji.

W `BP_Katana` dodaj bool `PendingTap` (domyślnie false) i float `HeavyAttackThreshold` (na początek 0,18 s). Użyj istniejącego IA_Fire bez zmiany jego triggerów.

| IA_Fire | Logika |
|---|---|
| Started | Wyzeruj PendingTap. Po kontroli wyposażenia i staminy zignoruj wejście podczas Is Heavy Attacking. Gdy trwa szybkie combo, zgłoś Request Combo Attack od razu i zakończ tę gałąź. W stanie spoczynku ustaw PendingTap na true. |
| Triggered | Gdy PendingTap jest true i Elapsed Seconds osiągnie próg, wyzeruj PendingTap i po ponownej kontroli warunków wywołaj Start Heavy Attack jeden raz. |
| Completed | Jeżeli Is Charging Heavy, wywołaj Release Heavy Attack. W przeciwnym razie tylko przy PendingTap i spełnionych warunkach wywołaj Request Combo Attack. Wyzeruj PendingTap. |
| Canceled | Wyzeruj PendingTap. Jeśli Is Charging Heavy, wywołaj Cancel Combo. |

Przy zmianie wyposażenia wyzeruj PendingTap i wywołaj Cancel Combo. Gdy inna akcja przerywa montaż, komponent czyści stan. Wczesne puszczenie kończy Start i omija Hold. Puszczenie w Hold przenosi animację natychmiast do Release. Powtórne Release Heavy Attack zwraca false.

**Is Attacking** obejmuje oba typy. **Is Heavy Attacking** trwa do zakończenia lub przerwania Heavy. **Is Charging Heavy** gaśnie już w chwili przyjęcia puszczenia przycisku. Heavy ma własne zdarzenia **On Heavy Attack Started** i **On Heavy Attack Finished**. Szybkie combo zachowuje dotychczasowe zdarzenia. Wspólny **On Combo Hit** przekazuje **Step Index = -1** dla Heavy. Sprawdź ten przypadek przed użyciem indeksu do odczytu tablicy szybkich ataków.

## Kalibracja

W edytorze **Anim Montage** na dwóch ścieżkach Notifies wybierz **Add Notify State**. Dodaj po jednym `ANS_ComboInputBuffer` i `ANS_ComboWindow` na krok z kontynuacją. Na ostatnim pomiń oba. Są to natywne Branching Points. Nie umieszczaj dwóch granic w tej samej chwili, ponieważ silnik może pominąć jeden znacznik.

| Montaż | Długość | Input Buffer | Combo Window |
|---|---:|---:|---:|
| Slash RL v2 | 0,70 s | 0,10–0,32 s | 0,30–0,50 s |
| Combo02 LR | 0,45 s | 0,06–0,20 s | 0,18–0,32 s |
| Combo03 RL Up | 0,65 s | brak | brak |

To wartości startowe do oceny w FPS przy Blend In i Blend Out około 0,06 s. Okno przejścia powinno kończyć się przed automatycznym wygaszaniem montażu. Czasy ustawiasz na osi animacji. Zmiana Play Rate automatycznie zmienia czas oczekiwania w grze.

Niebieski bufor zapamiętuje jedno naciśnięcie do otwarcia zielonego okna. Zielone okno ma pierwszeństwo, więc krótkie nałożenie przedziałów eliminuje przerwę w obsłudze wejścia. Przesuń początek zielonego okna do pierwszej pozy pasującej do początku kolejnego ruchu. Jeśli przejście jest gwałtowne tylko przy późnym kliknięciu, przesuń koniec okna wcześniej.

## Początek silnego cięcia

W `BP_MainCharacter` zaznacz komponent `Combo` i w **Details → Events** dodaj **On Heavy Swing Started**. Zdarzenie uruchamia się raz przy wejściu montażu w sekcję `Release`. Możesz tu podłączyć dźwięk zamachu, smugę ostrza lub ruch gracza.

**On Heavy Attack Started** oznacza początek podnoszenia broni. Jeśli gracz puści przycisk podczas `Start`, zamach nastąpi po dokończeniu tej sekcji. Z pętli `Hold` przejście jest natychmiastowe. Anulowanie przed cięciem nie wywołuje zdarzenia. Do potwierdzenia trafienia nadal służy **On Combo Hit**.

## Okno kontaktu w combo

1. Na ścieżce Notifies każdego aktywnego montażu dodaj **Add Notify State → ANS_ComboHitWindow** (pomarańczowy). Umieść je w czasie właściwego ruchu, zwykle przed najwcześniejszym przejściem do następnego kroku. Unikaj identycznych czasów granic z innymi Branching Points. Używaj jednego aktywnego okna kontaktu naraz.
2. Włącz **Draw Debug** na czas testu w PIE. Pomarańczowy oznacza bieżący odcinek, turkusowy ruch od poprzedniej pozy, zielony zaakceptowany kontakt. Domyślne **Attachment Socket** to `KatanaSocket` na meshu odtwarzającym combo. Komponent szuka widocznego Skeletal Mesh Component bezpośrednio przypiętego do tego socketu. Nie wymaga symulacji fizyki ani zdarzeń Hit.
3. **Use Mesh Bounds** przybliża odcinek za pomocą najdłuższej osi lokalnego pudełka ograniczającego mesh. Aby skorygować przesunięcie, wyłącz opcję i wpisz **Start Local** i **End Local** w lokalnych współrzędnych przypiętego komponentu. **Radius** jest w centymetrach świata. Testowane są obiekty typu Pawn z włączonymi zapytaniami kolizji. **Check Visibility** odrzuca kontakt, jeżeli coś blokuje Visibility od pozycji postaci do punktu kontaktu.
4. W `BP_MainCharacter` zaznacz komponent `Combo` i dodaj zdarzenie **On Combo Hit**. Zastosuj filtr przeciwników (np. Cast To BP_Enemy_Base) i użyj istniejącego `BPI_Damagable → TakeDamage (Message)`. Przy tworzeniu `S_DamageInfo` przekaż `Hit` do HitResult, `Break Hit Result → Hit Component` do HitComponent i `Hit Direction` do HitVector. Amount wylicz z danych bieżącego przedmiotu i mnożnika Damage Multiplier. Step Index zaczyna się od zera.
5. Zdarzenie jest emitowane najwyżej raz na aktora w każdym oknie. Dwa osobne okna mogą zgłosić tę samą postać dwukrotnie. Unikaj równoległego naliczania obrażeń z poprzednich notify i trace'ów. Przy zmianie wyposażenia wywołaj Cancel Combo.

### Zasięg katany

Zaznacz **ANS_ComboHitWindow** w montażu i ustaw **Details → Contact → Extra Reach**. Wartość 0 zachowuje obecny zasięg. Wpisz np. 20 cm, żeby wydłużyć odcinek trafienia o 20 cm od strony czubka, niezależnie od skali broni. Model i promień trafienia pozostają bez zmian. Każde okno szybkiego combo oraz okno Release w `AM_FP_Heavy` ma własną wartość.

Przy **Use Mesh Bounds** zostaw włączone **Tip at Bounds Min** w zaawansowanych ustawieniach dla obecnej katany. Dla broni skierowanej w dodatnią stronę najdłuższej osi wyłącz tę opcję. Przy ręcznych punktach ustaw **Start Local** przy dłoni, a **End Local** na czubku. Włącz **Draw Debug** i sprawdź w PIE, gdzie kończy się pomarańczowy odcinek.

## Test

W Session Frontend → Automation uruchom `ProjectMegaSample.Animation.Combo`. Test korzysta z tymczasowych kopii montaży i syntetycznych okien. Weryfikuje obsługę wejścia, zmianę tempa, przerwania i restart. Ostateczne pozy i blending oceń w PIE.
