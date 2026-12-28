# Current state and how to continue

## Edition Faker

Utility > Edition Faker offers Android, iOS, Windows, Xbox, PlayStation and
Nintendo Switch. Reconnect after choosing a platform. Native integration is
limited to the verified Bedrock 1.26.71.1 build. The device model uses the
existing login string hook. Account identity, signing and server permissions
remain unchanged.

Touch Input works on each platform. Switch Interaction Mode between Crosshair
and Touch while playing. A miss in the air skips the local hand animation.
Smooth Stick eases keyboard starts and turns over 120 ms and stops on release.
Tap to Crouch uses left Shift. Both optional controls default to off.

## Full Bright

Visuals > Full Bright defaults to Combined for existing profiles. Game light
keeps the light textures active alongside the optional Vibrant Visuals effect.
Shadows only brightens dark pixels before Nickel draws the HUD. Setting
intensity to zero disables both paths. See [Rendering](architecture/rendering.md).

## True Sight

Visuals > True Sight > Player visibility controls the appearance of
invisible players. At 0% the player stays hidden, 1–99% draws a translucent
silhouette, and 100% shows the normal model. Existing profiles default
to 100%. Players Only still controls whether the module reveals mobs.

## Spoofer

Utility > Spoofer now supplies native DeviceId, SelfSignedId and full-width
ClientRandomId inputs before the game signs login data. Every connection setup
generates a fresh immutable profile; repeated serialization retains that profile.
The guest UUID changes only for a server-permitted guest session. Microsoft
account UUID and XUID remain native. No platform or input-mode feature is added.

The existing guest-name string hook is shared with the spoofer, so enabling
either feature first does not install a second hook or recheck patched bytes as
original code. Status and current generated IDs are shown in the module menu.
Run login_ids_checks and the guest checks. A live rejoin is still required to
verify the server-observed values for this commit.

Release build, all 62 offline checks and the launcher payload self-check pass.
The existing platform module and packet dispatcher retain their prior behavior.

## Look of the menu

Every window, card, button and HUD background has square corners, the panel colours and the theme's colour (`Acc`, `AccDeep`).
Hover help is always `UiTip` (native/menu.cpp), never an ImGui tooltip: it wraps, follows the theme, and is never drawn
smaller than at scale 1. A text cut by its row shows in full on hover. The offline preview takes the pointer from
`NICKEL_REVIEW_MOUSE=XxY`, so a hover can be photographed.

## Accounts and guest sessions

The title-screen Xbox account entry and F4 open explicit account actions outside
worlds. The launcher can also open Xbox. The optional sign-out row in the launcher requires confirmation with Minecraft closed.
Only the verified 1.26.71.1 menu is supported. Server authentication is unchanged.
See [accounts.md](accounts.md).

The key press that opens the Xbox panel also reaches it as a window message. `Shortcuts` owns F4 on the title screens, and the
panel ignores that message there; before, the first F4 after a start opened and closed it. The log names why it closed.

Guest servers is off by default and selects native self-signed authentication
only after fresh permission from the exact selected server. The 1.26.71.1
adapter preserves native signing and normal server validation. It fills an
empty self-signed player name from the active profile before signing, and
uses the numeric peer for loopback discovery. Read
[guest-sessions.md](guest-sessions.md) before changing its discovery or identity
hooks. Run the account, guest and HTTPS checks. Profile-menu tests can use a
locally supplied verified UI bundle without including it in the repository.

Read this file before changing anything. It says what works, what is broken, what was tried, and how a change is
checked. Update it in the same commit as the change it describes (a short line, no history or dates in the code).

## Crit Helper

Combat > Crit Helper times a requested attack on the current target. Hold
Space to align the opening hit with a manual jump. Extra wait limits how
long to wait for descent after recovery (200 ms by default). Players Only
filters targets and Show timing displays the current decision.

A repeat attack waits at least 550 ms and respects the live hurt timer.
A new click refreshes the pending input without extending the wait for
descent. Losing the target, switching items or leaving gameplay cancels
the pending click. Sprint can pause briefly around the hit and resume if
forward is still held. Criticals yields while Crit Helper is active.
A single click can survive 550 ms of recovery and the full 250 ms maximum
extra wait, with one tick of scheduling margin. Auto Sword runs before Crit
Helper records the item. Switching slots by hand still cancels a queued hit.

## Rules that keep the client working

1. **Change only what the task needs.** Do not rewrite, reformat, rename or "clean up" a module that is not part of
   the task: most regressions in this repository came from broad rewrites of working code. One feature per commit.
2. **Before touching a module, read its code and its callers** (`grep` the function names). Shared code
   (`native/menu.cpp`, `native/game_inventory.hpp`, `native/runtime/*`, the packet hooks) serves many modules: a fix
   there is checked against every user of it.
3. **Never guess a game address, offset, vtable slot or packet layout.** Each one belongs to the supported build
   (Minecraft 1.26.70.3, and 1.26.71.1 which carries the same addresses over); hooks check the function bytes and refuse to install otherwise. Find a new one with a
   disassembler and the existing patterns in `native/game_*.hpp`, not by trying values in game.
4. **Never craft packets the server must trust** (unsigned chat packet 361, fake inventory transactions, movement the
   server corrects). Use the game's own functions; `docs/architecture/hooks.md` says how.
5. Disabler, Spoofer and Edition Faker stay without a real server bypass.
6. A change is done only after the checks below. Say plainly what was tested in game and what was not.

## Checks for every change

