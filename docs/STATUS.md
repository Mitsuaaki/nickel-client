# Current state and how to continue

Read this file before changing anything. It says what works, what is broken, what was tried, and how a change is
checked. Update it in the same commit as the change it describes (a short line, no history or dates in the code).

## Rules that keep the client working

1. **Change only what the task needs.** Do not rewrite, reformat, rename or "clean up" a module that is not part of
   the task: most regressions in this repository came from broad rewrites of working code. One feature per commit.
2. **Before touching a module, read its code and its callers** (`grep` the function names). Shared code
   (`native/menu.cpp`, `native/game_inventory.hpp`, `native/runtime/*`, the packet hooks) serves many modules: a fix
   there is checked against every user of it.
3. **Never guess a game address, offset, vtable slot or packet layout.** Each one belongs to the supported build
   (Minecraft 1.26.70.3); hooks check the function bytes and refuse to install otherwise. Find a new one with a
   disassembler and the existing patterns in `native/game_*.hpp`, not by trying values in game.
4. **Never craft packets the server must trust** (unsigned chat packet 361, fake inventory transactions, movement the
   server corrects). Use the game's own functions; `docs/architecture/hooks.md` says how.
5. Disabler, Spoofer and Edition Faker stay without a real server bypass.
6. A change is done only after the checks below. Say plainly what was tested in game and what was not.

## Checks for every change

```powershell
cmake --build build --config Release                     # or the build script used for dist/
ctest --test-dir build -C Release --output-on-failure    # 48 tests, all must pass
python tools/sync_catalog.py --check                     # catalogue (native/generated_catalog.hpp <-> ui/catalog.js)
python tools/i18n_build.py --check                       # translations
```

Then in game, on the local test server (`..\ClientTestServer`, PowerNukkitX for 1.26.70, see its `README.md`,
section "Automatic run"):

```powershell
cd ..\ClientTestServer
python -X utf8 tools\autotest.py --modules <the modules you changed>     # copy already started, Nickel loaded, joined
python -X utf8 tools\bench.py --modules <ids>                           # does all of that itself (not finished, see below)
```

`autotest.py` plays each module's test with the module off then on, with the game window in the background, and writes
`results\report-<date>.md`: verdicts BROKEN / NO EFFECT SEEN / EFFECT at the top, then what the server measured and
what the picture showed for each module. Run it on the changed modules before and after a change and compare.

## State on 1.26.70 (branch master, 14/12/2026)

### Checked in game with the bench (game in the background, reports `..\ClientTestServer\results\report-20261214-0905.md` and `-0854.md`)

Velocity (knockback 1.4 -> 0 blocks), High Jump (0.75 -> 1.84), Kill Aura (hits landed once the pause screen was
gone), Nuker (98-147 blocks), Auto Totem (totem in the offhand 150-600 ms after a pop), Timer at 40 TPS (40 -> 56
packets/s), ESP, Coordinates, Full Bright, Armor HUD (with armour on). Fast Bow shows no server effect, as expected.
Earlier, by hand on the test server: Chest Stealer, Kill Aura teams/bot filters, Criticals (Jump mode), Air Jump,
Inventory HUD, Auto Eat, Anti AFK, loading through LeviLauncher's 1.26.70.3.

### Fixed in this working tree, built (dist\Nickel-fix-1214j, 48/48 tests), NOT checked in game yet

- **Speed**: wrote the setting over the game's computed speed, so the default 0.1 (= normal walking speed) removed the
  sprint bonus: Speed on was slower than sprinting (bench: 5.61 -> 4.32 b/s). Now the setting replaces only the base
  speed and the sprint / effect factor the game applied is kept (`native/movement/speed_and_sprint.hpp`). Check with
  the bench (`speed` is set to 0.2 there): top speed ON must be above OFF.
