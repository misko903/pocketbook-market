# A market for PocketBook: plan of the first version

> Carried out in one session (superpowers:executing-plans), the test before the code.

**Goal:** an application for readers with firmware 6.x (first the PB634 and others with Allwinner B288/B300) that installs,
updates and removes the applications of others from a signed catalogue.

**Architecture:** `src/core` is plain C++14 without InkView and without network, tested on a computer. `src/net` is libcurl,
`src/ui` is InkView. Signatures, SHA-256, HTTP, translations and icons come from Knihovníček (GPL-3.0), miniz (MIT) reads ZIP.

**Design:** https://claude.ai/artifact/HVmyd68cGFYG4fKEScE7Hy (approved on 24 December 2026)

## Common limits

- C++14, SDK-B288 from the branch 6.5, soft-float. RK3566 only in the second version, the format of the catalogue knows it already.
- Working name `market`; the owner chooses the name, so it is in one place (`src/core/brand.h`).
- Languages sk, cs, en. The texts call the market unofficial, without the logo of PocketBook.
- The private key is never in the repository or on GitHub. The owner signs.
- It writes only to `applications/`, `system/<folder of the application>/`, its own `applications/market/` and `view.json`.

## What to watch out for (each has a test)

1. The power fails in the middle of an installation: after the start there is the old or the new version, never a mixture.
2. A ZIP with a path `../` or with a target in a system folder: refuse the whole package.
3. Two applications want the same file (FAT does not tell the case of letters): do not install the second one.
4. An application has updated itself meanwhile: do not offer an "update" to an older version.
5. `view.json` has an unexpected form: write nothing into it, the application is installed without an icon.

## Format of the catalogue (`catalog.json` + `catalog.json.minisig`)

`{"format":1,"serial":N,"apps":[…]}`; the signed comment is `market catalog N`, a lower serial is refused.
Application: `id, version, category, license, author, source, name{}, summary{}, description{}, main, data[], tested[], menu[], builds[]`.
Build: `platform (allwinner|rk3566), min_firmware, max_firmware, url, size, sha256, kind (zip|file), to, launcher, program`.
`to` is where the content is unpacked (`applications/` or empty = the root of the storage).
`launcher: true` = the program goes to `applications/<id>/` and the market makes a start script for firmware 6.11. In a zip `program` gives the name of the program.

Settings of an application (`data`) may be only in `system/config/` or in its own folder in `applications/`.

## Tasks

- [x] **1. Catalogue** `core/catalog.{h,cpp}`: `openCatalog(json, minisig, keys, minSerial, out)`, `parseFirmware("U634.6.10.3425")`, `compareVersions`, `compatibility(app, device)` → Tested / Likely / No + the reason. Tests: a wrong signature, an older serial, an unknown platform, bad paths, PB634 with 6.10.
- [x] **2. Package** `core/package.{h,cpp}`: `readPackage(data, build, id, files, err)` over miniz. Tests: `../`, an absolute path, `\\`, a foreign system folder, a wrong hash, too much content, launcher.
- [x] **3. Installation** `core/installer.{h,cpp}`: `install`, `remove(keepData)`, `recover`, `state`. A journal, a backup, the record `installed.json`. Tests: a failure after each step, a conflict of files, remains of the old version, an application that updated itself.
- [x] **4. Menu** `core/desktop.{h,cpp}`: `addMenuEntries`, `removeMenuEntries`. Tests: adding, adding again, removing, a damaged file.
- [x] **5. Screens** `ui/`: a list by categories, details, settings, progress that can be cancelled.
- [x] **6. Build** `cmake/device.cmake`, GitHub Actions, a check of the ABI and the symbols.
- [x] **7. Catalogue of applications** `catalog/apps/*.json` + `tools/build_catalog.py` (downloads the releases, computes the hashes, checks the package with the same code) + `tools/sign_catalog.ps1`.
- [ ] **8. Trial on the PB634** by the owner: installing, starting, updating and removing every application of the catalogue.