```powershell
cmake --build build --config Release                     # or the build script used for dist/
ctest --test-dir build -C Release --output-on-failure    # 66 with renderer tests enabled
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

## Inventory Tweaks

The Player module is opt-in. The Actions and Shortcuts tabs share one binding
table. Shift + left drag transfers the visited stacks. Ctrl + Shift + left
click transfers matching stacks from the pointed side. Alt + Shift + left
drag previews a rectangle and transfers on release. Ordinary right click is
free. Ctrl highlights exact matches. The counter, progress and warnings sit
below the hotbar, with a top or side fallback when space is tight. Alt + left
click pins slots for the tweaker. Backpack pins belong to the current
configuration. Chest pins survive focus loss, menu pauses and redraws of the
same open container. A new window or game session clears them. A rectangle
remembers each cell when first selected, including empty cells. Releasing
rechecks the selected stacks before any move. A change to an item, its
tags or its count cancels the selection. Each move still checks its source.

Shift + wheel moves one item, Ctrl + wheel a stack. Up stores in the chest
and down takes into the pack. Scrolling in reverse pulls the matching item
from the opposite side. A one-item split requires a known limit and a plain
stack. G deposits only item kinds already in the chest, R fills incomplete
stacks in the pack. Middle click sorts the pointed side, excluding the
hotbar. Keys 1 through 9 swap with the hotbar and F equips supported
offhand items. Ctrl + Shift + Q targets exact copies on the hovered side
and keeps the configured hold threshold. Chest drops stage one stack at a
time in an empty unlocked player slot without merging. Require the original
chest slot to be empty and the staged contents and count to match before
calling the player inventory drop routine. An interruption leaves a staged
item with the player. Moving off the original
cell or releasing before the hold ends cancels the drop. Dispatched operations
are requests to the game, not server acknowledgements.

Only verified 27/54-slot storage windows or a 3x9 inventory with a distinct
hotbar qualify. A missing hovered control requires the other eight cell centres
on its baseline and a complete aligned row. An incomplete frame suspends a sweep
for up to 220 ms. Resume only on the same live container and layout. A changed
source is skipped during a sweep. Fixed swaps and drops still cancel on change.
Unsupported windows, merchant screens, focus loss and stale geometry cancel
the gesture. Reuse an unchanged list of control rectangles
instead of sorting it again. Win32 and GameInput share physical button
ownership. Keep fast click/release pairs and wheel notches in order. Never
defer drop confirmation behind a transfer. Every dispatch re-reads the
current window, source and any fixed target. Back off according to measured
latency, bounded by the configured minimum and 250 ms.

`inventory_tweaks_checks` covers gesture state with simulated stacks. The
server bench has no Inventory Tweaks scenario. Seen in game on a 27-slot chest:
drag both ways, wheel for one item and a stack, matching, deposit, sort, pins,
rectangle, drop. Not yet: focus changes, an edit in a shared chest.
## Background FPS

Utility > Background FPS defaults to 10 FPS and accepts 1–60. Present and Present1
apply the same cap when the root window is minimized or another window has
focus. Refocusing the restored window ends the wait. Test presents, nonblocking
requests and secondary chains are excluded. Waiting happens outside the render mutex.

## Command binds and module keys

Settings > Keybinds uses the same prefixes as chat. Server commands start with
`/` and local Nickel commands start with the sign chosen in Settings > Chat, `.` by
default; they are saved with `.` in every case. Each row has a key and an optional
paired command. Only the mode dropdown beside a key
opens the Toggle, Hold or Hold Off choices. Toggle alternates paired commands. Hold runs
the first on press and the second on release. Hold Off reverses those edges.
Commands stay in command-bindings.json outside shared profiles. The level tick
discards requests from an older screen or after focus loss. Module holds restore
their previous state without saving the transient value.
An interrupted key press clears the held state. Paired commands advance only on
dispatch, preserving the next command across menu and focus transitions. Newly
assigned module and command keys cannot collide. An older imported module key
takes priority over a private command on the same key.

## Module review after 3.0.0

Every module was read again and played by hand on 1.26.71.1 on the local test server. What changed:

- Auto Anchor and Auto Crystal: picking another slot no longer stops a visible Auto Anchor sequence, which ends on the
  slot picked and has 1500 ms to finish. The game's own click no longer places the glowstone chosen by the module, nor
  the obsidian held while Auto Crystal is about to place a crystal. In game at 800 ms of ping, Ghost Use on and off, slot
  changed or not: charged and detonated each time. Auto Crystal at 150 ms: crystals placed and broken, obsidian kept.
- Hit Select also filters Kill Aura, Trigger Bot, PvP Bot and the packet Auto Clicker, and Auto Sword chooses the sword
  for all of them. Measured with a target that has its hurt time: Kill Aura 34 hits sent and 7 landed before, 10 and 9
  now; Trigger Bot 45 and 10, then 9 and 9; Auto Clicker 37 and 5, then 9 and 5. Auto Sword keeps a mace, or a weapon as
  strong as the best sword. Auto 360 gives the rotation back after its turn. Auto Clicker > Inventory should click again in
  the player's inventory (not seen in game yet). The panel says when another module pauses Auto Sword, Crit Helper,
  Criticals or Auto MLG.
- Fast Stop keeps the speed of an elytra glide and the walk of Path Finder, PvP Bot and Inventory Move. No Fall leaves an
  elytra flight alone, so it no longer closes the wings, and takes stairs for ground. Path Finder does not eat while the
  crosshair is on a chest, a door or another block that a right click uses. In game: glide with No Fall at 11.2 b/s down
  to the landing, Inventory Move 4.3 b/s and stopped at the release, knockback still removed by Fast Stop. No Fall
  Packet still takes damage on the test server; Glide does not.
- Auto Armor keeps a worn elytra. Auto Tool keeps a slot picked by the player while mining. Replenish takes a stack only
  when it is at least twice as large, and never mixes items that carry data with plain ones. Fast Use delays stop at
  200 ms, the game's own interval: a longer one changed nothing. In game: full armor in 4.3 s, elytra kept, tools chosen
  and given back, 5 to 64, 3 to 64 and 2 to 16 items.
- Zoom > Sensitivity slows the mouse through Nickel's own look factor. The game option it used to write does not change
  the sensitivity in game, and a crash while zoomed left the changed value in the game's settings.
- HUD elements keep their place when the size of the window changes: the share of the free space they were given, counted
  from the size they were placed in. The Module List stays on the screen when its alignment changes.
- Nametags and the health bar of ESP use the predicted health of other players, as Target HUD and Damage Indicators do,
  with a ~ on an estimated number. Players are read first, so more than 512 loaded entities no longer hide one. Base
  Finder places a flat room at its real height. Player Locator names lose their colour codes. A waypoint name cannot
  contain a comma, which separates the saved waypoints. When two highlight modules with different styles are on, the
  panel says that this version of the game draws only one of them.
- Script modules: a cleared key stays cleared, the Hold and Hold Off modes come back at the next start, and a module that
  follows its key by itself no longer offers them. Dot commands still answer while No Packet blocks everything else.
- The menu key types in a text field (search, waypoint form) instead of closing the menu. Item Inspect (V) and the world
  map (M) keep their default keys after a config is loaded, and a key cleared by the player stays cleared. A key that
  is already used says so on the row being edited, also for the two menu keys and for the keys of the MiniMap, Waypoints
  and Pack Switcher windows. Reset all leaves the community page as it is by default.
- Settings > Chat has a switch for the Nickel commands typed in the chat and the sign that starts them: "." by default,
  or any printable sign that is not a letter, a digit, "/" or "|" (`command-prefix` in [menu], saved as a character
  code). Off, every line goes to the game as typed. The chat hook turns the chosen sign into ".", the only form the
  parsers, the scripts and command-bindings.json know (`game_chat_commands.hpp`): a saved bind runs whatever the prefix
  and the switch. Replies, usage lines, bind fields, the Path Finder HUD and the empty Schematics page show the current
  sign. A config saved before both settings existed leaves them as they are, and one without Stream Hide leaves that
  module as it is, so the switch of the launcher stays right. To check in game: another prefix with help,
  goto, schem and a script command, a "." line that then reaches the chat, the switch off, an older bind, an older
  config, Reset all.
- Player Log (Utility, off by default) tells in the chat who joins or leaves the server, also outside the render
  distance. It reads the game's player list once a second on the client level tick, up to 4096 entries (Player List
  stops at 50 names), without the local player and the colour codes. A change is told when two readings in a row show
  it. A list is only learned during its first 5 seconds (world joined, module switched on), and again on a transfer
  between servers, when the list empties and fills or when several players are all replaced between two readings. With
  one other player a transfer cannot be told from a leave and a join, so both are told. The last players who leave are
  told after 8 seconds; more than 8 who are gone at once, with nobody else left, count as a transfer. More than 8
  changes at once give one line with the numbers. Save to File adds every
  change to `%APPDATA%\Nickel\player-log.txt` (date, time, + or -, name, server address or "local world"); at 5 MB the
  file keeps its newest half. The rules are in `game_player_log_rules.hpp`, without game access, and have their own test
  (`player_log_checks`). To check in game: a second player who joins and leaves with the module on, far away and alone
  with you, a join on a server with players already there, a change of world, the file, both modules (Visual Range,
  Player Log) on together.
- The panel of Auto Clicker says how a module key repeats clicks while it is held: the key in Hold mode and the Hold
  setting, which asks for the attack button, off. Right Clicker works the same way with Only When Holding off; its panel
  keeps the hint about the two item lists, because a module shows one hint. To check in game: both clickers with a key
  in Hold mode, clicks while the key is down and none after it is released.
- Path Finder commands typed while the module is off now answer in the chat that it must be turned on first. The answer
  only went to the log until the module had been enabled once.
- Base Finder > Ground outlines draws each flagged chunk as a flat square on its surface, which stays where it is, with
  a light fill, both visible through the ground. The surface is the median height of the highest ground block of 16
  columns, noted while the subchunks are scanned (leaves and barriers do not count, water and lava do). In the Nether,
  which has a ceiling, it is the height of the find. A chunk whose surface is not known is drawn at your feet, as
  before, and Outline Height > Your Feet does that for all of them. To check in game: flat land, a hill and an ocean,
  the Nether, an underground base seen from above, both choices of Outline Height, no hitch while chunks load.
- Custom FOV (Visuals, off by default) sets the field of view in degrees, 30 to 140; the game's own slider ends at 110.
  It works in the hook of Zoom: what the game computes is multiplied by the chosen angle over the angle of the game's
  slider (option #0x2f, read again each frame), so sprint, bow and water still change the view. The result is kept
  between 5 and 150 degrees, and Zoom applies after it. The game builds its projection and its culling from the result,
  so name tags, ESP, waypoints and world lines follow; the hand has a projection of its own and keeps its size. The
  Debug Overlay shows the value with Custom FOV, without Zoom. To check in game: angles above and below the slider,
  sprint, bow, water, Zoom pressed and released, the hand, name tags and ESP on their targets, chunks at the edges of
  the screen, the slider moved while the module is on, the module off again, and in Vibrant Visuals the shadows at the
  edges of the screen (the game reads its slider a second time there, probably for the shadows).
- Auto Lava > Trap First (off by default) puts a full block of the hotbar on each of the four sides of the target's
  feet cell before the lava, one every 50 ms, chosen as Scaffold does (the selected slot first, then the hotbar). A
  side that is not free, holds an entity, has no block to lean on or is out of reach stays open; without a block in
  the hotbar only the lava is placed. The target is looked up again before each block and before the lava. Once it has
  left its cell the sequence stops, the original slot comes back and Auto Lava tries again after Delay, so a target
  that keeps moving costs blocks. A sequence with the trap has 1.5 s instead of 0.75 s. To check in game: a still
  target on flat ground, against a wall and right beside you, a hotbar without blocks, a target that walks away, the
  slot after each case, the server accepting the lava behind the blocks, and Auto Lava with the switch off.
- Nametags has three new switches, off by default. **Enchantments** writes short codes in a column over each equipment
  icon (Pr4, Un3, Me, Sh5): four per item at most, in a fixed order of importance, the first one nearest to the icon.
  An enchantment made for one level has no number, a level above 99 reads 99+, and a code wider than its icon gets a
  smaller font. The codes of an item are read again when the item changes and every 500 ms. **Platform** writes
  "Steve (Windows)" from the game's own player list, read once a second. The number is what the server announces (an
  int32 at +0xb8 of a list node, followed in 1.26.71.1 and 1.26.70.3 from the packet to the list); 0 or an unknown
  one shows nothing. **Effects** writes the names of the visible effects above the tag, three on a line, for mobs too:
  actor metadata 131, eight effects at most, without level or duration, and only if the server sends it. Before
  1.26.70, Platform and Effects show nothing. To check in game: a bot in enchanted armour with a sword (codes, order,
  nothing over the durability bar, the name or the next icon), near, far and at Scale 0.5 and 2; an item changed in
  the hand; platforms the test server announces, 0 and -1 included; effects given, ended and more than three at once;
  a mob with Mobs on; no hitch with many players; the tags unchanged with the three switches off.
- Chest Stealer and Chest Filler work on barrels and shulker boxes. The container model calls a barrel "container_items",
  like a chest, so both asked for a content that was not open. They now look up which of the three the open window
  holds, as Inventory Tweaks does; the container functions of scripts use the same code. To check in game: both modules on
  a chest, a barrel and a shulker box.
- Auto Jump Reset jumps at once when its delay is within one game tick (50 ms). On the next tick the knockback has already
  lifted the player off the ground, so that jump was lost: 2 of 3 with the default delay of 0 to 50 ms, 5 of 5 with 0.
- Auto Eat holds the food until the server has ended the meal, 1600 ms after its start, even when the hunger bar goes up
  sooner. With Fast Eat it left the slot after 0.35 s: the server cancelled the meal and the bar showed food that was
  never eaten, so nothing more was eaten either. To check in game: Auto Eat alone and with Fast Eat, on a server that
  keeps its own eating time.
- Kill Aura with Max Angle at 180 hits every target in range. Right behind the player and at another height the turn and
  the tilt add up to more than 180, so such a target was left alone.
- Kill Aura, Trigger Bot, PvP Bot, Auto Mace and the other modules that share their target filter leave a player or a mob
  alone as soon as it is dead (component `IsDeadFlagComponent`, seen within 50 ms of the death and never on a living
  creature). They used to aim at the body for about a second.
- Effect Display: its icons go away with the module. The game went on drawing the last ones after it was switched off,
  because the request it reads was only written while the module was on.
- The default places of FPS, CPS, Ping and Speedometer are a little higher: on a 16:9 window Speedometer was drawn over
  Coordinates. An element that was moved keeps its place.
- Menu: a click between a module card and its switch opens the card (a strip of 5 units did nothing). A refused key is
  told right under its setting too, because the message at the top of the panel can be out of sight. The styles of ESP
  read "3D" and "2D" (saved as before). Entries typed by the player in a list, such as saved waypoints, are shown whole:
  they were cut at their last colon.
- Colour codes a server puts in the name it gives to a player are no longer drawn as text ("§aSteve") by Nametags without
  Use Displayname, by Nickel Users, Sound ESP and Debug Overlay, and `.follow` finds such a player by the plain name.
- A build without the Xbox account picker says so in the account dialog and offers the Xbox app only: Refresh is gone,
  because no profile can be read. `tools/build_desktop.ps1 -Release` makes the build for the players: it takes the GDK
  from NICKEL_GDK_ROOT or downloads the pinned package, and fails when the finished Nickel.exe has no picker.
- Launcher: Load puts Nickel into every running Minecraft of the Windows session that has none, one after the other, and
  follows each of them. Home says in how many games it is loaded, and that Nickel is no longer drawn when a game whose
  window can be seen had no frame for 10 s (block `Local\NickelOverlay.Frame.<pid>`). A game refused for another client
  in it is told but holds up neither "Loaded" nor Close After Loading. Automatic loading tries a game that is still
  starting three times, 4 s apart. Load and update errors use the language tables. The Stream Hide switch writes the
  in-game setting itself, a load no longer does, and it is on only while both are on. The rules are in
  `desktop/LoadRules.cs` (`tests/launcher_checks`). To check in game: two windows at once, and a visible game behind the
  launcher that must stay "Loaded".
- Updates: a release signed for a channel the launcher does not follow is no update; before, a release launcher spoke of
  an invalid signature while a beta was the published one. The signer takes the channel from the version (`stable`, or
  the word after the `-`). [releasing.md](releasing.md) has the steps.
- Renderer hooks (`native/overlay.cpp`): Nickel goes on drawing when another overlay wipes its jump at Present (RTSS is
  believed to write the original bytes back around each call). A check once a second sees that a jump is gone. After five
  checks without a frame for Present, two for a resize, it logs the module found there and takes Present, Present1,
  ResizeBuffers and ResizeBuffers1 from the swap chain method table. An overlay that put its code over Nickel's jump and
  lets the frames through is left alone, and a frame is drawn once whatever way it comes in. A new swap chain on the same
  window is taken over after 500 ms, and a renderer that restarts keeps its clock, fonts and images.
- `Local\NickelOverlay.Frame.<pid>` tells the launcher when the last frame was handled. GameInput hooks wait about a
  minute for the DLL. Background FPS does not slow frames under `do:focus=1`.
- Stream Hide (DX12): its window is on the screen only while something is drawn and the game is in front, and it comes
  back after a renderer restart. On another renderer the panel says that captures still show Nickel.
- Nickel's own DX12 device falls back to the software adapter, so the DX12 probe tests run in a VM. Five new probe tests:
  hook loss and new swap chain on DX11 and DX12, Stream Hide on DX12. Every probe run without a window or a preview uses
  its own settings folder, never the player's.
- Known limits: a DX12 game that replaces its swap chain without resizing the old one first gets 0x80070005 from Windows,
  because Nickel holds the back buffers between frames. A method table entry that a third program changes again is not
  taken back.
  Still to do: the real RTSS with its OSD (the loss was reproduced with a stand-in only), Stream Hide in a DX12 game.
## Modules that stayed silent, and options that did nothing

Every line was seen in game on the local test server (1.26.71.1) unless it says otherwise.

- Hooks: Auto Jump Reset, Ghost place (Schematics), Blink, Fake Lag, Backtrack Freeze, the Time and FOV lines of Debug
  Overlay, Elytra Fly rockets, `.build` and `mod:useItem` worked only after another module had installed their hook.
  Test such a module alone, on a fresh start of the game. The test words `do:use`, `do:clicks` and `do:slot` install
  the action queue themselves and hide the fault.
- Messages of modules and scripts go to the player's own chat while Notifications is off, its default.
- Scripts: `path.goto` and the like raise an error while Path Finder is off. A module's default key (`key=`) comes back
  when a loaded config does not name one. Scripts read the real keyboard: `do:key` does not reach them.
- PvP Bot: Last Hit, Chase off and Edge Safety work. Combo Jump: 6 jumps in 3 chases on, 0 off, after a player who
  runs at 0.31 blocks a tick. A slower one is caught before the 3.2 blocks it needs.
- Misplace draws the real position box when asked. It does not follow small relative moves of an entity.
- Weapons Only counts swords, axes and the item profiles marked Weapon. A mace needs a profile.
- Auto Lava never takes TNT for its trap. Aimed turns go the short way across north.
- Full Bright also lights the world when the game says Vibrant Visuals but still lights from the usual texture.
- Custom Sky needs Nickel to be loaded before the game has loaded its sky. Otherwise it says so once and the vanilla sky
  comes back.
- Configs: their keys work from the start, the theme follows the config, No Particle keeps its default list.
- A key prompt ends when its panel or tab is left. Field hints are translated. Chinese and Japanese texts wrap.
- Held packets (Backtrack Freeze, Blink, Fake Lag, Knockback Desync): some carry items, and the game stops on them when
  the thread has no item registry. `ReceiveDispatch` lends it. Freeze ran 25 s on end, it used to stop after about 2 s.
- A module that stops on a fault now writes its name and the place in the log (`FaultTraceFilter`).
- Insta Break: when the server puts a block back, it is mined again from the start (obsidian: 5961 ms, stone at once).
- Nuker leaves a block the server put back alone for 2 s. Mine Aura and Auto Tool keep the tool a listed block needs.
- Schematics: Java files give the exact Bedrock block, state by state (`java_blocks.hpp`, all 32366 Java states checked
  against the 1.26.70 mapping). Doors, beds, signs and repeaters come from the level's block palette. WorldEdit, Sponge and
  Litematica files load where they were saved. 44 Java blocks placed by the server: 0 left to place, 44 after a move.
  Turned or mirrored: hanging signs, floor levers, jigsaws, small dripleaves and a few mushroom caps can differ.
- Subtitles, Anchor Fixed: Direction 0 is north. Missing lyrics are asked for again after 30 s when the site failed.
- Elytra Fly "From Inventory" takes rockets from the inventory (slot 20 to the hotbar, 2 used). The test arena puts its
  kit back by itself: test this one outside the arenas.
- Schematics "Restock" brings the blocks from the inventory to an empty hotbar slot, then places them.
- Raw Input Buffer had no effect: a press shorter than a frame was lost in the window without raw input. It now also reads
  the ordinary button messages and shows the press for 20 ms, only to a device that has already clicked. 40 presses
  shorter than a frame: 40 reach the server, 11 to 18 before. 40 presses of 60 ms: 40, none doubled.
- Inventory Tweaks: Sort Side skipped the empty slots of a chest and Quick Deposit stopped when a stack had to be split,
  because a slot the server sent empty reads "count 1, no item". One pin press in three also reached the game, or counted
  twice: the game sees a press up to 16 ms before the message. Both fixed (18 presses out of 18).
- Background FPS (62 to 10 behind, back to 62), Custom Paperdoll and the world map key (Minimap on) work. The test word
  `do:focus=1` turns Background FPS off until `do:focus=0`.
- Notifications shows a toast for a module's own key only, not for a click in the menu.
- Pearl Aimbot turns to the nearest player to the north, and Track follows them across it without a jump.
- Blink both ways held 10 s, Fake Lag Freeze gave a 486 ms gap (Max Freeze 400): no fault.
- `.schem create` and the .mcstructure it writes: 44 blocks saved, 0 left to place once loaded, 44 when turned.
- The Xray fault path and the Subtitles direction still need a test in game.
- Auto Crystal: without Velocity the explosion pushes the player back, the aim leaves the base and the loop stops.
- Rapid Fire: test it with a real mouse button. A button held by `do:key` gives one arrow only.

## Local integration checks (3.2.0)

The local launcher and in-game menu both use version 3.2.0. Keep this build
separate from the 2.8.0-beta test folder and its saved configuration.

The [French test guide](TEST_LOCAL_FR.md) covers the four pull requests and the
additional client changes. Verify these in a disposable world before publishing.

- Inventory Move keeps held directions across the return to gameplay. A direction ends when its key is released or when
  the game sees it held by itself; changing screens or losing focus ends the whole handoff. Path Finder and PvP Bot
  keep walking with the inventory open (`moduleWalkAt`, also respected by Fast Stop).
- Schematics compares wood states within each block family, including axis and
  slab aliases. The material count and overlay use the same test. Optional restock
  uses existing inventory stacks and empty hotbar slots during regular Auto place.
- Fast Use has separate item and rod delays. Consumables and drawn weapons can
  keep normal timing. Both clickers have opt-in controls for held actions.
- Auto Sword selects a hotbar sword on player attacks. Throw Aimbot can use saved
  Trajectories profiles. Block Aim Assist guides manual placement near an exposed
  edge. Base Finder can draw only the ground outlines of matching chunks.
- The renderer skips hidden, minimized and small auxiliary windows during initial
  selection. Reproduction with RTSS and Afterburner is still needed (see the renderer hooks above).
- Account previews use synthetic data. The optional profile button supports a
  verified backup and manual recovery of interrupted writes. Run the menu tests
  on a disposable copy. No account change or installed game edit is needed.
- Live server behavior, the original wood schematic, distant players' platforms
  and compatibility with other launchers remain unverified.

## Open Discord reports · 2.8.0-beta

- The own-process menu probes reproduce a launcher key change and a focus loss followed by a newer hotkey before
  Present. The render loop now follows the stored binding and preserves the order of close and toggle requests.
  Test Left Shift, Right Shift, F8, focus loss and reopening after resize with `--menu-key` on DX11 and DX12.
  These tests do not establish the cause of the two historical missing-HUD reports.
- Sponge offsets are relative to the paste point. Bedrock retains its saved origin when nearby. The importer
  distinguishes same-stem files and maps directional properties. Exercise all mirror and rotation combinations
  with `client_regression_checks`. A user's original schematic is still needed for a direct comparison.
- Auto Block restores a temporary slot on early exits while respecting changes of actor, inventory and selection.
  Air Jump accepts a new down transition when the one-tick press is absent. Neither change proves a server or
  game issue. Test an offline sword placement and a jump before and after damage in a disposable world.
- No new game profile was inferred for LeviLauncher. A recorded jitter near a ledge has no confirmed cause.
  Keep these separate from the reproducible local cases. No live game or server checks on this build.

## Local client checks (2.8.0-beta)

- Install `arabic-reshaper==3.1.0` for the translation check. A missing dependency now fails that check.
  Run `dotnet run --project tests/launcher_checks -c Release` and `python tests/interface_consistency_checks.py` too.
- Launcher preferences use an atomic backup, refuse stale writes and suspend sharing and automatic loading on
  recovery. Compatibility notices distinguish an exact profile, a compatible build, unavailable status and
  inactive modules. Close After Loading keeps the launcher open only when the game modules are off.
- Failed INI writes remain queued. A failed save or unusable profile must not replace the current one. Public
  installation and recovery errors now propagate to the UI. Structure files publish only after a complete write.
- Renderer checks include a deferred DX12 fence and native menu sweeps (`--panels` with and without `--dx12`).
  They use dedicated profiles. Drawing all catalog entries does not run their game actions or verify layout.
- Menu search includes translated setting names. Right-clicking an eligible label resets that setting. View Model
  can copy and reset hand offsets independently. Check the inventory drop preview, priority hints and HUD on a live
  client. Debug Overlay shows frame-time percentiles. Quick Totem observes local offhand stability only.
- Only offline checks have been run for this local build. The in-game comparison above, server timing, controller
  interactions, live GPU changes and performance in populated worlds remain unverified. Published in 2.8.0-beta without these in-game checks.

## Path Finder (2.8.0-beta)

See the [French test guide](PATH_FINDER_FR.md) for all settings, commands, limitations and in-game scenarios.
Published in 2.8.0-beta.

- Mine validates the current block before each hit. Visible Only requires a clear ray to a face, disables digging
  and placing on the way, and waits for respawns. Smart Mining ranks targets by reach, approach and turn.
  Normal pickup matches known ore gains and new or growing ground stacks. A solid replacement ends
  pickup immediately. A partial product stack can still have space. Fast Mine skips pickup.
- `.path area x1 y1 z1 x2 y2 z2` sets an inclusive, session-local mining selection. Inspect it with `.path area`
  and reset it with `.path area clear`. A bounded mine never digs or builds an approach. Walking is unrestricted.
- The movable HUD shows the actual target, straight-line distance, recovery messages and optional mining counters.
  `.path stats` uses active elapsed time. The count measures observed block changes after a break started.
- Scan chunks closest first, up to 12 per batch with a soft 2 ms budget, then examine up to 96 candidates per tick.
  Remember 24 recently mined positions in visible mode and recheck nearby ones every five active mining ticks.
  Cache empty spawner scans for 40 ticks too. Do not retain game pointers across a level change.
- Navigation checks the next walk or landing live and the following eight steps every ten ticks. Three rejected
  door uses trigger a detour. A temporarily excluded step cannot prove the goal unreachable. Steering wraps angles,
  anticipates turns and slows at corners. Follow projects short ground motion. Build scores supported jobs by
  reach, distance and material reuse. Temporary interruptions discard the path but preserve the process.
- Offline checks cover these decisions in `tests/path_finder_checks.cpp` alongside the existing golden paths.
  Live server timing, movement, overlay layout, Follow and schematic placement still need in-game verification.

## Minecraft 1.26.71.1 (December 2026 hotfix)

Validated build (`native/generated_build_1_26_71_1.hpp`): 1.26.70.3's code recompiled with few changes. Every address
ported to 1.26.70.3 sits in a function that is identical in 1.26.71.1 once relative fields are masked, and
`tools/port_relink.py` carries them over (314 code, 13 data; the same 47 stay unported). A copy that is not exactly that
build (LeviLauncher or another launcher's changed copy) is adapted from 1.26.70.3's functions, and `game_resolve_checks`
checks that this gives the profile's addresses. Checked in game on the VM's copy of the Store 1.26.71.1: "code
verified", Speed, Keystrokes, Trajectories, left / right button holds (block breaking, crossbow loading, snowballs),
Custom Sky, Chams / Highlight hooks, held item hooks, Armor HUD icons, No Render frame effects; the launcher's
`--check-game` says "validated" for 1.26.71.1 and 1.26.70.3. Next hotfix: run `port_relink.py` from the newest
validated build; a function it reports as changed must be ported by hand (tools/port70/PORTING.md).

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

### Hand checks in the owner's game (14/12 afternoon, pid 5200 = LeviLauncher "MC LASTR", Nickel-fix-1214j, test server)

Done by hand (computer use), not with the bench. Every module was switched off again after its test.

**Work (Speed fixed and seen working):**
- Movement: Speed, Flight, No Fall, High Jump, Step, Spider, Jesus, Fast Stop, Bunny Hop, Reverse Step, Long Jump,
  Parkour, Safe Walk, No Slow Down, Phase, No Jump Delay, Air Jump, Look TP, Glide, Jetpack, Auto MLG, Elytra Fly,
  Auto Jump Reset, Knockback Desync (650 ms vs 150 ms), Anti Immobile (13.4 blocks moved during a 4 s lock),
  Zip Line (8.0 b/s peak vs 5.6), Pearl Chaser (pearl 93 ms after the bot's).
- Combat: Velocity, Kill Aura, Trigger Bot, Hitbox (4/4 hits beside the target vs 1/4), Piercing (hits through the
  stone box), Hit Select (14 attacks sent for 10 landed vs 75), Click Assist (+1 attack per click), PvP Bot (walks and
  hits; Anti Bot spares AC_Bot), Auto 360, Auto Crystal (right button held: 4 placed, 2 broken in 3 s), Auto Anchor,
  Bow Aimbot (2/2 hits aiming 30° off vs 0/3), Auto Web, Auto Crouch Reset, Auto Totem, Quick Totem, Blink, Timer.
- Player: Inventory Manager (diamond sword sorted to slot 1; junk stays because no droppable item is chosen),
  Chest Filler (21 stacks in 3.2 s), Auto Tool (shovel for dirt, axe for logs), Fast Use (7 placed/s vs ~5),
  Auto Fish (3 catches in 40 s, recasts alone), Regen (37 ores in 25 s), No Server Rotation, Anti AFK (AFK counter
  back to 0 every 20 s), Auto Respawn (0.65 s after death).
- Utility: Nuker, Insta Break, Auto Block.

### Checked in game on 15/12 (VM "Nickel Dev", game copy + test server, dist\Nickel-fix-1215e to -1215k, no DIAG left)

Driven with the `do:` words of `port70-set` and keys sent to the game window (no SendInput script).
- Auto Armor (fix kept): 4 moves, armour complete with the best pieces, at 0 ms and at 800 ms ping (12 s), no swap back.
- Chest Stealer (fix kept): chest 2 emptied, 9 stacks in 1.6 s, and the chest screen closed by itself.
- Auto Crossbow: works (both loaded crossbows fired and emptied, twice). The earlier failure came from the test:
  `do:use` did nothing because the action runner was not hooked (fixed, see below), so the crossbows were never loaded.
- Auto Mace: works ("Mace hit on a pig: damage 22.0, falling at 19.3 b/s" after a 9.7-block fall; one hit per fall).
- Inventory Move: works with the game window in front (4.32 b/s with the inventory open, 0 with the module off). The
  earlier `w=0` came from the test: keys only count while the game window has the focus.
- Null Movement: works (A then D held together: 4.3 b/s, last key wins; off: 0 b/s).
- Strafe: works (in the air with only A held: 5.34 b/s on landing vs 4.08 off, the jump curves sideways).
- Fake Lag: works (longest gap between move packets 449 ms with Max Freeze 400, vs 50-95 ms off).
- Anti Bot: works (Kill Aura at 180°: 10 hits on AC_Bot off, none on).
- Auto Refill: works in Always mode with the inventory closed ("Hotbar slot 3 refilled: cooked_beef 0 -> 64"). It
  fills the first empty slot in its range, not necessarily the slot the item came from.
- **Teams was broken, fixed**: when the entity name itself carries colour codes ("§cRed_Ally1", as NPC plugins and some
  servers set it), the colour was looked for before that name in the display, so none was found and teammates were
  hit. `teammate()` now compares names without their codes (`include/nickel/visual_entity_rules.hpp`, unit test
  added). Kill Aura with Teams on: 0 hits on Red_Ally (8 off), Blue NPCs still hit.
- Dev drive (test copies only, `native/menu.cpp` `DevCommand`): `do:clicks`, `do:use`, `do:slot` hook the action runner
  themselves (they did nothing until a module using actions had been switched on); `do:key=VK:ms` also posts
  WM_KEYDOWN / WM_KEYUP to the game window, so movement keys reach the game (the game reads the keyboard from window
  messages, GameInput keys did not move the player). In `port70-set`, write `~` for a space in a value.
- **Clutch was broken, fixed** (dist\Nickel-fix-1215f): it only acted in the air, when the feet were already inside the
  hole and nothing was left to lean on ("Scaffold diag y 149 ... ok 0", one stone placed, the player still fell). It
  now also acts on the ground when the centre of the feet is over the gap, the last moment the cell beside the edge is
  free. Sprint off the hole's edge: 7 stones placed under the player, no fall (off: the player falls).
- **Right Clicker was broken, fixed** (dist\Nickel-fix-1215k): 9 forced clicks/s gave only 4 to 5 uses/s at any
  Delay, because its use-delay hook only lowered the game's next use time to now + Delay, and the game calls the hook
  again before that time. It now sets that time to 0 once per click (what Fast Use does at every call). Snowballs
  counted by the server (aim arena): Delay 100 held 9-10/s, Delay 100 with Only When Holding off 10/s, Delay 200
  5/s, Delay 50 15/s (the game's own ceiling is about 16/s); off, holding the button throws once. The blocks arena
  cannot show the rate (looking at the floor, the second block would go in the player's own cell).
- Dev drive: a button held with `do:key=1/2` now goes through the forced releases of Auto Clicker / Right Clicker,
  like a real held button (`native/overlay.cpp`, `SyntheticButtons(buttons | DevButtons())`).
- **Sticky Aim was broken, replaced** (dist\Nickel-fix-1215h): it lowered the value of option #0x18d (the layer
  Aim Assist reads), and that value does not act as a sensitivity: the same `do:look` sweep turned the camera the
  other way at 0.168, and three times further at 0.393. It now scales the mouse movement itself in Nickel's GameInput
  filter (`native/overlay.cpp` `FilterMouse`, `overlay::SetLookScale`): 3 blocks from Green_Still, 20 steps of 2 deg
  give 160 -> 199 deg off, 160 -> 180 deg on (Reduction 70), then exactly 0.6 deg per step while on him.
- Test server (`..\ClientTestServer`, not a git repository): the players-arena NPCs had no name on this PowerNukkitX
  build (the NameTag NBT key is ignored), so Teams could not be tested; `Scenario.human()` now calls `setNameTag`.

- **Target HUD showed colour codes, fixed** (dist\Nickel-fix-1215n): the target's name was drawn with its codes
  ("§aGreen_Still") when the server or an NPC plugin colours the name. `FillTarget` (`native/game_events.hpp`) now
  removes them; the HUD shows "Green_Still", distance 2.5 and the health ring.

- **Player List showed colour codes, fixed** (dist\Nickel-fix-1215n): the listed names kept their codes ("§9Blue_1",
  "§7Behind_Wall"). The list (`native/menu.cpp`) now draws them without; the other users of the player list (Nickel
  Users, Player Locator) are unchanged.

- Dev drive: `module.setting=#rrggbbaa` now sets colour settings (they were read as numbers and left unchanged).
  With it, Hurt Color checked: the hurt flash takes the chosen colour (blue #0040ffcc on the player's body in third
  person; off: the vanilla red).

