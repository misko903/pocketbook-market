<img src="docs/images/icon.png" width="100" align="right" alt="">

# PB Community Market

**An unofficial market of apps for PocketBook readers. Not affiliated with PocketBook.**

For firmware 6.x. Browse, install, update and remove apps right on the reader, without a computer.

[**Download**](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) · [All versions](https://github.com/misko903/pocketbook-market/releases) · [Po slovensky](#po-slovensky)

<p>
  <img src="docs/images/home-en.png" width="24%" alt="The main menu with categories">
  <img src="docs/images/list-en.png" width="24%" alt="The list of apps with icons">
  <img src="docs/images/detail-en.png" width="24%" alt="Details of an app">
  <img src="docs/images/pictures-en.png" width="24%" alt="A picture from an app">
</p>

## What it does

- Shows only apps that suit your model and firmware, and says which ones somebody has really tried.
- Installs an app with one tap and puts its icon into the menu of the reader.
- Looks for new versions when you open it and updates the apps and itself. This can be switched off in the settings.
- Removes an app and asks whether to keep its settings.
- Speaks English, Czech, French, German, Italian, Polish, Slovak and Spanish.

## Install

1. Download [market-pocketbook.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) and unpack it.
2. Connect the reader over USB and copy the folder `applications` to its storage.
3. Disconnect the reader and open PB Community Market among the applications. Its name and icon may appear only after a restart.

**InkPad One, Verta and PocketBook Q** (the RK3566 chip) need another package:
[market-pocketbook-rk3566.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook-rk3566.zip).
Nobody has tried it on a reader yet and only a few apps exist for these models.

The market itself has so far been tried only on the PB634 (Verse Pro). Does it work on yours, or does something fail?
Tap About the application, Feedback and scan the code with your phone, or [write here](https://github.com/misko903/pocketbook-market/issues/new/choose).

## Apps

| App | What it is | Category |
|---|---|---|
| [Inkshelf](https://github.com/N-Combinator/inkshelf) | Books from OPDS catalogues and over Wi-Fi | Libraries and books |
| [InkToday](https://github.com/0rb1ta/InkToday) | Russian books from author.today | Libraries and books |
| [Knihovníček](https://github.com/misko903/knihovnicek) | E-books from Slovak and Czech libraries | Libraries and books |
| [OPDS Client](https://github.com/j2robin/Pocketbook-OPDSClient) | Books from OPDS catalogues | Libraries and books |
| [pocketbeam](https://github.com/haraldpdl/pocketbeam) | Brings new books from your server | Libraries and books |
| [InkRSS](https://github.com/0rb1ta/InkRSS) | RSS reader, also with Miniflux | Reading and articles |
| [KOReader](https://github.com/koreader/koreader) | A book reader with countless settings | Reading and articles |
| [PocketBook Statistics](https://github.com/winst0niuss/pocketbook-statistics) | Reading time, a calendar of books and streaks | Reading and articles |
| [Pocketdeck](https://github.com/AndreasUfert/pocketdeck) | Saved articles from a Readeck server | Reading and articles |
| [Reading Stats](https://github.com/Aluriak/pb-stats) | Finished books, pace and a yearly goal | Reading and articles |
| [StoryBack](https://github.com/sualci/storyback) | A recap of what you have read so far | Reading and articles |
| [Audiobookshelf](https://github.com/leelynne/abs-pocketbook) | Audiobooks from your own server | Audiobooks |
| [24 everyday apps](https://github.com/eVersor-HN/POCKETBOOK-APPS) | Notes, tasks, calendar, recipes, games and more | Tools |
| [hassframe](https://github.com/gtedriver81/pocketbook-hass) | A display for Home Assistant | Tools |
| [InkStation](https://github.com/N-Combinator/inkstation) | Train departures in the UK | Tools |
| [Songbook](https://github.com/MichaelMraka/songbook) | An offline songbook with chords | Tools |
| [Taranis](https://github.com/orontee/taranis) | The weather where you are | Tools |
| [Teleink](https://github.com/logo-ua/teleink) | An unofficial client for Telegram | Tools |
| [Tutti](https://github.com/kastl0525/tutti) | Sheet music for brass bands | Tools |
| [2048](https://github.com/esix/2048-pocketbook) | Join equal numbers up to 2048 | Games |
| [Brogue](https://github.com/misko903/brogue-pocketbook) | A dungeon that is different every time | Games |
| [PocketPuzzles](https://github.com/SteffenBauer/PocketPuzzles) | A collection of logic puzzles | Games |

## Is it safe?

The market stores no apps. Its signed catalogue holds the address of the author's file, its size and SHA-256, and a file
that differs is not installed. The apps come from their own authors, each under its own licence, so their behaviour is
up to them.

Something does not work? [Open an issue](https://github.com/misko903/pocketbook-market/issues) and attach
`applications/market/data/log.txt` from the reader.

Not made, endorsed or supported by PocketBook. Licence GPL-3.0, parts by others have theirs in `third_party/`.
Notes for developers are in [docs/vyvoj.md](docs/vyvoj.md) (in Slovak), translations in `src/core/lang/`.

---

# Po slovensky

**Neoficiálny market appiek pre čítačky PocketBook. Nie je spojený so spoločnosťou PocketBook.**

Pre firmvér 6.x. Appky nájdete, nainštalujete, aktualizujete aj
odstránite priamo v čítačke, bez počítača.

[**Stiahnuť**](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) · [Všetky verzie](https://github.com/misko903/pocketbook-market/releases)

<p>
  <img src="docs/images/home-sk.png" width="24%" alt="Hlavná ponuka s kategóriami">
  <img src="docs/images/list-sk.png" width="24%" alt="Zoznam appiek s ikonami">
  <img src="docs/images/detail-sk.png" width="24%" alt="Podrobnosti appky">
  <img src="docs/images/pictures-sk.png" width="24%" alt="Obrázok z appky">
</p>

## Čo vie

- Ukáže len appky vhodné pre váš model a firmvér a označí tie, ktoré už niekto naozaj vyskúšal.
- Appku nainštaluje jedným ťuknutím a jej ikonu pridá do ponuky čítačky.
- Pri otvorení hľadá nové verzie, aktualizuje appky aj sám seba. V nastaveniach sa to dá vypnúť.
- Appku odstráni a opýta sa, či si má nechať jej nastavenia.
- Je v slovenčine, češtine, angličtine, nemčine, poľštine, francúzštine, španielčine a taliančine.

## Inštalácia

1. Stiahnite [market-pocketbook.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) a rozbaľte ho.
2. Pripojte čítačku cez USB a priečinok `applications` skopírujte do jej pamäte.
3. Čítačku odpojte a PB Community Market otvorte medzi aplikáciami. Názov a ikona sa môžu ukázať až po reštarte.

**InkPad One, Verta a PocketBook Q** (čip RK3566) potrebujú iný balík:
[market-pocketbook-rk3566.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook-rk3566.zip).
Na čítačke ho ešte nikto neskúšal a appiek pre tieto modely je zatiaľ málo.

Market bol zatiaľ vyskúšaný len na PB634 (Verse Pro). Funguje vám na inej čítačke, alebo niečo nejde? Ťuknite na
O aplikácii, Spätná väzba a kód naskenujte mobilom, alebo [napíšte sem](https://github.com/misko903/pocketbook-market/issues/new/choose).

## Appky

| Appka | Čo to je | Kategória |
|---|---|---|
| [Inkshelf](https://github.com/N-Combinator/inkshelf) | Knihy z OPDS katalógov a prenos cez Wi-Fi | Knižnice a knihy |
| [InkToday](https://github.com/0rb1ta/InkToday) | Ruské knihy z portálu author.today | Knižnice a knihy |
| [Knihovníček](https://github.com/misko903/knihovnicek) | E-knihy zo slovenských a českých knižníc | Knižnice a knihy |
| [OPDS Client](https://github.com/j2robin/Pocketbook-OPDSClient) | Knihy z katalógov OPDS | Knižnice a knihy |
| [pocketbeam](https://github.com/haraldpdl/pocketbeam) | Sťahuje nové knihy z vášho servera | Knižnice a knihy |
| [InkRSS](https://github.com/0rb1ta/InkRSS) | Čítačka RSS, aj s Minifluxom | Čítanie a články |
| [KOReader](https://github.com/koreader/koreader) | Čítačka kníh s množstvom nastavení | Čítanie a články |
| [PocketBook Statistics](https://github.com/winst0niuss/pocketbook-statistics) | Čas čítania, kalendár kníh a séria dní | Čítanie a články |
| [Pocketdeck](https://github.com/AndreasUfert/pocketdeck) | Uložené články zo servera Readeck | Čítanie a články |
| [StoryBack](https://github.com/sualci/storyback) | Zhrnie, čo ste v knihe už prečítali | Čítanie a články |
| [Štatistiky čítania](https://github.com/Aluriak/pb-stats) | Prečítané knihy, tempo a ročný cieľ | Čítanie a články |
| [Audiobookshelf](https://github.com/leelynne/abs-pocketbook) | Audioknihy z vlastného servera | Audioknihy |
| [24 appiek na každý deň](https://github.com/eVersor-HN/POCKETBOOK-APPS) | Poznámky, úlohy, kalendár, recepty, hry a ďalšie | Nástroje |
| [hassframe](https://github.com/gtedriver81/pocketbook-hass) | Displej pre Home Assistant | Nástroje |
| [InkStation](https://github.com/N-Combinator/inkstation) | Odchody vlakov v Británii | Nástroje |
| [Songbook](https://github.com/MichaelMraka/songbook) | Spevník s akordmi, aj bez internetu | Nástroje |
| [Taranis](https://github.com/orontee/taranis) | Počasie pre vaše miesto | Nástroje |
| [Teleink](https://github.com/logo-ua/teleink) | Neoficiálny klient pre Telegram | Nástroje |
| [Tutti](https://github.com/kastl0525/tutti) | Noty pre dychovú hudbu | Nástroje |
| [2048](https://github.com/esix/2048-pocketbook) | Spájajte rovnaké čísla až po 2048 | Hry |
| [Brogue](https://github.com/misko903/brogue-pocketbook) | Podzemie, ktoré je zakaždým iné | Hry |
| [PocketPuzzles](https://github.com/SteffenBauer/PocketPuzzles) | Zbierka logických hier | Hry |

## Je to bezpečné?

Market sám appky neukladá. V podpísanom katalógu je adresa súboru u autora, jeho veľkosť a SHA-256, a čo sa líši,
nenainštaluje sa. Appky sú od svojich autorov, každá s vlastnou licenciou, a za ich správanie zodpovedajú oni.

Niečo nefunguje? [Napíšte hlásenie](https://github.com/misko903/pocketbook-market/issues) a priložte
`applications/market/data/log.txt` z čítačky.

Market nevytvoril, neschválil ani nepodporuje PocketBook. Licencia GPL-3.0, časti od iných autorov majú licencie
v `third_party/`. Poznámky pre vývojárov sú v [docs/vyvoj.md](docs/vyvoj.md).