- From the earlier audit passes (code read, built, unit-tested): Auto Mace (one hit per fall, works with the HUD
  hidden), Auto Block (no placement on doors and chests), Auto Lava, Insta Break (waits for the server's block update),
  Chest Stealer session reset, inventory scheduler (Auto Totem Spoof), Flight off restores abilities, No Fall Glide,
  Blink / Fake Lag real-position box follows the release, menu (typed values, Escape, Click Gui key, menu when game
  features are refused), settings hidden unless their whole parent chain is on, configs (empty lists kept,
  `module-preferences.ini` in UTF-16 with BOM), `.help` and unknown dot commands stay local, per-frame list parsing
  cached (Path Finder, ESP, Nuker, Spammer, Anti Debuff, Auto Tool, transfers).
- Test copies only (`NICKEL_DEV_MODULES=1`): the bench's game-side drive (`native/dev_drive.hpp`, `do:` words of
  `port70-set`), the pause screen closed and the focus loss hidden during a run, range settings set as `low:high`.

### Known broken or limited

| Module | State and next step |
| --- | --- |
| Quick Totem | Probably works: the earlier "failure" came from the test, whose keys did not reach Nickel (it reads window key messages; the bench's keys go through GameInput). Check by hand: open the inventory, press the Equip Key (set one first). |
| Anti Debuff | Works on screen (nausea, darkness and blindness gone in `results\shots\anti_debuff-*.png`), but the bench cannot see it yet (the effect moves). |
| Spammer | Messages are not sent on servers that sign chat. Needs the game's own chat send (the function the chat screen calls, 0x15ea060 on 1.26.70.3, to confirm in a disassembler), not the crafted TextPacket of `SendChat` (`native/game_packets.hpp`). |
| Fast Bow | Local only: servers compute arrow power themselves. Its description says so. |
| Criticals Packet mode | No critical on PowerNukkitX (server-side check). Jump mode works. |
| Pack Switcher | Low priority (owner's call): only the global pack list is switched, not server/world pack stacks. |
| Step and most of the 196 modules | Not run through the bench yet: that full run is the next step (about 2 hours). |
| Sus Chunk Finder | Removed from the catalogue; `game_sus.hpp` remains unused. |

### What to do next, in order

1. Finish `..\ClientTestServer\tools\bench.py` (one command: server, game copy with the join link, Nickel, one
   click on the game's "unknown external server" question, then autotest). Last run: the copy restarted 2 s after
   the old one closed and quit at once; a wait and three retries were added and are not tested. Meanwhile, start the
   copy by hand (`build\ingame\port70_run.ps1 -Connect 127.0.0.1:19132`, then `-Dist <dist> -Load <pid>`, click
   Continue) and run `autotest.py`.
2. Check the Speed fix and the "fixed, not checked" list above with `autotest.py --modules ...`.
3. Full run (`autotest.py` with no module list). For every NO EFFECT SEEN: first decide whether the scenario can
   show the module (give it settings or steps in the `MODULE` table of `autotest.py`, as done for Timer, Speed,
   Kill Aura, Reach, Armor HUD, Anti Debuff), and only then read the module's code. For every BROKEN: read
   `overlay.log` of the dist used (`dist\<dist>\data\runtime\<hash>\overlay.log`).
4. Fix modules one at a time, rerun the bench on each, update this file.
5. Commit and push only after that check; releases and Discord posts only with the owner's agreement.

Bench lessons that cost time (do not redo them):
- Keys injected through GameInput do nothing while the game window is in the background; use the `do:` words.
- In the background the game opened its pause screen, which blocks Kill Aura and hides the picture: fixed in Nickel.
- Timed server events (bot pearls, totems, effect cycles) and moving bots must not count as module effects: the report
  compares only measured lines (with a 15 % tolerance) and pixels that follow the on/off switches.
- Defaults that equal vanilla (Timer 20 TPS, Speed 0.1, Kill Aura / Reach 3 blocks) show nothing: set them in `MODULE`.

## Where things are

- Architecture and hooks: `docs/architecture/*.md`. Module catalogue: `native/generated_catalog.hpp` and
  `ui/catalog.js` (edit through `tools/sync_catalog.py`). Menu: `native/menu.cpp`. Features: `native/game_*.hpp`,
  movement in `native/movement/`, players and inventory in `native/player/`, runtime glue in `native/runtime/`.
- Test server: `..\ClientTestServer` (server, plugins, `tools\autotest.py`, `results\`). The isolated game copy for
  tests: `build\ingame\port70_run.ps1` (own data folder, `NICKEL_DEV_MODULES=1` lets the autotest switch modules).
- Releases and the website are published only with the owner's explicit agreement.