- **Damage Indicators showed nothing on players, fixed** (dist\Nickel-fix-1215p): it ignored its Health Mode setting
  and read only the health the server sends, which servers do not send for other players, so their health never
  changed. It now goes through `PredictedHealth` like Target HUD (Auto / Server / Predicted) and installs the attack
  and ActorEvent hooks itself (they were only installed by Target HUD and the other hit HUDs). Three hits on
  Green_Still: "8", "8", "4" above him; off: nothing.

- **Totem Pop Counter showed colour codes, fixed** (dist\Nickel-fix-1215s): its lines kept the codes of the names
  ("§9Blue_1: 2"). They are now drawn without (`native/menu.cpp`); counting still matches on the raw name. Players
  arena: "Blue_1: 1" after his pop, "HipliCS: 0" with Include Self.

- **Auto Anchor sent the player back to the anchor slot, fixed** (Discord bug "Safe anchor", dist\Nickel-fix-1215t):
  a slot picked during an item sequence (taking the totem while the anchor charges) was overwritten when the sequence
  ended, and at every step in Ghost Use. The action planner (`native/game_actions.hpp`, shared by Throw Pot, Wind Charge,
  Pearl Catch...) now keeps the slot the player picks: a silent sequence goes on and returns there, a visible one is
  cancelled without switching back. Anchor test (800 ms ping), slot 3 pressed 200 ms after placing: before, back on the
  anchor; after, the sword stays held and the anchor is still charged (glowstone used) and detonated. Without a switch
  it still returns to the anchor (Ghost Use on and off). Wind Charge still throws (3.71 high).

