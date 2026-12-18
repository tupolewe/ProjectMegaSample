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

## Osobne okno dla każdego ataku

W węzłach **Register Incoming Attack From Damage Info** i **Register Incoming Attack** ustaw czasy w sekundach. Każdy pin z wartością `-1` korzysta niezależnie z ustawienia komponentu w chwili rejestracji. Jeśli istniejący węzeł nie pokazuje nowych pinów, wybierz **Refresh Node** i skompiluj Blueprint.

| Pin | Znaczenie |
|---|---|
| Delay Override | Czas od rejestracji do trafienia. Domyślnie Hit Delay. |
| Parry Start Delay Override | Najwcześniejszy moment naciśnięcia po rejestracji. Wartość 0 pozwala na natychmiastowe otwarcie, jeżeli trafienie mieści się już w oknie. |
| Perfect Parry Window Override | Długość okna liczonego wstecz od trafienia. Wartość 0 wyłącza idealne parowanie dla tego ciosu. Zwykły blok nadal zależy od CanBeBlocked. |

| Przykład | Delay | Start | Window | Przedział od rejestracji |
|---|---:|---:|---:|---:|
| Ranged przy ustawieniach fabrycznych | -1 | -1 | -1 | 0,32–0,50 s |
| Szybki cios Malee | 0,30 | 0,05 | 0,15 | 0,15–0,30 s |
| Ciężki cios Malee | 0,80 | 0,30 | 0,25 | 0,55–0,80 s |

Powyższe czasy dotyczą węzłów Register, które automatycznie rozstrzygają zgłoszenie po upływie Delay. Dla fizycznych ciosów Malee użyj opisanej poniżej ścieżki z potwierdzeniem.

Każdy atak zachowuje własny termin trafienia i otwarcia okna. Block Startup Time, Parry Cooldown i mnożniki obrażeń pozostają wspólne dla komponentu gracza.

## BP_Enemy_Malee — zapowiedź i potwierdzenie ciosu

Zacznij od jednego ataku. `ANS_MeleeParryWindow` na montażu przeciwnika zapowiada cios graczowi. Istniejący ANS hitboxa nadal wykonuje Sphere Trace. Dopiero jego trafienie rozstrzyga obronę. Sam upływ czasu nie powoduje obrażeń.

### 1. Ustaw montaż przeciwnika

1. Sprawdź w debuggerze, czy AIController przeciwnika ma na Blackboardzie klucz obiektowy **AttackTarget** wskazujący aktora gracza z komponentem Parry. W razie innej nazwy dopasuj **Target Key** w ANS. Cel jest wybierany na początku zamachu.
2. Na nowej ścieżce Notifies w animacji typu **Anim Montage** wybierz **Add Notify State → ANS_MeleeParryWindow**. Dodaj osobny niebieski pasek dla każdego kontaktu. Zacznij w trakcie zamachu, zakończ tuż przed początkiem odpowiedniego hitboxa. Nie nakładaj krawędzi dwóch Branching Points w tej samej chwili.
3. Przykład przy Play Rate = 1. Gdy hitbox trwa od 0,40 do 0,53 s, ustaw zapowiedź od 0,10 do 0,39 s. Zostaw **Confirmation Duration** = 0,25 s. Jeśli trace wykryje kontakt w 0,44 s, przy oknie 0,15 s gracz może nacisnąć blok od 0,29 do 0,44 s i musi trzymać go do kontaktu.
4. Wybierz **Strike Key** zgodny z nazwą wpisaną w hitboxie. Dla jednego ciosu możesz zostawić None po obu stronach. Nowa zapowiedź o tym samym kluczu na tym samym meshu zastępuje poprzednią. Przy nakładających się zamachach użyj osobnych kluczy. Jeśli dwa ciosy korzystają z tego samego ANS hitboxa, możesz dodać w nim zmienną Name z Instance Editable i ustawiać ją na paskach montażu.

| Montaż | Hitbox w projekcie | Proponowany Strike Key |
|---|---|---|
| H2H_PunchCombo0 | ANS_hand_l_maleeHitBox i ANS_hand_r_maleeHitBox | HandL i HandR |
| H2H_Kick01_Montage | ANS_foot_r_maleeHitBox | FootR |
| 1HM_AerialSwing01_2HitCombo_Montage | ANS_hand_r_maleeHitBox_areaAttack | AreaR |
| AS_MaleeHeavyAttack1_Montage | ANS_hand_r_maleeHitBox_areaAttack | AreaR |

### 2. Podłącz Received Notify Tick w dotychczasowym hitboxie

**Pierwszy test bez zmiany innych montaży.** W `ANS_hand_r_maleeHitBox_areaAttack` dodaj bool `UseMeleeParry` z Instance Editable i wartością domyślną False. Skompiluj ANS. W `AS_MaleeHeavyAttack1_Montage` zaznacz istniejący pasek hitboxa i włącz tę opcję. W Received Notify Tick dodaj Branch po wykryciu aktora. False prowadzi do starej obsługi, True do poniższych kroków. W ten sposób AerialSwing nadal korzysta ze starej obsługi mimo wspólnej klasy hitboxa.

