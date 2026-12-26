# Development of the market and its catalogue

## An application of somebody else
The author fills in the form "Add an application". `.github/workflows/appka.yml` checks the package
(`tools/propose_app.py`) and writes the result under the form. The label `approved`, given by the owner of the repository,
puts the application into the branch `novy-katalog`, where the daily check puts new versions too. Then the catalogue has
to be signed and `main` moved to that branch, which closes the form by itself. The icon comes from the link in the form,
else from the package, else it is drawn by the category. The description is in English only; translations and a better
icon can be added before signing.

## Adding or changing an application
1. Edit `catalog/apps/<id>.json` and add the icon `catalog/icons/<id>.png` (100 × 100 points, gray). An application that
   has an icon of its own keeps it; otherwise draw one with lines as thick as in the menu of PocketBook
   (`tools/make_app_icons.py`). Pictures of the application are optional: `catalog/shots/<id>-1.png` to `-9.png`, upright
   and at most 2000 points. The next step makes the `.mkp` files from them. Only applications with a licence that allows
   distribution belong in the catalogue. In `tested` name only models on which somebody has really run the application.
2. `cmake -B build && cmake --build build && python tools/build_catalog.py` downloads the packages, fills in their sizes
   and SHA-256 and checks them with the same code as on the reader.
   Fields of a build: `to` is the folder the package belongs in, `from` picks only one folder (with `/` at the end) or one
   file of the package. A package may be a zip or a tar.gz, `kind` is `zip` for both. Do not add a new `kind`: old
   versions of the market would refuse the whole catalogue.
   The group in the menu of the reader follows from the category: `games` go to Games, `library` and `audio` to Services,
   the others to General. The field `menu_group` of an application sets another one: `general`, `services` or `games`.
   Services is for applications that work with an online service or a server.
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

## Own applications without a signature
A robot publishes the new versions of the market, Brogue and Knihovníček by itself; the release on GitHub is the approval.
`.github/workflows/own-updates.yml` runs every half an hour and after a release of the market, checks the package and signs
`own.json` with a key of its own into the branch `own-updates`. The market takes from it, since 0.5.5, only the version, the
news, the address, the size and the SHA-256, and only for these three applications and their repositories (`OWN` in
`src/core/catalog.cpp`). Everything else, new applications and those of others included, still goes through the signed
catalogue.
- News are optional: before the release put the file `catalog/news/<id>.json` into `main`, with the field `version` and
  the texts by language.
- When the files of the package or the entries of the menu change, a new signed catalogue is needed too.
- The market reads the installed version from the programs, so they must hold it as a string of its own: `0.3.10` or
  `v0.8.1` (`Installer::versionInFiles`).
- The key of the robot is 32 random bytes in the repository secret `ROBOT_KEY`. PowerShell 7 makes it with
  `[Convert]::ToBase64String([Security.Cryptography.RandomNumberGenerator]::GetBytes(32)) | gh secret set ROBOT_KEY --repo misko903/pocketbook-market`.
  A manual run of "Own updates" with the option `public` prints its public part, which belongs in
  `src/core/robot_key.inc`. If the key may have leaked, do the same again and release a market with the new public key.
- Older versions of the market do not know the robot and get new versions with the next signed catalogue.

## Building
- Tests: `cmake -B build && cmake --build build && ./build/tests`
- The screens on a computer: `tools/simulator/build.sh`
- Building for the reader: `.github/workflows/build.yml`. PocketBook has not published an SDK for RK3566: it is built with
  the common compiler `g++-arm-linux-gnueabihf` by `cmake/rk3566.cmake`, with the headers of SDK-B288. The script
  `tools/build_rk3566.sh` runs in a container with Ubuntu 22.04, so that the program needs no glibc newer than 2.34.
- The plan: [docs/superpowers/plans/2026-12-24-first-version.md](superpowers/plans/2026-12-24-first-version.md)