- **Trajectories learns add-on throwables** (request: a custom item that swaps places with a mob, thrown like a snowball
  but with its own flight). Learn Custom Items (on by default): the first throw of an item Trajectories does not know is
  followed; the launch velocity the server sends with the projectile gives speed and angle, and gravity, drag and update
  order are fitted to the positions received. Saved per item in `%APPDATA%\Nickel\projectiles.ini`, refined over 4
  throws, then the path and impact box are drawn. Checked with items it did not know (anchor arena): experience bottle
  learned in one throw (speed 1.0 as sent, fit within 0.04 block), and the preview box sits where the bottle breaks.
  A flight that does not fit (wind charge, 0.78 block) is not kept, so nothing wrong is drawn. Not tried with a real
  add-on item: there is none on the test server.

- **Auto Anchor: Safe Anchor shield** (Discord suggestion "Safe anchor", off by default): once the anchor is charged,
  with glowstone still in hand, a glowstone block is placed next to the anchor on the side facing the player, then the
  anchor is detonated. Anchor test (ping 0), anchor placed 2 blocks ahead: charged, glowstone block between the player
  and the anchor, anchor exploded behind it; glowstone 63 -> 61 (one charge, one block). Off: no block, 1 glowstone.
  The damage saved was not measured: the test arena does not hurt the player.

