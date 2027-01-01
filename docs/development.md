# Development of the market and its catalogue

## An application of somebody else
The author fills in the form "Add an application". `.github/workflows/appka.yml` checks the package
(`tools/propose_app.py`) and writes the result under the form. The label `approved`, given by the owner of the repository,
puts the application into the branch `novy-katalog`, where the daily check puts new versions too, and into its list
`catalog/approved.json` (`tools/approve_app.py`), closes the form and starts the robot. The robot offers the application to
the markets since 0.6.9 at once; the older ones get it after the catalogue is signed and `main` moved to that branch. The icon comes from the link in the form,
else from the package, else it is drawn by the category. A package with one program and nothing but documents
around it gets `launcher`, the script of the market that firmware 6.11 needs; a program with other files only up to
firmware 6.10, unless the author starts it from such a script. The description is in English only; translations and a better
icon can be added to that branch later, the robot takes them over. Only the owner decides what is in `approved.json`.
To withdraw an application that is not signed yet, take it out of that list.

## Adding or changing an application
Whenever a catalogue is prepared, go through the open issues first. What they say about an application in it (a model or
firmware where it fails, a mistake in the texts) belongs in `catalog/apps`; then close those issues.
The catalogue only says whether an application runs and on which model and firmware. A fault of somebody else's
application is a matter for its author: report it in that repository, with the consent of the owner, and link it in ours.

1. Edit `catalog/apps/<id>.json` and add the icon `catalog/icons/<id>.png` (100 × 100 points, gray). An application that
   has an icon of its own keeps it; otherwise draw one with lines as thick as in the menu of PocketBook
   (`tools/make_app_icons.py`). Pictures of the application are optional: `catalog/shots/<id>-1.png` to `-9.png`, upright
   and at most 2000 points. The next step makes the `.mkp` files from them. Only applications with a licence that allows
   distribution belong in the catalogue. In `tested` name only models on which somebody has really run the application.
   `languages` are the two-letter codes of the languages its texts are in, looked up in its source or package.
2. `cmake -B build && cmake --build build && python tools/build_catalog.py` downloads the packages, fills in their sizes
   and SHA-256 and checks them with the same code as on the reader.
   Fields of a build: `to` is the folder the package belongs in, `from` picks only one folder (with `/` at the end) or one
   file of the package. A package may be a zip or a tar.gz, `kind` is `zip` for both. Do not add a new `kind`: old
   versions of the market would refuse the whole catalogue.
   The group in the menu of the reader follows from the category: `games` go to Games, `library` and `audio` to Services,
   the others to General. The field `menu_group` of an application sets another one: `general`, `services` or `games`.
   Services is for applications that work with an online service or a server.
   `section` is the category people see in the market and on the web page: `games`, `library`, `readers`, `news`, `stats`,
   `audio`, `files`, `notes` or `tools` (`SECTIONS` in `src/core/catalog.h`). Keep `category` at one of its old values
   (`games`, `library`, `reading`, `audio`, `tools`): markets before 0.8.0 know only those and would leave an application
   with another one out of their lists. Without a `section` the market derives it from the `category`.
   With "Sort apps from the market in the menu" on, the market makes groups of its own instead, only three so that the menu
   stays short: Reading (`library`, `readers`, `news`, `stats`), Audio and Tools (`tools`, `files`, `notes`), see
   `MENU_SECTIONS`; games stay in Games. The code is `arrangeOwnGroups` in `src/core/desktop.h`, its memory
   `data/menu_groups.json`. Rules
   that keep this safe: off until switched on; groups are only added at the end, and only for entries of applications the
   market has installed; the market itself and everything of the firmware stay where they are; a menu with an unknown
   `version` is left alone. A firmware update may put the original menu back: the market then adds the entries of the
   installed applications again and asks before it makes its groups. Tried on a PB634 (menu version 7).
   The catalogue gets the number year.month.order, such as 2026.12.7. The order grows after each signed catalogue.
3. `pwsh tools/sign_catalog.ps1` signs the catalogue. The private key belongs neither in the repository nor on GitHub.
4. `catalog.json` and `catalog.json.minisig` always go to the branch `main` together. Readers take them from there and
   refuse a catalogue without its signature.

## Releasing the market
Write the release notes in English. The tag `vX.Y.Z` starts `.github/workflows/release.yml`, which adds
`market-pocketbook.zip` to the release. It is one package for all readers: it holds the programs for both kinds of
processors and `assets/market.sh` picks the right one at the start. The robot then offers the new version to the readers,
see below. With the next signed catalogue also change the version and the address (the same in both builds) in
`catalog/apps/market.json`.

## Reviews of users
The market opens the forms "It works for me" (label `works`) and "Comment" (label `comment`). `.github/workflows/feedback.yml`
runs `tools/feedback.py` after each change of such a form and writes `feedback.json` into the branch `feedback`; readers
take it together with the catalogue. A confirmation counts by itself, once for each account, application and model. A text
is shown only after the owner gives its form the label `approved`; an edit takes the label away again. Removing the label
hides the text, and closing a form as "not planned" takes its confirmation out. Finished forms are closed by the robot, so
the open ones wait for the owner. The file is not signed: it can show a text or "tested", never change what gets installed.

