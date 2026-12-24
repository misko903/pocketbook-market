# Market (pracovný názov)

Neoficiálny obchod s appkami pre čítačky PocketBook s firmvérom 6.x. Nevytvoril, neschválil ani nepodporuje ho
PocketBook. Licencia GPL-3.0, časti od iných autorov majú licencie v `third_party/`.

Market sám appky neukladá: v podpísanom katalógu je adresa vydania u autora, veľkosť a SHA-256. Čo sa líši,
nenainštaluje sa.

## Inštalácia
Obsah balíka (priečinok `applications`) skopírujte cez USB do pamäte čítačky. Market je potom medzi aplikáciami.
Záznam pre hľadanie chýb je v `applications/market/data/log.txt`.

## Pridanie alebo zmena appky
1. Upravte `catalog/apps/<id>.json` a pridajte ikonu `catalog/icons/<id>.png` (100 × 100 bodov, šedá; `tools/make_app_icons.py`). Do katalógu patria len appky s licenciou, ktorá dovoľuje šírenie. Do `tested`
   píšte len modely, na ktorých appku niekto naozaj spustil.
2. `cmake -B build && cmake --build build && python tools/build_catalog.py` stiahne balíky, doplní veľkosti a SHA-256
   a skontroluje ich tým istým kódom, aký je v čítačke.
3. `pwsh tools/sign_catalog.ps1` katalóg podpíše. Súkromný kľúč nepatrí do repozitára ani na GitHub.

## Vývoj
- Testy: `cmake -B build && cmake --build build && ./build/tests`
- Obrazovky na počítači: `tools/simulator/build.sh`
- Zostavenie pre čítačku: `.github/workflows/build.yml`
- Plán: `docs/superpowers/plans/2026-12-24-prva-verzia.md`