**Not conclusive / limited:**
- Anti Crystal: PNX keeps the player on the floor, no effect expected there. Fast Eat: server keeps its own eating
  time (1545 ms vs ~1600). Criticals Packet mode: no crit on PNX (known).
- Item Use Delay Fix: the log shows the patch applied and the original bytes restored; its effect (the 200 ms written
  after an attack) was not measured.
- Faster Inventory: on PowerNukkitX it keeps the plain inventory on purpose (the server uses window 2, see the code);
  checked only that the inventory still opens three times in a row with it on.

Also checked, working: Backtrack (Delay 1000: longest reach 4.07 on vs 3.14 off), Misplace (on: Blue_3 hit at
reach 3.2-3.5; off: no hit on the walking Blues; Green_Still sends no move packets, so it shows nothing there), Boat
Fly (space held: 17 blocks up at 6 b/s; `do:jump` does not reach vehicle controls, use `do:key=32`), Throw Aimbot
(snowballs thrown 20 deg beside the pigs: 6 hits / 12 on, 0 / 12 off; the aim test now counts snowball and egg
hits), Pearl Aimbot (pearl thrown, then a server teleport within 5 s, facing away: on, the view turns to the nearest
NPC, to the invisible AC_Bot unless Anti Bot is on; off, the view stays), Crystal Optimizer (ping 3000 ms: on, the
hit crystal is gone at once; off, it stays), Anti Debuff (on: no darkness or nausea during the bad-effects window,
only the good effects left; off: dark screen and five effect icons), Spammer (one message per second in the server
chat; PowerNukkitX does not sign chat, so the signed-chat case below is still open).

