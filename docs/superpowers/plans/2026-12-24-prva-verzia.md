# Market pre PocketBook: plán prvej verzie

> Vykonáva sa priamo v jednej relácii (superpowers:executing-plans), test pred kódom.

**Cieľ:** appka pre čítačky s firmvérom 6.x (najprv PB634 a ďalšie Allwinner B288/B300), ktorá z podpísaného
katalógu inštaluje, aktualizuje a odstraňuje cudzie appky.

**Architektúra:** `src/core` je čistý C++14 bez InkView a bez siete, skúša sa na počítači. `src/net` je libcurl,
`src/ui` je InkView. Podpisy, SHA-256, HTTP, preklady a ikony sú prevzaté z Knihovníčka (GPL-3.0), ZIP číta miniz (MIT).

**Návrh:** https://claude.ai/artifact/HVmyd68cGFYG4fKEScE7Hy (schválený 24. 12. 2026)

## Spoločné obmedzenia

- C++14, SDK-B288 z vetvy 6.5, soft-float. RK3566 až v druhej verzii, formát katalógu ho už pozná.
- Pracovný názov `market`; názov určí Michal, preto je na jednom mieste (`src/core/brand.h`).
- Jazyky sk, cs, en. Texty označujú market ako neoficiálny, bez loga PocketBooku.
- Súkromný kľúč nikdy nie je v repozitári ani na GitHube. Podpisuje Michal.
- Zapisuje sa len do `applications/`, `system/<priečinok appky>/`, vlastného `applications/market/` a do `view.json`.

## Na čo dať pozor (každé má test)

1. Prúd alebo batéria vypadne uprostred inštalácie: po štarte ostane stará alebo nová verzia, nikdy zmes.
2. ZIP s cestou `../` alebo s cieľom v systémovom priečinku: odmietnuť celý balík.
3. Dve appky chcú rovnaký súbor (FAT nerozlišuje veľkosť písmen): druhú neinštalovať.
4. Appka sa medzitým aktualizovala sama: neponúkať „aktualizáciu“ na staršiu verziu.
5. `view.json` má nečakaný tvar: nič doň nezapísať, appka sa nainštaluje bez ikony.

## Formát katalógu (`catalog.json` + `catalog.json.minisig`)

`{"format":1,"serial":N,"apps":[…]}`; podpísaný komentár je `market catalog N`, nižší serial sa odmietne.
Appka: `id, version, category, license, author, source, name{}, summary{}, description{}, main, data[], tested[], menu[], builds[]`.
Zostavenie: `platform (allwinner|rk3566), min_firmware, max_firmware, url, size, sha256, kind (zip|file), to, launcher, program`.
`to` je cieľ, kam sa rozbalí obsah (`applications/` alebo prázdne = koreň pamäte).
`launcher: true` = program ide do `applications/<id>/` a market vytvorí spúšťací skript pre firmvér 6.11. V zipe určí `program` meno programu.

Nastavenia appky (`data`) môžu byť len v `system/config/` alebo vo vlastnom priečinku appky v `applications/`.

## Úlohy

- [x] **1. Katalóg** `core/catalog.{h,cpp}`: `openCatalog(json, minisig, keys, minSerial, out)`, `parseFirmware("U634.6.10.3425")`, `compareVersions`, `compatibility(app, device)` → Tested / Likely / No + dôvod. Testy: neplatný podpis, starší serial, neznáma platforma, zlé cesty, PB634 na 6.10.
- [x] **2. Balík** `core/package.{h,cpp}`: `readPackage(data, build, id, files, err)` nad miniz. Testy: `../`, absolútna cesta, `\\`, cudzí systémový priečinok, zlý hash, príliš veľký obsah, launcher.
- [x] **3. Inštalácia** `core/installer.{h,cpp}`: `install`, `remove(keepData)`, `recover`, `state`. Žurnál, záloha, záznam `installed.json`. Testy: pád po každom kroku, konflikt súborov, zvyšky starej verzie, samoaktualizovaná appka.
- [x] **4. Menu** `core/desktop.{h,cpp}`: `addMenuEntries`, `removeMenuEntries`. Testy: pridanie, opakované pridanie, odstránenie, poškodený súbor.
- [x] **5. Obrazovky** `ui/`: zoznam podľa kategórií, detail, nastavenia, priebeh s možnosťou zrušiť.
- [x] **6. Zostavenie** `cmake/device.cmake`, GitHub Actions, kontrola ABI a symbolov.
- [x] **7. Katalóg appiek** `catalog/apps/*.json` + `tools/build_catalog.py` (stiahne vydania, spočíta hash, overí balík tým istým kódom) + `tools/sign_catalog.ps1`.
- [ ] **8. Skúška na PB634** robí Michal: inštalácia, spustenie, aktualizácia a odstránenie každej appky z katalógu.
