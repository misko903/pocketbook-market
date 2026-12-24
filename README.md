# Market for PocketBook

An unofficial store of apps for PocketBook readers with firmware 6.x: browse, install, update and remove apps right on
the reader, without a computer. Not made, endorsed or supported by PocketBook. In English, Czech, French, German, Italian,
Polish, Slovak and Spanish.

**Install:** download [market-pocketbook.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip),
unpack it and copy the folder `applications` over USB to the reader's storage. The market then appears among the
applications and updates itself. Readers with the RK3566 chip (InkPad One, Verta, PocketBook Q) are not supported yet. So
far it has been tried only on the PB634.

The market stores no apps: its signed catalogue holds the address of the author's release, its size and SHA-256, and a
file that differs is not installed. Translations are in `src/core/lang/`. Licence GPL-3.0.

---

# Po slovensky

Neoficiálny obchod s appkami pre čítačky PocketBook s firmvérom 6.x. Nevytvoril, neschválil ani nepodporuje ho
PocketBook. Licencia GPL-3.0, časti od iných autorov majú licencie v `third_party/`.

Market sám appky neukladá: v podpísanom katalógu je adresa vydania u autora, veľkosť a SHA-256. Čo sa líši,
nenainštaluje sa.

## Inštalácia
Stiahnite [market-pocketbook.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip)
a priečinok `applications` z neho skopírujte cez USB do pamäte čítačky. Market je potom medzi aplikáciami a ďalšie
verzie si stiahne sám.
Záznam pre hľadanie chýb je v `applications/market/data/log.txt`.

## Pridanie alebo zmena appky
1. Upravte `catalog/apps/<id>.json` a pridajte ikonu `catalog/icons/<id>.png` (100 × 100 bodov, šedá; `tools/make_app_icons.py`). Obrázky z appky sú nepovinné: `catalog/shots/<id>-1.png`
   až `-9.png`, na výšku a najviac 2000 bodov. Súbory `.mkp` k nim vyrobí ďalší krok. Do katalógu patria len appky s licenciou, ktorá dovoľuje šírenie. Do `tested`
   píšte len modely, na ktorých appku niekto naozaj spustil.
2. `cmake -B build && cmake --build build && python tools/build_catalog.py` stiahne balíky, doplní veľkosti a SHA-256
   a skontroluje ich tým istým kódom, aký je v čítačke.
3. `pwsh tools/sign_catalog.ps1` katalóg podpíše. Súkromný kľúč nepatrí do repozitára ani na GitHub.

4. `catalog.json` a `catalog.json.minisig` patria do vetvy `main` vždy naraz. Čítačky ich berú odtiaľ, katalóg bez
   svojho podpisu odmietnu.

## Vydanie marketu
Značka `vX.Y.Z` spustí `.github/workflows/release.yml`, ktorý k vydaniu priloží `market-pocketbook.zip`. Potom zmeňte
verziu a adresu v `catalog/apps/market.json`, zostavte katalóg a podpíšte ho. Až vtedy sa market v čítačkách ponúkne na
aktualizáciu.

## Vývoj
- Testy: `cmake -B build && cmake --build build && ./build/tests`
- Obrazovky na počítači: `tools/simulator/build.sh`
- Zostavenie pre čítačku: `.github/workflows/build.yml`
- Plán: `docs/superpowers/plans/2026-12-24-prva-verzia.md`
