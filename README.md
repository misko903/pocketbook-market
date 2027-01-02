<img src="docs/images/icon.png" width="100" align="right" alt="">

# PB Community Market

**An unofficial market of apps for PocketBook readers. Not affiliated with PocketBook.**

For firmware 6.x. Browse, install, update and remove apps right on the reader, without a computer.

[**All the apps on the web**](https://misko903.github.io/pocketbook-market/) · [**Download**](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) · [All versions](https://github.com/misko903/pocketbook-market/releases) · <img src="docs/images/flags/sk.png" width="20" alt="">&nbsp;[Po slovensky](#po-slovensky)

<p>
  <img src="docs/images/home-en.png" width="24%" alt="The main menu with categories">
  <img src="docs/images/list-en.png" width="24%" alt="The list of apps with icons">
  <img src="docs/images/detail-en.png" width="24%" alt="Details of an app">
  <img src="docs/images/pictures-en.png" width="24%" alt="A picture from an app">
</p>

## What it does

- Shows only apps that suit your model and firmware, and says which ones somebody has really tried.
- Installs an app with one tap and puts its icon into the right group in the menu of the reader: General, Services or Games. Some apps appear there only after the reader is turned off completely and on again; the market tells you so.
- Can sort the apps from the market in that menu into categories of their own, such as Reading or Tools (Settings, off by default). The same switch puts them back into the original groups.
- Works with the keys too: Forward and Back turn pages, pictures and apps. On readers with arrows a frame shows the choice and OK confirms it.
- Looks for new versions when you open it and updates the apps and itself. This can be switched off in the settings.
- Searches by name, description or author, accents do not matter, and lists what is new in the catalogue and what is downloaded the most.
- Says what an update brings before you install it.
- Saves the list of your apps to a file, so that another reader, or this one after a reset, gets them all at once.
- Goes back to the previous version when an update does not work for you.
- Removes an app and asks whether to keep its settings.
- Shows on which models users confirmed an app and what they say about it. You can confirm it, comment on it or write to its developer: scan a QR code and a form opens on your phone.
- Shows how many times an app was downloaded and what users think of it: give it 1 to 5 stars, no account needed.
- Follows the dark mode of the reader (firmware 6.8 and newer; on older firmware there is a switch in the settings).
- Speaks eight languages:<br>
  <img src="docs/images/flags/gb.png" width="20" alt="">&nbsp;English · <img src="docs/images/flags/cz.png" width="20" alt="">&nbsp;Czech · <img src="docs/images/flags/fr.png" width="20" alt="">&nbsp;French · <img src="docs/images/flags/de.png" width="20" alt="">&nbsp;German · <img src="docs/images/flags/it.png" width="20" alt="">&nbsp;Italian · <img src="docs/images/flags/pl.png" width="20" alt="">&nbsp;Polish · <img src="docs/images/flags/sk.png" width="20" alt="">&nbsp;Slovak · <img src="docs/images/flags/es.png" width="20" alt="">&nbsp;Spanish

## Install

**On Windows:** run [market-windows-setup.exe](https://github.com/misko903/pocketbook-market/releases/latest/download/market-windows-setup.exe) and connect the reader over USB. The
installer finds it and copies the market there; it installs nothing on the computer. It is not signed, so Windows may warn you:
More info, Run anyway.

**By hand, on any computer:**

1. Download [market-pocketbook.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) and unpack it.
2. Connect the reader over USB and copy the folder `applications` to the root of its storage. The reader already has a folder of
   that name: let the computer merge the two, so that `market.app` ends up directly in `applications`.
3. Disconnect the reader and open PB Community Market among the applications. Its name and icon may appear only after a restart.

There is one package for all readers; the market finds out by itself which processor yours has. **InkPad One, Verta
and PocketBook Q** have the RK3566 chip and only a few apps exist for them. A user confirmed that the market works on the
Verta; on the other two nobody has tried it yet.

The market itself has so far been tried on the PB634 (Verse Pro), PB635 (Verta), PB700 (Era) and PB710 (Era Lite). Does it work on yours, or does something fail?
Tap More, About the application, Feedback and scan the code with your phone, or [write here](https://github.com/misko903/pocketbook-market/issues/new/choose).

## Add your application

In the market tap **Add an app** and scan the code, or fill in the form right here.

Fill in [a short form](https://github.com/misko903/pocketbook-market/issues/new?template=appka.yml): the address on GitHub and one sentence about it, a link to its icon if you like. The repository needs a licence that allows
distribution and a release with a zip, a tar.gz or an .app file. The package is checked within a few minutes and the
result appears under the form. After approval the application comes to the readers within an hour (market 0.6.9 or newer, older ones
get it with the next signed catalogue). It is approved only this once: a robot finds its new releases, checks them and offers them within half an hour.

## Apps

| | App | What it is | Category |
|---|---|---|---|
| <img src="catalog/icons/inkshelf.png" width="32" alt=""> | [Inkshelf](https://github.com/N-Combinator/inkshelf) | Books from OPDS catalogues and over Wi-Fi | Reading |
| <img src="catalog/icons/inktoday.png" width="32" alt=""> | [InkToday](https://github.com/0rb1ta/InkToday) | Russian books from author.today | Reading |
| <img src="catalog/icons/knihovnicek.png" width="32" alt=""> | [Knihovníček](https://github.com/misko903/knihovnicek) | E-books from Slovak and Czech libraries | Reading |
| <img src="catalog/icons/opds-client.png" width="32" alt=""> | [OPDS Client](https://github.com/j2robin/Pocketbook-OPDSClient) | Books from OPDS catalogues | Reading |
| <img src="catalog/icons/pocketbeam.png" width="32" alt=""> | [pocketbeam](https://github.com/haraldpdl/pocketbeam) | Brings new books from your server | Reading |
| <img src="catalog/icons/pokopds.png" width="32" alt=""> | [PokOPDS](https://github.com/realcnbs/PokOPDS) | Books from OPDS catalogues, several at once | Reading |
| <img src="catalog/icons/nextcloud.png" width="32" alt=""> | [Nextcloud](https://github.com/JuanJakobo/Pocketbook-Nextcloud-Client) | Books and files from your Nextcloud | Tools |
| <img src="catalog/icons/ruslibrary.png" width="32" alt=""> | [Rus.Library](https://github.com/lis1991/RusLibrary-pbapp) | Books from OPDS, WebDAV and Russian shops | Reading |
| <img src="catalog/icons/inkrss.png" width="32" alt=""> | [InkRSS](https://github.com/0rb1ta/InkRSS) | RSS reader, also with Miniflux | Reading |
| <img src="catalog/icons/koreader.png" width="32" alt=""> | [KOReader](https://github.com/koreader/koreader) | A book reader with countless settings | Reading |
| <img src="catalog/icons/pocketbook-statistics.png" width="32" alt=""> | [PocketBook Statistics](https://github.com/winst0niuss/pocketbook-statistics) | Reading time, a calendar of books and streaks | Reading |
| <img src="catalog/icons/pocketbook-storygraph.png" width="32" alt=""> | [PocketBook StoryGraph](https://github.com/Lyooth016/pocketbook-storygraph) | A reading log for StoryGraph | Reading |
| <img src="catalog/icons/pocketdeck.png" width="32" alt=""> | [Pocketdeck](https://github.com/AndreasUfert/pocketdeck) | Saved articles from a Readeck server | Reading |
| <img src="catalog/icons/reading-stats.png" width="32" alt=""> | [Reading Stats](https://github.com/Aluriak/pb-stats) | Finished books, pace and a yearly goal | Reading |
| <img src="catalog/icons/storyback.png" width="32" alt=""> | [StoryBack](https://github.com/sualci/storyback) | A recap of what you have read so far | Reading |
| <img src="catalog/icons/zim-reader.png" width="32" alt=""> | [ZIM Reader](https://github.com/JuanJakobo/Pocketbook-ZIM-Reader) | Wikipedia and other ZIM files offline | Reading |
| <img src="catalog/icons/cr3.png" width="32" alt=""> | [CoolReader](https://github.com/dderugin/pocketbook-coolreader) | An EPUB and FB2 reader with dictionaries | Reading |
| <img src="catalog/icons/miniflux-reader.png" width="32" alt=""> | [Miniflux Reader](https://github.com/JuanJakobo/Pocketbook-Miniflux-Reader) | Articles from your Miniflux server | Reading |
| <img src="catalog/icons/simple-news-feed.png" width="32" alt=""> | [Simple News Feed](https://github.com/GuillaumeTz/PBSimpleNewsFeed) | An RSS and Atom reader without an account | Reading |
| <img src="catalog/icons/plop-reader.png" width="32" alt=""> | [Plop! reader](https://github.com/FrapiFrance/plop-reader) | Saved articles from your wallabag server | Reading |
| <img src="catalog/icons/postoj.png" width="32" alt=""> | [Postoj Reader](https://github.com/misko903/postoj-pocketbook) | Slovak daily Postoj, unofficial reader | Reading |
| <img src="catalog/icons/inkaroo.png" width="32" alt=""> | [Inkaroo](https://github.com/misko903/inkaroo) | Your wallabag articles, with pictures | Reading |
| <img src="catalog/icons/abs-client.png" width="32" alt=""> | [Audiobookshelf](https://github.com/leelynne/abs-pocketbook) | Audiobooks from your own server | Audio |
| <img src="catalog/icons/audiopocketshelf.png" width="32" alt=""> | [AudioPocketShelf](https://github.com/misko903/abs-pocketbook) | Audiobooks from your own server, also offline and with the keys | Audio |
| <img src="catalog/icons/everyday-apps.png" width="32" alt=""> | [24 everyday apps](https://github.com/eVersor-HN/POCKETBOOK-APPS) | Notes, tasks, calendar, recipes, games and more | Tools |
| <img src="catalog/icons/easy-connect.png" width="32" alt=""> | [Easy Connect](https://github.com/dderugin/pocketbook-easy-connect) | Files on the reader from a browser over Wi-Fi | Tools |
| <img src="catalog/icons/betterstats.png" width="32" alt=""> | [BetterStats](https://github.com/nikljuel/better-stats) | Reading statistics | Reading |
| <img src="catalog/icons/hassframe.png" width="32" alt=""> | [hassframe](https://github.com/gtedriver81/pocketbook-hass) | A display for Home Assistant | Tools |
| <img src="catalog/icons/inkcanvas.png" width="32" alt=""> | [InkCanvas](https://github.com/alhussein-jamil/InkCanvas) | Writing and drawing with the pen, for InkPad One | Tools |
| <img src="catalog/icons/inkcommander.png" width="32" alt=""> | [Ink Commander](https://github.com/misko903/ink-commander) | File manager with two panels | Tools |
| <img src="catalog/icons/inkstation.png" width="32" alt=""> | [InkStation](https://github.com/N-Combinator/inkstation) | Train departures in the UK | Tools |
| <img src="catalog/icons/pbnotes.png" width="32" alt=""> | [PB Notes](https://github.com/voneinem/notes-pocketbook) | Notes from your Nextcloud, for InkPad One | Tools |
| <img src="catalog/icons/pbanki.png" width="32" alt=""> | [pbAnki](https://github.com/ananyatimalsina/pbanki) | Study flashcards from your Anki collection | Tools |
| <img src="catalog/icons/flash-cards.png" width="32" alt=""> | [Flashcards](https://github.com/misko903/pb-flash-cards) | Learn with flashcards, also Anki decks | Tools |
| <img src="catalog/icons/pocketchat.png" width="32" alt=""> | [PocketChat](https://github.com/T3XMK2/PocketChat) | Chat with AI characters on your own server | Tools |
| <img src="catalog/icons/pocketflow.png" width="32" alt=""> | [PocketFlow](https://github.com/ealol2142/PocketFlow) | Transfer books over Wi-Fi in your browser | Tools |
| <img src="catalog/icons/pocketdrop.png" width="32" alt=""> | [PocketDrop](https://github.com/LikiPiki/PocketDrop) | Receive books over Wi-Fi via QR code or PIN | Tools |
| <img src="catalog/icons/remoteink.png" width="32" alt=""> | [RemoteInk](https://github.com/borzunov/remoteink) | The reader as a monitor of a Linux computer | Tools |
| <img src="catalog/icons/songbook.png" width="32" alt=""> | [Songbook](https://github.com/MichaelMraka/songbook) | An offline songbook with chords | Audio |
| <img src="catalog/icons/taranis.png" width="32" alt=""> | [Taranis](https://github.com/orontee/taranis) | The weather where you are | Tools |
| <img src="catalog/icons/teleink.png" width="32" alt=""> | [Teleink](https://github.com/logo-ua/teleink) | An unofficial client for Telegram | Tools |
| <img src="catalog/icons/tutti.png" width="32" alt=""> | [Tutti](https://github.com/kastl0525/tutti) | Sheet music for brass bands | Audio |
| <img src="catalog/icons/pb-terminal.png" width="32" alt=""> | [Terminal](https://github.com/CatInBeard/pb-terminal) | A Linux command line for advanced users | Tools |
| <img src="catalog/icons/game2048.png" width="32" alt=""> | [2048](https://github.com/esix/2048-pocketbook) | Join equal numbers up to 2048 | Games |
| <img src="catalog/icons/brogue.png" width="32" alt=""> | [Brogue](https://github.com/misko903/brogue-pocketbook) | A dungeon that is different every time | Games |
| <img src="catalog/icons/dama.png" width="32" alt=""> | [Checkers](https://github.com/misko903/checkers-pocketbook) | The classic board game with four sets of rules | Games |
| <img src="catalog/icons/pocketpuzzles.png" width="32" alt=""> | [PocketPuzzles](https://github.com/SteffenBauer/PocketPuzzles) | A collection of logic puzzles | Games |
| <img src="catalog/icons/mmiv.png" width="32" alt=""> | [World of Xeen](https://github.com/jvanheerikhuize/might-and-magic-world-of-xeen) | Might and Magic IV and V, needs your copy of the game | Games |
| <img src="catalog/icons/pb-mahjong.png" width="32" alt=""> | [Mahjong Solitaire](https://github.com/OliverHaag/pb-mahjong) | Match pairs of tiles | Games |
| <img src="catalog/icons/pbdoom.png" width="32" alt=""> | [PBDoom](https://github.com/imustafin/pbdoom) | Doom on the reader, needs the game data | Games |
| <img src="catalog/icons/pbtetris.png" width="32" alt=""> | [pbtetris](https://github.com/neilswann80/pbtetris) | Falling blocks, for 1072 × 1448 screens | Games |
| <img src="catalog/icons/tic-tac-toe.png" width="32" alt=""> | [Tic-Tac-Toe](https://github.com/JuanJakobo/Pocketbook-Tic-Tac-Toe) | Three noughts or crosses in a row | Games |

## Games on the web

They open in the browser of the reader; in the market you find them in the category Games. They belong to their authors and may not work on every reader; PaperGames reports a trial on the PocketBook Era.

- [PaperGames](https://yourchaoschris.github.io/PaperGames/): over 100 board, card and puzzle games
- [Games for e-ink](https://games.e-ink.me/en/): Sudoku, 2048, solitaire, minesweeper, nonograms
- [ReKindle](https://rekindle.ink/): many games and small tools, works without an account
- [e-ink CLUB](https://e-ink.club/): Klondike, Othello, sudoku and other brain games

## Is it safe?

The market stores no apps. Its signed catalogue holds the address of the author's file, its size and SHA-256, and a file
that differs is not installed. A person approves each app when it is added; a robot checks and signs it and its later
releases, always from the same repository. The apps come from their own authors, each under its own licence, so their behaviour is
up to them.

Something does not work? [Open an issue](https://github.com/misko903/pocketbook-market/issues) and attach
`applications/market/data/market.log` from the reader.

Not made, endorsed or supported by PocketBook. Licence GPL-3.0, parts by others have theirs in `third_party/`.
The Brogue icon is "Brogue CE" from [Arcticons](https://github.com/Arcticons-Team/Arcticons), CC BY-SA 4.0, with the margin cropped.
Notes for developers are in [docs/development.md](docs/development.md), translations in `src/core/lang/`.

---

<a id="po-slovensky"></a>

# <img src="docs/images/flags/sk.png" width="32" alt="">&nbsp;Po slovensky

**Neoficiálny market appiek pre čítačky PocketBook. Nie je spojený so spoločnosťou PocketBook.**

Pre firmvér 6.x. Appky nájdete, nainštalujete, aktualizujete aj
odstránite priamo v čítačke, bez počítača.

[**Všetky appky na webe**](https://misko903.github.io/pocketbook-market/) · [**Stiahnuť**](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) · [Všetky verzie](https://github.com/misko903/pocketbook-market/releases)

<p>
  <img src="docs/images/home-sk.png" width="24%" alt="Hlavná ponuka s kategóriami">
  <img src="docs/images/list-sk.png" width="24%" alt="Zoznam appiek s ikonami">
  <img src="docs/images/detail-sk.png" width="24%" alt="Podrobnosti appky">
  <img src="docs/images/pictures-sk.png" width="24%" alt="Obrázok z appky">
</p>

## Čo vie

- Ukáže len appky vhodné pre váš model a firmvér a označí tie, ktoré už niekto naozaj vyskúšal.
- Appku nainštaluje jedným ťuknutím a jej ikonu zaradí do správnej skupiny v ponuke čítačky: Všeobecné, Služby alebo Hry. Niektoré appky sa tam ukážu až po úplnom vypnutí a zapnutí čítačky, market na to upozorní.
- Dá sa ovládať aj tlačidlami: Dopredu a Dozadu listujú stránky, obrázky aj appky. Na čítačkách so šípkami ukazuje výber rámik a potvrdí ho OK.
- Pri otvorení hľadá nové verzie, aktualizuje appky aj sám seba. V nastaveniach sa to dá vypnúť.
- Hľadá podľa názvu, popisu aj autora, aj bez diakritiky, a ukáže, čo je v katalógu nové a čo sa sťahuje najviac.
- Pred aktualizáciou ukáže, čo prinesie.
- Zoznam vašich appiek uloží do súboru. Na inej čítačke, alebo na tejto po resete, ich potom nainštaluje všetky naraz.
- Keď vám aktualizácia nesadne, vráti predošlú verziu.
- Appku odstráni a opýta sa, či si má nechať jej nastavenia.
- Ukáže, na ktorých modeloch appku potvrdili používatelia a čo o nej píšu. Môžete ju potvrdiť, okomentovať alebo napísať jej vývojárovi: naskenujete QR kód a v mobile sa otvorí formulár.
- Ukáže, koľkokrát si appku stiahli a ako ju hodnotia iní: môžete jej dať 1 až 5 hviezdičiek, účet netreba.
- Tmavý režim sa zapína spolu s čítačkou (firmvér 6.8 a novší, na staršom je prepínač v nastaveniach).
- Je v ôsmich jazykoch:<br>
  <img src="docs/images/flags/sk.png" width="20" alt="">&nbsp;slovenčina · <img src="docs/images/flags/cz.png" width="20" alt="">&nbsp;čeština · <img src="docs/images/flags/gb.png" width="20" alt="">&nbsp;angličtina · <img src="docs/images/flags/de.png" width="20" alt="">&nbsp;nemčina · <img src="docs/images/flags/pl.png" width="20" alt="">&nbsp;poľština · <img src="docs/images/flags/fr.png" width="20" alt="">&nbsp;francúzština · <img src="docs/images/flags/es.png" width="20" alt="">&nbsp;španielčina · <img src="docs/images/flags/it.png" width="20" alt="">&nbsp;taliančina

## Inštalácia

**Vo Windows:** spustite [market-windows-setup.exe](https://github.com/misko903/pocketbook-market/releases/latest/download/market-windows-setup.exe) a pripojte čítačku cez USB. Inštalátor ju
nájde a market do nej skopíruje, do počítača nič neinštaluje. Nie je podpísaný, takže Windows môže zobraziť varovanie:
Ďalšie informácie, Napriek tomu spustiť.

**Ručne, na ktoromkoľvek počítači:**

1. Stiahnite [market-pocketbook.zip](https://github.com/misko903/pocketbook-market/releases/latest/download/market-pocketbook.zip) a rozbaľte ho.
2. Pripojte čítačku cez USB a priečinok `applications` skopírujte priamo do jej pamäte. Priečinok s týmto názvom tam už je,
   nechajte ich zlúčiť, aby bol `market.app` priamo v `applications`.
3. Čítačku odpojte a PB Community Market otvorte medzi aplikáciami. Názov a ikona sa môžu ukázať až po reštarte.

Balík je jeden pre všetky čítačky, market si sám zistí, aký procesor máte. **InkPad One, Verta a PocketBook Q**
majú čip RK3566 a appiek je pre ne zatiaľ málo. Že market funguje na Verte, potvrdil používateľ, na zvyšných dvoch ho ešte
nikto neskúšal.

Market bol zatiaľ vyskúšaný na PB634 (Verse Pro), PB635 (Verta), PB700 (Era) a PB710 (Era Lite). Funguje vám na inej čítačke, alebo niečo nejde? Ťuknite na
Viac, O aplikácii, Spätná väzba a kód naskenujte mobilom, alebo [napíšte sem](https://github.com/misko903/pocketbook-market/issues/new/choose).

## Pridajte svoju appku

V markete ťuknite na **Pridať appku** a naskenujte kód, alebo formulár vyplňte rovno tu.

Vyplňte [krátky formulár](https://github.com/misko903/pocketbook-market/issues/new?template=appka.yml): stačí adresa na GitHube a jedna veta o appke, môžete pridať odkaz na ikonu. Repozitár potrebuje licenciu, ktorá
dovoľuje šírenie, a vydanie (Release) s balíkom zip, tar.gz alebo súborom .app. Balík sa do niekoľkých minút skontroluje
a výsledok sa ukáže pod formulárom. Po schválení príde appka do čítačiek do hodiny (market 0.6.9 a novší, staršie ju dostanú s ďalším podpísaným
katalógom). Človek ju schvaľuje len raz: jej nové vydania robot sám nájde, skontroluje a do pol hodiny ponúkne.

## Appky

| | Appka | Čo to je | Kategória |
|---|---|---|---|
| <img src="catalog/icons/inkshelf.png" width="32" alt=""> | [Inkshelf](https://github.com/N-Combinator/inkshelf) | Knihy z OPDS katalógov a prenos cez Wi-Fi | Čítanie |
| <img src="catalog/icons/inktoday.png" width="32" alt=""> | [InkToday](https://github.com/0rb1ta/InkToday) | Ruské knihy z portálu author.today | Čítanie |
| <img src="catalog/icons/knihovnicek.png" width="32" alt=""> | [Knihovníček](https://github.com/misko903/knihovnicek) | E-knihy zo slovenských a českých knižníc | Čítanie |
| <img src="catalog/icons/opds-client.png" width="32" alt=""> | [OPDS Client](https://github.com/j2robin/Pocketbook-OPDSClient) | Knihy z katalógov OPDS | Čítanie |
| <img src="catalog/icons/pocketbeam.png" width="32" alt=""> | [pocketbeam](https://github.com/haraldpdl/pocketbeam) | Sťahuje nové knihy z vášho servera | Čítanie |
| <img src="catalog/icons/pokopds.png" width="32" alt=""> | [PokOPDS](https://github.com/realcnbs/PokOPDS) | Knihy z OPDS katalógov, aj viac naraz | Čítanie |
| <img src="catalog/icons/nextcloud.png" width="32" alt=""> | [Nextcloud](https://github.com/JuanJakobo/Pocketbook-Nextcloud-Client) | Knihy a súbory z vášho Nextcloudu | Nástroje |
| <img src="catalog/icons/ruslibrary.png" width="32" alt=""> | [Rus.Library](https://github.com/lis1991/RusLibrary-pbapp) | Knihy z OPDS, WebDAV a ruských obchodov | Čítanie |
| <img src="catalog/icons/inkrss.png" width="32" alt=""> | [InkRSS](https://github.com/0rb1ta/InkRSS) | Čítačka RSS, aj s Minifluxom | Čítanie |
| <img src="catalog/icons/koreader.png" width="32" alt=""> | [KOReader](https://github.com/koreader/koreader) | Čítačka kníh s množstvom nastavení | Čítanie |
| <img src="catalog/icons/pocketbook-statistics.png" width="32" alt=""> | [PocketBook Statistics](https://github.com/winst0niuss/pocketbook-statistics) | Čas čítania, kalendár kníh a séria dní | Čítanie |
| <img src="catalog/icons/pocketbook-storygraph.png" width="32" alt=""> | [PocketBook StoryGraph](https://github.com/Lyooth016/pocketbook-storygraph) | Denník čítania pre StoryGraph | Čítanie |
| <img src="catalog/icons/pocketdeck.png" width="32" alt=""> | [Pocketdeck](https://github.com/AndreasUfert/pocketdeck) | Uložené články zo servera Readeck | Čítanie |
| <img src="catalog/icons/storyback.png" width="32" alt=""> | [StoryBack](https://github.com/sualci/storyback) | Zhrnie, čo ste v knihe už prečítali | Čítanie |
| <img src="catalog/icons/zim-reader.png" width="32" alt=""> | [ZIM Reader](https://github.com/JuanJakobo/Pocketbook-ZIM-Reader) | Wikipédia a iné súbory ZIM bez internetu | Čítanie |
| <img src="catalog/icons/reading-stats.png" width="32" alt=""> | [Štatistiky čítania](https://github.com/Aluriak/pb-stats) | Prečítané knihy, tempo a ročný cieľ | Čítanie |
| <img src="catalog/icons/cr3.png" width="32" alt=""> | [CoolReader](https://github.com/dderugin/pocketbook-coolreader) | Čítačka EPUB a FB2 so slovníkmi | Čítanie |
| <img src="catalog/icons/miniflux-reader.png" width="32" alt=""> | [Miniflux Reader](https://github.com/JuanJakobo/Pocketbook-Miniflux-Reader) | Články z vášho servera Miniflux | Čítanie |
| <img src="catalog/icons/simple-news-feed.png" width="32" alt=""> | [Simple News Feed](https://github.com/GuillaumeTz/PBSimpleNewsFeed) | Čítačka RSS a Atom bez účtu | Čítanie |
| <img src="catalog/icons/plop-reader.png" width="32" alt=""> | [Plop! reader](https://github.com/FrapiFrance/plop-reader) | Uložené články z vášho servera wallabag | Čítanie |
| <img src="catalog/icons/postoj.png" width="32" alt=""> | [Čítačka Postoja](https://github.com/misko903/postoj-pocketbook) | Denník Postoj, neoficiálna čítačka | Čítanie |
| <img src="catalog/icons/inkaroo.png" width="32" alt=""> | [Inkaroo](https://github.com/misko903/inkaroo) | Články z vášho wallabagu, s obrázkami | Čítanie |
| <img src="catalog/icons/abs-client.png" width="32" alt=""> | [Audiobookshelf](https://github.com/leelynne/abs-pocketbook) | Audioknihy z vlastného servera | Audio |
| <img src="catalog/icons/audiopocketshelf.png" width="32" alt=""> | [AudioPocketShelf](https://github.com/misko903/abs-pocketbook) | Audioknihy z vlastného servera, aj bez Wi-Fi a s tlačidlami | Audio |
| <img src="catalog/icons/everyday-apps.png" width="32" alt=""> | [24 appiek na každý deň](https://github.com/eVersor-HN/POCKETBOOK-APPS) | Poznámky, úlohy, kalendár, recepty, hry a ďalšie | Nástroje |
| <img src="catalog/icons/easy-connect.png" width="32" alt=""> | [Easy Connect](https://github.com/dderugin/pocketbook-easy-connect) | Súbory v čítačke cez prehliadač a Wi-Fi | Nástroje |
| <img src="catalog/icons/betterstats.png" width="32" alt=""> | [BetterStats](https://github.com/nikljuel/better-stats) | Štatistiky čítania | Čítanie |
| <img src="catalog/icons/hassframe.png" width="32" alt=""> | [hassframe](https://github.com/gtedriver81/pocketbook-hass) | Displej pre Home Assistant | Nástroje |
| <img src="catalog/icons/inkcanvas.png" width="32" alt=""> | [InkCanvas](https://github.com/alhussein-jamil/InkCanvas) | Písanie a kreslenie perom, pre InkPad One | Nástroje |
| <img src="catalog/icons/inkcommander.png" width="32" alt=""> | [Ink Commander](https://github.com/misko903/ink-commander) | Správca súborov s dvoma panelmi | Nástroje |
| <img src="catalog/icons/inkstation.png" width="32" alt=""> | [InkStation](https://github.com/N-Combinator/inkstation) | Odchody vlakov v Británii | Nástroje |
| <img src="catalog/icons/pbnotes.png" width="32" alt=""> | [PB Notes](https://github.com/voneinem/notes-pocketbook) | Poznámky z vášho Nextcloudu, pre InkPad One | Nástroje |
| <img src="catalog/icons/pbanki.png" width="32" alt=""> | [pbAnki](https://github.com/ananyatimalsina/pbanki) | Učenie s kartičkami z vašej zbierky Anki | Nástroje |
| <img src="catalog/icons/flash-cards.png" width="32" alt=""> | [Kartičky](https://github.com/misko903/pb-flash-cards) | Učenie s kartičkami, aj z balíčkov Anki | Nástroje |
| <img src="catalog/icons/pocketchat.png" width="32" alt=""> | [PocketChat](https://github.com/T3XMK2/PocketChat) | Rozhovory s AI postavami cez vlastný server | Nástroje |
| <img src="catalog/icons/pocketflow.png" width="32" alt=""> | [PocketFlow](https://github.com/ealol2142/PocketFlow) | Prenos kníh cez Wi-Fi v prehliadači | Nástroje |
| <img src="catalog/icons/pocketdrop.png" width="32" alt=""> | [PocketDrop](https://github.com/LikiPiki/PocketDrop) | Príjem kníh cez Wi-Fi, s QR kódom či PIN | Nástroje |
| <img src="catalog/icons/remoteink.png" width="32" alt=""> | [RemoteInk](https://github.com/borzunov/remoteink) | Čítačka ako monitor počítača s Linuxom | Nástroje |
| <img src="catalog/icons/songbook.png" width="32" alt=""> | [Songbook](https://github.com/MichaelMraka/songbook) | Spevník s akordmi, aj bez internetu | Audio |
| <img src="catalog/icons/taranis.png" width="32" alt=""> | [Taranis](https://github.com/orontee/taranis) | Počasie pre vaše miesto | Nástroje |
| <img src="catalog/icons/teleink.png" width="32" alt=""> | [Teleink](https://github.com/logo-ua/teleink) | Neoficiálny klient pre Telegram | Nástroje |
| <img src="catalog/icons/tutti.png" width="32" alt=""> | [Tutti](https://github.com/kastl0525/tutti) | Noty pre dychovú hudbu | Audio |
| <img src="catalog/icons/pb-terminal.png" width="32" alt=""> | [Terminál](https://github.com/CatInBeard/pb-terminal) | Príkazový riadok Linuxu pre skúsených | Nástroje |
| <img src="catalog/icons/game2048.png" width="32" alt=""> | [2048](https://github.com/esix/2048-pocketbook) | Spájajte rovnaké čísla až po 2048 | Hry |
| <img src="catalog/icons/brogue.png" width="32" alt=""> | [Brogue](https://github.com/misko903/brogue-pocketbook) | Podzemie, ktoré je zakaždým iné | Hry |
| <img src="catalog/icons/dama.png" width="32" alt=""> | [Dáma](https://github.com/misko903/checkers-pocketbook) | Klasická dáma so štyrmi druhmi pravidiel | Hry |
| <img src="catalog/icons/pocketpuzzles.png" width="32" alt=""> | [PocketPuzzles](https://github.com/SteffenBauer/PocketPuzzles) | Zbierka logických hier | Hry |
| <img src="catalog/icons/mmiv.png" width="32" alt=""> | [World of Xeen](https://github.com/jvanheerikhuize/might-and-magic-world-of-xeen) | Might and Magic IV a V, treba vlastnú kópiu hry | Hry |
| <img src="catalog/icons/pb-mahjong.png" width="32" alt=""> | [Mahjong Solitaire](https://github.com/OliverHaag/pb-mahjong) | Skladanie dvojíc kameňov | Hry |
| <img src="catalog/icons/pbdoom.png" width="32" alt=""> | [PBDoom](https://github.com/imustafin/pbdoom) | Doom na čítačke, treba dáta hry | Hry |
| <img src="catalog/icons/pbtetris.png" width="32" alt=""> | [pbtetris](https://github.com/neilswann80/pbtetris) | Padajúce kocky, pre displej 1072 × 1448 | Hry |
| <img src="catalog/icons/tic-tac-toe.png" width="32" alt=""> | [Piškvorky 3 × 3](https://github.com/JuanJakobo/Pocketbook-Tic-Tac-Toe) | Tri krúžky alebo krížiky v rade | Hry |

## Hry na webe

Otvoria sa v prehliadači čítačky, v markete sú v kategórii Hry. Patria svojim autorom a na každej čítačke nemusia fungovať; PaperGames uvádza, že ich niekto vyskúšal na PocketBook Era.

- [PaperGames](https://yourchaoschris.github.io/PaperGames/): vyše 100 stolových, kartových a logických hier
- [Games for e-ink](https://games.e-ink.me/en/): Sudoku, 2048, solitaire, míny, nonogramy
- [ReKindle](https://rekindle.ink/): veľa hier a malých nástrojov, funguje bez účtu
- [e-ink CLUB](https://e-ink.club/): Klondike, Othello, sudoku a ďalšie hry na premýšľanie

## Je to bezpečné?

Market sám appky neukladá. V podpísanom katalógu je adresa súboru u autora, jeho veľkosť a SHA-256, a čo sa líši,
nenainštaluje sa. Každú appku schvaľuje pri zaradení človek, robot ju skontroluje a podpíše, rovnako aj jej ďalšie vydania,
vždy z toho istého repozitára. Appky sú od svojich autorov, každá s vlastnou licenciou, a za ich správanie zodpovedajú oni.

Niečo nefunguje? [Napíšte hlásenie](https://github.com/misko903/pocketbook-market/issues) a priložte
`applications/market/data/market.log` z čítačky.

Market nevytvoril, neschválil ani nepodporuje PocketBook. Licencia GPL-3.0, časti od iných autorov majú licencie
v `third_party/`. Poznámky pre vývojárov sú po anglicky v [docs/development.md](docs/development.md).
Ikona Brogue je „Brogue CE“ zo sady [Arcticons](https://github.com/Arcticons-Team/Arcticons), CC BY-SA 4.0, s orezaným okrajom.