Visuals, Utility and HUD (15/12 evening, dist\Nickel-fix-1215k to -1215s, every module put back as it was):
- Working: Nametags, Tracers, Chams, Outline ESP, True Sight, Reach Range, Walls, No Armor, Custom Crosshair,
  Minimap, Arrows, Reach Display (2.20 blocks), Combo Counter, CPS (counts `do:key=1` clicks, not `do:clicks`), World
  Seed (-1, said to come from the server), Visual Range (entered / left), Speedometer (5.61 b/s = action bar),
  Keystrokes, Breadcrumbs (the trail is reset by a teleport of more than 8 blocks), Jump Circles, Wind Charge (3.03
  blocks high), Auto Block Reset, Spear Dash, Pearl Catch (one pearl, one wind charge), Hurt Color, Replenish (5 -> 64
  at once), Item Counter (drawn just above the hotbar, under the test's action bar), Custom Item Name (format and Hide),
  Trajectories (snowball impact box, bow line), Xray, Chest Esp (the hidden chest too), Block Esp, Block Outline,
  Chunk Borders, Base Finder (a few seconds to scan; the test's small base stays under Base Score 12, flagged at 2),
  Mine Aura (a block started then left breaks on time; Range 5 also drops a block 5.15 blocks away), Bed Breaker (wool
  then bed), Auto Sign ("Hello | Nickel" received; the default text is empty), Effect Display, Health Warning, Throw
  Pot (at 5.0 health), Auto Disconnect (left at 5.0 health), Item Esp, Item Physics, No Render (weather, mobs, items,
  armour stands), Hand Chams, View Model, Time Changer, Custom Sky, Zoom, Free Look, Freecam (with the W key: `do:walk`
  moves the body itself), Sound ESP (the test's sounds play at the player: they show only with Show Self), Block Hit,
  Item Inspect, No Particle (All Particles), Clock, Module List, Debug Overlay, Scoreboard, Chat, Nick Hider, Third
  Person Nametags, Custom Paperdoll (moved, Hide), VSync Disabler (482 FPS vs 63), No Packet (0 packets/s), Derp
  (~300 deg/s), Packet Logger, Server IP, Disabler (releases Blink), Death Pos.
- Not conclusive: Air Place sends a correct placement (cell, neighbour and face checked in a DIAG) but PowerNukkitX
  refuses any placement whose clicked block is air, so nothing is placed there; check it on another server. Ping reads
  0 ms through the whole chain (step 9): the test server's simulated ping delays game packets, not the RakNet round
  trip, which is ~0 on localhost.
- Second pass (dist\Nickel-fix-1215s, keys and clicks in the menu through the screen tool): Waypoints (beam, label,
  arrow to an off-screen one), Optimizations at 4 blocks (dropped items and mobs past it gone, armour stand kept), No
  Camera Bob (a slit-scan of one column while walking: the wall lines wave without it, stay straight with it), Click GUI
  (Right Shift), a module keybind set in the menu (J toggles Keystrokes), Notifications ("Keystrokes Disabled /
  Enabled"), Motion Blur (a turn fed by `do:look` every 15 ms: smeared, doubled glass bars with it, sharp without),
  Quick Totem (Equip Key G in the open inventory, pressed twice: one request, the server reports the totem in the
  offhand; 3 runs out of 4. The first run showed it in the client's inventory only and the server kept the offhand
  empty; not reproduced since, maybe a race with the test's own inventory refill).
- Not testable here: Raw Input Buffer reads raw mouse messages, and the screen tool refuses clicks in the game (it
  re-centres the pointer) while `do:key=1` goes through GameInput. Also Nickel Users (needs two sessions), Seed Ore
  Esp (needs a seed), Player Locator (needs BDS), Subtitles, Spotify, Discord, Stream Hide, Pack Switcher (low
  priority). See the current Edition Faker and Spoofer sections above for platform and profile behavior.

**Owner's state to restore:** Auto Lava was ON in the owner's config; it is a one-shot module (places one lava
bucket and turns off), left OFF to avoid lava beside the NPCs: switch it back on by hand. Auto Mace settings were
changed for the test (restore Players Only ON, Silent Rotations ON, Attack Range 3.0; module OFF, done).

**Test-server traps:** after a death with Auto Respawn off, the death screen can stay invisible and block Right
Shift ("game is showing another screen"); `cmd transfer s120hz 127.0.0.1 19132` in `autotest-control.txt` fixes it,
as it fixes the arena that stops loading (blank world). Clicks do not reach vanilla screens: use keys.

### Known broken or limited

| Module | State and next step |
| --- | --- |
| Quick Totem | Works (15/12, 3 runs out of 4): Equip Key in the open inventory puts one totem in the offhand, confirmed by the server. One unexplained run where only the client showed it. |
| Spammer | Works on the test server (no signed chat). Messages are not sent on servers that sign chat. Needs the game's own chat send (the function the chat screen calls, 0x15ea060 on 1.26.70.3, to confirm in a disassembler), not the crafted TextPacket of `SendChat` (`native/game_packets.hpp`). |
| Fast Bow | Draw Speed is local only: servers compute arrow power themselves. Rapid Fire (Discord request): while the use button is held, the bow is released after Release After (200 ms by default, real time as the server counts it) and draws again. Anchor arena, 3 s held: 8 arrows shot (20 -> 12), all in the target; off: one arrow on release. |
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
