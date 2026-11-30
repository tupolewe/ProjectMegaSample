# Dash Component

Dodaj `Dash Component` do Blueprinta gracza dziedziczacego po ACharacter.
Wywolaj `Try Start Dash` po sprawdzeniu staminy. Dopiero gdy zwroci true,
odejmij koszt staminy. Nie uruchamiaj juz Launch Character ani timeline
zmieniajacego Ground Friction. Przywroc normalne domyslne tarcie postaci.

Direction jest wektorem w przestrzeni swiata. Dla sterowania wzgledem kamery
uzyj kierunkow Forward/Right z yaw kamery i wartosci wejscia ruchu.
Zerowy wektor oznacza ostatni kierunek inputu, a przy jego braku przod postaci.
Komponent normalizuje kierunek XY i zapamietuje go na czas dasha.

Domyslnie: 600 cm w 0.25 s, cooldown 0.5 s liczony od zakonczenia.
`Allow Air Dash` domyslnie wylaczone. Po zejsciu z krawedzi juz trwajacy dash
kontynuuje ruch poziomy, a grawitacja pozostaje aktywna. Komponent nie zamraza Z.

`On Dash Started` sluzy do animacji, dzwieku i efektow.
`On Dash Ended` zwraca Completed, Blocked albo Cancelled.
`Cancel Dash` sluzy np. do przerwania przy ogluszeniu. Zniszczenie komponentu
usuwa jego zrodlo ruchu, bez wywolywania eventow rozgrywki podczas EndPlay.

Ruch realizuje FRootMotionSource_ConstantForce w trybie Override przez
CharacterMovement: pozioma predkosc = dystans / czas. Nie wymaga GAS ani
animacji root motion. Aktywna animacja root motion albo inne zrodlo ruchu
root motion blokuje rozpoczecie, zeby uniknac konfliktu (np. z Traversal).
Na koncu predkosc pozioma jest ograniczana do GetMaxSpeed; przy trafieniu
w sciane jest zerowana. Predkosc pionowa jest zachowywana.

Wolna plaska przestrzen daje przewidywalny dystans. Kolizje moga go skrocic;
schody, zbocza i poruszajace sie podloze wymagaja sprawdzenia na mapie gry.
`Stop On Wall` anuluje dash po blokujacym trafieniu w nieprzechodnia powierzchnie
przed graczem. Podloga nie jest traktowana jak sciana. Przy wylaczeniu tej opcji
CharacterMovement moze przesuwac postac wzdluz przeszkody.

Dash i cooldown korzystaja z czasu gry, wiec zwalniaja z time dilation.
Blueprinty postaci powinny powstrzymac uruchamianie konfliktujacych akcji
(np. vault, LaunchCharacter, animacja root motion) podczas Is Dashing.
Komponent nie zapewnia predykcji sieciowej ani RPC; dla multiplayer wymaga
integracji z systemem ruchu/ability gracza. Stamina, niewrazliwosc i slow motion
pozostaja po stronie Blueprinta.
