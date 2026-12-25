# Vývoj marketu a katalógu

## Pridanie alebo zmena appky
1. Upravte `catalog/apps/<id>.json` a pridajte ikonu `catalog/icons/<id>.png` (100 × 100 bodov, šedá). Appke, ktorá má
   vlastnú ikonu, ju nechajte; inak ju nakreslite čiarami hrubými ako v ponuke PocketBooku (`tools/make_app_icons.py`).
   Obrázky z appky sú nepovinné: `catalog/shots/<id>-1.png` až `-9.png`, na výšku a najviac 2000 bodov. Súbory `.mkp`
   k nim vyrobí ďalší krok. Do katalógu patria len appky s licenciou, ktorá dovoľuje šírenie. Do `tested` píšte len
   modely, na ktorých appku niekto naozaj spustil.
2. `cmake -B build && cmake --build build && python tools/build_catalog.py` stiahne balíky, doplní veľkosti a SHA-256
   a skontroluje ich tým istým kódom, aký je v čítačke.
3. `pwsh tools/sign_catalog.ps1` katalóg podpíše. Súkromný kľúč nepatrí do repozitára ani na GitHub.
4. `catalog.json` a `catalog.json.minisig` patria do vetvy `main` vždy naraz. Čítačky ich berú odtiaľ, katalóg bez
   svojho podpisu odmietnu.

## Vydanie marketu
Značka `vX.Y.Z` spustí `.github/workflows/release.yml`, ktorý k vydaniu priloží `market-pocketbook.zip` a
`market-pocketbook-rk3566.zip`. Potom zmeňte
verziu a adresu v `catalog/apps/market.json`, zostavte katalóg a podpíšte ho. Až vtedy sa market v čítačkách ponúkne na
aktualizáciu.

## Vývoj
- Testy: `cmake -B build && cmake --build build && ./build/tests`
- Obrazovky na počítači: `tools/simulator/build.sh`
- Zostavenie pre čítačku: `.github/workflows/build.yml`. Pre RK3566 PocketBook SDK nevydal: zostavuje sa bežným
  prekladačom `g++-arm-linux-gnueabihf` podľa `cmake/rk3566.cmake`, hlavičky sú z SDK-B288.
- Plán: [docs/superpowers/plans/2026-12-24-prva-verzia.md](superpowers/plans/2026-12-24-prva-verzia.md)
