# Vývoj marketu a katalógu

## Appka od niekoho iného
Autor vyplní formulár „Pridať appku“. `.github/workflows/appka.yml` balík skontroluje (`tools/propose_app.py`) a výsledok
napíše pod formulár. Štítok `schválené` od vlastníka repozitára appku zapíše do vetvy `novy-katalog`, kam denná kontrola
dáva aj nové verzie. Potom ostáva katalóg podpísať a posunúť `main` na túto vetvu, formulár sa tým sám zatvorí. Ikona je
z odkazu vo formulári, inak z balíka, inak sa nakreslí podľa kategórie. Opis je len po anglicky, preklady a výstižnejšiu
ikonu možno doplniť pred podpisom.

## Pridanie alebo zmena appky
1. Upravte `catalog/apps/<id>.json` a pridajte ikonu `catalog/icons/<id>.png` (100 × 100 bodov, šedá). Appke, ktorá má
   vlastnú ikonu, ju nechajte; inak ju nakreslite čiarami hrubými ako v ponuke PocketBooku (`tools/make_app_icons.py`).
   Obrázky z appky sú nepovinné: `catalog/shots/<id>-1.png` až `-9.png`, na výšku a najviac 2000 bodov. Súbory `.mkp`
   k nim vyrobí ďalší krok. Do katalógu patria len appky s licenciou, ktorá dovoľuje šírenie. Do `tested` píšte len
   modely, na ktorých appku niekto naozaj spustil.
2. `cmake -B build && cmake --build build && python tools/build_catalog.py` stiahne balíky, doplní veľkosti a SHA-256
   a skontroluje ich tým istým kódom, aký je v čítačke.
   Polia zostavenia: `to` je priečinok, do ktorého balík patrí, `from` vyberie z balíka len jeden priečinok (s `/` na
   konci) alebo jeden súbor. Balík môže byť zip alebo tar.gz, `kind` je v oboch prípadoch `zip`. Nový druh `kind`
   nepridávajte, staré verzie marketu by odmietli celý katalóg.
   Skupinu v ponuke čítačky určuje kategória: `games` patrí do Hier, `library` a `audio` do Služieb, ostatné do
   Všeobecných. Iná sa dá nastaviť poľom `menu_group` pri appke: `general`, `services` alebo `games`. Do Služieb patria
   appky, ktoré pracujú s online službou alebo serverom.
   Katalóg dostane číslo rok.mesiac.poradie, napríklad 2026.12.7. Poradie sa zvýši po každom podpísanom katalógu.
3. `pwsh tools/sign_catalog.ps1` katalóg podpíše. Súkromný kľúč nepatrí do repozitára ani na GitHub.
4. `catalog.json` a `catalog.json.minisig` patria do vetvy `main` vždy naraz. Čítačky ich berú odtiaľ, katalóg bez
   svojho podpisu odmietnu.

## Vydanie marketu
Značka `vX.Y.Z` spustí `.github/workflows/release.yml`, ktorý k vydaniu priloží `market-pocketbook.zip`. Je to
jeden balík pre všetky čítačky: sú v ňom programy pre oba druhy procesorov a `assets/market.sh` pri štarte vyberie ten
správny. Potom zmeňte verziu a adresu (tú istú v oboch zostaveniach) v `catalog/apps/market.json`, zostavte katalóg a podpíšte ho. Až vtedy sa market v čítačkách ponúkne na
aktualizáciu.

## Vlastné appky bez podpisu
Nové verzie marketu, Brogue a Knihovníčka zverejní robot sám, schválením je vydanie na GitHube.
`.github/workflows/own-updates.yml` beží každú polhodinu a po vydaní marketu, skontroluje balík a podpíše
`own.json` vlastným kľúčom do vetvy `own-updates`. Market od 0.5.5 z neho berie len verziu, novinky, adresu, veľkosť a
SHA-256, a to iba pre tieto tri appky a ich repozitáre (`OWN` v `src/core/catalog.cpp`). Všetko ostatné vrátane nových a
cudzích appiek ide ďalej cez podpísaný katalóg.
- Novinky sú nepovinné: pred vydaním dajte do `main` súbor `catalog/news/<id>.json` s poľom `version` a textami
  podľa jazyka.
- Keď sa v balíku zmenia súbory alebo položky ponuky, treba aj nový podpísaný katalóg.
- Kľúč robota je 32 náhodných bajtov v tajomstve repozitára `ROBOT_KEY`. Vyrobí ho v PowerShelli 7
  `[Convert]::ToBase64String([Security.Cryptography.RandomNumberGenerator]::GetBytes(32)) | gh secret set ROBOT_KEY --repo misko903/pocketbook-market`.
  Verejnú časť vypíše ručné spustenie „Own updates“ s voľbou `public`, patrí do `src/core/robot_key.inc`. Pri podozrení
  na únik urobte to isté znova a vydajte market s novým verejným kľúčom.
- Staršie verzie marketu robota nepoznajú, dostanú nové verzie s ďalším podpísaným katalógom.

## Vývoj
- Testy: `cmake -B build && cmake --build build && ./build/tests`
- Obrazovky na počítači: `tools/simulator/build.sh`
- Zostavenie pre čítačku: `.github/workflows/build.yml`. Pre RK3566 PocketBook SDK nevydal: zostavuje sa bežným
  prekladačom `g++-arm-linux-gnueabihf` podľa `cmake/rk3566.cmake`, hlavičky sú z SDK-B288. Skript
  `tools/build_rk3566.sh` beží v kontajneri s Ubuntu 22.04, aby program nežiadal novší glibc než 2.34.
- Plán: [docs/superpowers/plans/2026-12-24-prva-verzia.md](superpowers/plans/2026-12-24-prva-verzia.md)