The market also sends "It works on my reader" itself, without an account: the application, its version, the model, the
firmware and a hash that lets it count once (`confirmation` in `src/core/view.h`) go to a public topic of
[ntfy.sh](https://ntfy.sh), which keeps them for 12 hours. The workflow collects them every half an hour into `votes.json`
in the branch `feedback`, with the firmware and the version of the application. Anybody can send there, so the robot checks the values and takes over at most five new ones for
an application and model at a time. The reader can take its
confirmation back; only it knows the key of which the public identifier is a hash. To remove false ones, delete them from `votes.json` once the topic has forgotten them.

The stars (1 to 5) go the same way since 0.7.0, as messages with `format` 2 that an older robot leaves out
(`rating` in `src/core/view.h`). The workflow keeps them in `stars.json` in the branch `feedback`, one for each reader and
application, and writes only their numbers into `feedback.json`. A reader can change its stars or take them back; the same limit
of five new ones at a time holds. To remove false ones, delete them from `stars.json`. The workflow has to be in `main` before a
market with the stars is released, otherwise nobody collects them.

Confirmations that came another way, such as on Reddit, go into `catalog/confirmed.json` (application, model, number of users).
They need no signature: the readers show them together with those from the forms.

## Downloads, release notes and the web page

`.github/workflows/stats.yml` runs once a day, after a change of the catalogue and after the robot has published new versions:

- `tools/stats.py` adds up the downloads of the packages as GitHub counts them, takes the release notes of the offered versions
  as plain text, and writes `stats.json` into the branch `stats`. Readers fetch it with the catalogue (since 0.6.3) for the
  list "Most downloaded" and for the text at an update. It is not signed and is only shown. Our own news
  (`catalog/news/<id>.json`) go before the notes of the author.
- `tools/make_site.py` makes the web page from the catalogue, `own.json`, `feedback.json`, `stats.json` and `tools/site.html`.
  It is put on GitHub Pages when Settings, Pages, Source is "GitHub Actions"; without that only this step is left out.
  To look at it: `python3 tools/make_site.py <folder with those files, may be empty> /tmp/site`

## New versions without a signature
The owner approves an application once, when it comes into the catalogue. A robot brings its new versions: the release on GitHub
is the approval. `.github/workflows/own-updates.yml` runs every half an hour and after a release of the market, checks the
packages with the code of the market and signs `own.json` with a key of its own into the branch `own-updates`. The market
takes from it only the version, the news, the address, the size and the SHA-256 (`addOwnUpdates` in `src/core/catalog.h`).
Which files belong to the application, its entry in the menu and the firmware it is for stay as a person signed them.
- `apps`: the market, Brogue, Knihovníček and Checkers and their repositories (`OWN` in `src/core/catalog.cpp`), since 0.5.5.
- `others`: all the other applications, since 0.6.1. The package must be a release of the same repository as in the signed
  catalogue, otherwise the reader leaves the entry out.
- `added`: whole applications from `catalog/approved.json` of the branch `novy-katalog` that wait for the signature, since
  0.6.9. All their packages must be releases of the repository named as `source`; the reader leaves out one whose id,
  program or entry in the menu belongs to another application. So whoever controls the GitHub account of the owner can
  add an application, but not change what a signed one is.
- `dates`: since when the catalogue has each application and its version, for the list "What is new", since 0.6.1. The robot
  keeps them itself; `catalog/dates.json` only holds those from the time before.
- `refused`: versions that did not pass the check. The reader keeps the older one, and the daily check
  (`.github/workflows/updates.yml`) opens an issue about them and about packages that have got another name. Those need a
  change in `catalog/apps` and a signature.
- To stop an application, take it out of `catalog/apps` and sign the catalogue.
- An application whose address is not a release on GitHub still gets its new versions with a signature.
- News are optional: put the file `catalog/news/<id>.json` into `main`, with the field `version` and the texts by language.
  Best before the release; news written later are added to the published version by the next run of the robot.
- When the files of the package or the entries of the menu change, a new signed catalogue is needed too.
- The market reads the installed version from the programs, so they must hold it as a string of its own: `0.3.10` or
  `v0.8.1` (`Installer::versionInFiles`).
- The key of the robot is 32 random bytes in the repository secret `ROBOT_KEY`. PowerShell 7 makes it with
  `[Convert]::ToBase64String([Security.Cryptography.RandomNumberGenerator]::GetBytes(32)) | gh secret set ROBOT_KEY --repo misko903/pocketbook-market`.
  A manual run of "Own updates" with the option `public` prints its public part, which belongs in
  `src/core/robot_key.inc`. If the key may have leaked, do the same again and release a market with the new public key.
- A market that does not know one of the applications in `own.json` refuses the whole file. After adding one to `OWN`
  release the market first and put that version into the signed catalogue, before the robot offers the new application.
  Checkers are known since 0.5.9.
- Older versions of the market do not know the robot and get new versions with the next signed catalogue.

## Building
- Tests: `cmake -B build && cmake --build build && ./build/tests`
- The screens on a computer: `tools/simulator/build.sh`
- Building for the reader: `.github/workflows/build.yml`. PocketBook has not published an SDK for RK3566: it is built with
  the common compiler `g++-arm-linux-gnueabihf` by `cmake/rk3566.cmake`, with the headers of SDK-B288. The script
  `tools/build_rk3566.sh` runs in a container with Ubuntu 22.04, so that the program needs no glibc newer than 2.34.
- The plan: [docs/superpowers/plans/2026-12-24-first-version.md](superpowers/plans/2026-12-24-first-version.md)
