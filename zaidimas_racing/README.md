```
 ____      _    ____ ___ _   _  ____     ____    _    __  __ _____ 
|  _ \    / \  / ___|_ _| \ | |/ ___|   / ___|  / \  |  \/  | ____|
| |_) |  / _ \| |    | ||  \| | |  _   | |  _  / _ \ | |\/| |  _|  
|  _ <  / ___ \ |___ | || |\  | |_| |  | |_| |/ ___ \| |  | | |___ 
|_| \_\/_/   \_\____|___|_| \_|\____|   \____/_/   \_\_|  |_|_____|

  :: VGTU Procedural Programming | C++ & SFML 2.6.2 ::
```

Konsolinis ir grafinis lenktynių žaidimas, sukurtas C++ kalba kaip VGTU 1 kurso procedūrinio programavimo namų darbas.

## Funkcionalumas

- **Konsolinis (`RaceGame`)** – klasikinis važiavimas eismo juostomis terminale, kliūčių vengimas ir taškų rinkimas.
- **Grafinis (`SFMLGame`)** – vizualinė versija su skirtingais automobilių (`car1`–`car5`) ir kliūčių (`obs1`–`obs7`) spriteais, monetomis, šriftais (`ChildHood.ttf`, `tuffy.ttf`) bei garso efektais (`engine.wav`, `boost.wav`, `coin.wav`, `fuel.wav`, `hit.wav`).
- **Sudėtingumo didėjimas** – kylant taškams greitėja judėjimas ir dažniau generuojamos kliūtys.
- **Rezultatų išsaugojimas** – aukščiausias pasiektas rezultatas automatiškai įrašomas į `highscore.txt`.
- **Apsauga po susidūrimo** – praradus gyvybę įjungiamas trumpas neliečiamumo laikas.

## Valdymas

- `A` / `<-` – judėti į kairę
- `D` / `->` – judėti į dešinę
- `P` – pauzė
- `ENTER` – pradėti arba kartoti žaidimą
- `ESC` – išeiti

## Projekto struktūra

```
├── SFML-2.6.2/                 # SFML biblioteka
├── zaidimas_racing/
│   ├── assets/                 # Tekstūros (.png), garsai (.wav) ir šriftai (.ttf)
│   ├── RaceGame.h / .cpp       # Konsolinės versijos logika
│   ├── SFMLGame.h / .cpp       # Grafinės SFML versijos logika
│   ├── zaidimas_racing.cpp     # Pagrindinis failas (main)
│   ├── highscore.txt           # Išsaugotas geriausias rezultatas
│   └── zaidimas_racing.vcxproj # Visual Studio projekto konfigūracija
├── .gitattributes
├── .gitignore
└── SFML.zip
```