1. Zachowaj **Sphere Trace For Objects** oraz sprawdzenie trafionego aktora. Z **Break Hit Result → Hit Actor** pobierz **Get Component by Class → ParryComponent**. Współdzielony hitbox innych typów przeciwników ogranicz do ścieżki BP_Enemy_Malee. Dla celu bez Parry lub jawnie niezmienionego rodzaju ataku zachowaj dotychczasowy TakeDamage.
2. Na komponencie trafionego gracza wywołaj **Get Pending Melee Attack Id**. Do **Attacker Mesh** podłącz **Mesh Comp** z wejścia Received Notify Tick, czyli mesh atakującego. Podaj ten sam Strike Key co w zapowiedzi. Wynik zapisz w zmiennej lokalnej funkcji, jeśli będziesz go używać więcej niż raz. Po potwierdzeniu ponowny odczyt zwróci -1.
3. Dla ID większego od 0 użyj dotychczasowego **Make S_DamageInfo** z obrażeniami CurrentAttack. Włącz **CanBeBlocked** i **CanBeParried** dla zwykłego parowalnego ciosu. W sprawdzanych grafach obie flagi były wyłączone. Każda obrona wymaga zgody zarówno w strukturze, jak i w zapowiedzi.
4. Na tym samym komponencie gracza wywołaj **Confirm Incoming Attack**. Podłącz **Attack Id** z kroku 2, **Damage Info** z **Make Instanced Struct** opakowującego S_DamageInfo oraz **Hit Result** bezpośrednio z **Out Hit** tego samego Sphere Trace. Komponent kopiuje rzeczywisty HitResult do struktury. Jeśli logika obrażeń używa też osobnych pól HitComponent, HitVector i AttackerReference, wypełnij je w Make S_DamageInfo. Jako AttackerReference podaj Get Owner z Mesh Comp.
5. Dla tej ścieżki odłącz bezpośrednie TakeDamage i nie wywołuj Register Incoming Attack. Przy ID = -1 lub wyniku False zakończ próbę bez dodatkowych obrażeń. Połączenie False z TakeDamage pozwoliłoby kolejnemu tickowi ominąć parowanie. Podczas częściowej migracji jawnie rozdziel stare i nowe ataki, np. flagą Instance Editable na hitboxie.
6. True oznacza, że komponent obsłużył kontakt. Efekty krwi, bloku i kontry rozdziel w **On Block Failed**, **On Normal Block** oraz **On Perfect Parry** gracza. Sprawdź, czy obecna obsługa odbicia pocisków nie zakłada, że Source zawsze jest BP_Enemy_Ranged. Dla Malee wybierz reakcję wręcz i ewentualne obrażenia zwrotne poprzez Resolved Damage Info.

Nie zapisuj ID na współdzielonym obiekcie ANS. Dla gracza wykonaj powyższe sprawdzenie przed ewentualną wspólną tablicą HitActors. Komponent sam zużywa ID raz. Dla pozostałych aktorów zachowaj dotychczasowe zabezpieczenie przed powtórnym trafieniem.

### 3. Dostosuj czas i sprawdź wynik

- **Parry Start Delay** liczy się od początku zapowiedzi. **Perfect Parry Window** liczy się wstecz od rzeczywistego kontaktu. Obie wartości są w sekundach gry. Domyślne wartości ANS to 0 i 0,15 s. Wartość -1 pobiera ustawienie gracza przy rejestracji. **Reflect Damage Multiplier** działa tak samo, domyślnie -1.
- **Confirmation Duration** to zapas w sekundach montażu po końcu zapowiedzi. Powinien pokrywać ostatnią klatkę hitboxa, także przy zmianie tempa. Nie dodaje opóźnienia do obrażeń. Podgląd czasu przewiduje koniec niebieskiego paska. Po nim może pokazywać 0, gdy trwa jeszcze oczekiwanie na rzeczywisty kontakt.
- Przy chybieniu, zatrzymaniu lub przerwaniu odtwarzania zgłoszenie wygasa bez wyniku. Dla dodatkowego anulowania użyj Cancel Incoming Attack z zapamiętanym ID. System zakłada montaż odtwarzany do przodu bez pauz.
- Włącz **Draw Debug** na ANS. W Output Log wyszukaj `Melee parry`. Zielony punkt oznacza potwierdzony kontakt. Sprawdź w PIE brak bloku, wczesny blok, późne parowanie i unik. Na końcu przerwij zamach przez Hit React i powtórz atak z dwoma AI. Chybienie i przerwanie przed kontaktem mają dać zero wyników, trafienie dokładnie jeden.

## Strojenie

Przy ustawieniach domyślnych trafienie jest rozstrzygane 0,50 s po zgłoszeniu. Początek okna to późniejszy z dwóch momentów, czyli max(0,20 s, 0,50 s − 0,18 s) = 0,32 s. Wciśnij w przedziale 0,32–0,50 s i trzymaj do chwili rozstrzygnięcia. Wcześniejsze przytrzymanie daje zwykły blok. Jeśli Parry Start Delay przekracza czas do trafienia, okna idealnego nie będzie.

Jedno naciśnięcie daje najwyżej jedno odbicie. Przy równych terminach decyduje kolejność rejestracji. Kolejne blokowalne trafienia podczas tego przytrzymania dają zwykły blok. Po odbiciu puść przycisk i naciśnij ponownie po Parry Cooldown (0,15 s). Naciśnięcie w trakcie cooldownu pozwala tylko na zwykły blok. Zwykły blok wymaga 0,03 s przygotowania, chyba że przy tym przytrzymaniu już wykonano odbicie.

`Is Parry Window Open` sprawdza okno czasowe danego ID. `Get Parry Remaining Time` mierzy czas do przewidywanego kontaktu. `Evaluate Block` zwraca podgląd dla jednego zgłoszenia przy założeniu utrzymania stanu przycisku. Nie rezerwuje naciśnięcia i nie uwzględnia zużycia go przez inne oczekujące zgłoszenie. Dla zapowiedzi Malee podgląd zna tylko flagi ANS. Ostateczny wynik uwzględnia również flagi S_DamageInfo z hitboxa i przychodzi przez zdarzenie.

Test w Session Frontend → Automation nosi nazwę `ProjectMegaSample.Combat.Parry`.
