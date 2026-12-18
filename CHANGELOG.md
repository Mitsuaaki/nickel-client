# Changelog

Nickel's change history comes from its commits and, once published, its releases.

- [Releases](https://github.com/Mitsuaaki/nickel-client/releases) contain the published changelogs.
- [Commits on master](https://github.com/Mitsuaaki/nickel-client/commits/master/) show the work since the latest
  release.

Write a short imperative commit or PR title describing the resulting behavior; release notes are written from that
record. Do not add a handwritten entry here for each change.

## 2.8.0-beta

### Added

- Path Finder: Visible Only (on by default for `.mine`) mines exposed ore without digging or placing on the way and
  waits for respawning ore; Smart Mining picks blocks with less walking and turning; Smooth Movement eases turns.
- Path Finder: `.path area x1 y1 z1 x2 y2 z2` limits mining to a selection; `.path stats` and a movable Path HUD show
  the target, distance, progress and mining statistics; Auto Resume continues after you move, open the menu or respawn.
- Menu: search also finds translated setting names; right-click a setting's name to reset it; settings are grouped
  under section titles, with short hints on modules that interact (Auto Refill / Replenish, Chest Stealer / Filler...).
- View Model: copy and reset each hand's offsets separately. Debug Overlay shows frame-time percentiles.

### Fixed

- Auto Block puts your slot back after placing, even when it stops early.
- Air Jump accepts a new jump press after taking damage.
- Mine Aura and Nuker stop cleanly when you change world or the target block changes.
- Schematics: Sponge files paste where you stand, same-name files are told apart, rotations and mirrors keep block
  directions, and broken files are refused instead of half-loaded. Saved files are written completely or not at all.
- The menu key follows the launcher's setting and opens reliably after a focus change or a window resize (DX11 and DX12).
- Settings and launcher preferences are saved safely: a failed save no longer replaces your current config.
- Path Finder no longer eats when Auto Eat is on (Auto Eat has priority).
- Close After Loading also closes the launcher on a compatible game build; it stays open only when game modules are off.

## 2.7.1-beta

### Added

- Minecraft 1.26.71 is supported (the December 2026 update), from the Microsoft Store / Xbox app and from other
  launchers such as LeviLauncher. The launcher shows 1.26.60 - 1.26.71.

## 2.7.0-beta

### Added

- Auto Eat (Player): eats food from your hotbar when you are hungry or hurt (golden apples first when hurt), waits
  while you fight or mine, then gives your slot back.
- Auto Block (Utility): right-click a block with an empty hand, a sword or a pickaxe to place a block from your hotbar.
- Inventory HUD (HUD): your inventory on the screen, in rows of hotbar slots with counts and durability bars.
- Player Locator (Visuals): far players where the server places them on the locator bar, with name, distance and
  off-screen arrows.
- Quick Totem (Player): one key equips a totem from your inventory, without replacing a totem you already hold.
- Fast Bow: Rapid Fire keeps shooting arrows while you hold the use button; Release After sets how long each arrow is
  drawn.
- Trajectories: Learn Custom Items. The first time you throw an add-on item, Nickel measures its real flight (speed,
  angle, gravity, drag), then shows where it will land before you throw it.
- Auto Anchor: Safe Anchor places a glowstone block between you and the anchor before it explodes.
- Auto Lava, Raw Input Buffer, Seed Ore ESP (ores seen in loaded chunks) and Nickel Users (opt-in).
- Click a slider's value to type it.

### Fixed

- Nickel works on any copy of Minecraft 1.26.70, including LeviLauncher: modules and the menu (Right Shift) no longer
  stay off on these copies.
- Dot commands (.goto, .mine, .schem, scripts) were sent as chat on 1.26.70.
- Auto Anchor no longer sends you back to the anchor when you pick another slot (your totem) while it works.
- Auto Mace hits once per fall instead of again after every cooldown.
- Anti AFK acts only when you are really idle (it made you jump and punch every few seconds).
- Auto Totem fills the offhand reliably; Full Bright, Chest Stealer and Auto Armor (with ping) work again.
- Insta Break no longer leaves ghost blocks; Speed keeps your sprint.
- Sticky Aim slows the camera on targets; Right Clicker follows its Delay; Clutch places the block on the edge.
- Target HUD, Player List, Totem Pop Counter and Teams read names without colour codes.
- Module settings stay active when you change world or server.

### Changes

- Disabler, Spoofer and Edition Faker no longer change what servers see: they only pause Blink / Fake Lag or preview
  on this PC.
- Fast Bow: Draw Speed is local; servers count the bow charge themselves.

## 2.6.2-beta

### Fixed

- Launcher: updating no longer fails with "Access to the path ... is denied" when another Nickel launcher is still open.
  This fix works for the updates that come after this one; if this update is refused, close every Nickel window and
  try again, or download Nickel.exe again from nickelclient.com.

## 2.6.1-beta

### Added

- Armor HUD: a Hotbar mode that shows your armor and your off-hand item in slots next to the hotbar, with the game's
  durability bar, in the style of Java clients.
- Armor HUD: Totem Count, the totems you carry shown above the hotbar (Hotbar mode).

## 2.6.0-beta

### Added

- Path Finder: sprint jumps on straight runs, about a quarter faster than sprinting.
- Hitbox: a Projectiles option that also enlarges end crystals, wind charges, fireballs, wither skulls and shulker
  bullets.

### Changes

- Path Finder walks first: it breaks or places blocks only when walking does not get there, so a wall, a hedge or a
  window across the way is walked around instead of dug through (Goto, Wander, Follow, Chop, Build, and Mine while it
  looks for blocks).
- Path Finder finds its first path faster while you stand still.
- Every chat message of Nickel starts with an arrow and is written in orange.

### Fixes

- Path Finder waits while you are dead instead of failing its goal on the death screen.

## 2.5.0-beta

### Added

- Clutch (Movement): places blocks under you when you are thrown over the void, so you land instead of falling.
- Mine Aura (Utility): the blocks you started mining keep breaking when you look away, up to five at once.
- World Seed (Utility): shows the seed of the world you are in, in the chat or in a window, and can copy it.
- ESP: a Skeleton style, a stick figure that turns with the player.

### Fixes

- Schematics: the Import button now lists .litematic and .nbt files, next to .schem and .mcstructure.

## 2.1.0-beta

### Fixes

- Minecraft 1.26.70: the game no longer crashes when Nickel reads the name of a mob (aiming at a mob or fighting one
  with Target HUD, Debug Overlay or Kill Aura on, Nametags on mobs, scripts).
- Debug Overlay shows the running Nickel and Minecraft versions.

## 2.0.0-beta

### Added

- Minecraft 1.26.70 is supported, next to 1.26.62, 1.26.63 and 1.26.65.
- The in-game menu and the launcher are available in 12 languages (English, French, German, Spanish, Italian,
  Portuguese, Polish, Russian, Turkish, Arabic, Chinese, Japanese): pick yours with the flag at the bottom left.

### Changed

- The launcher shows the supported game versions as a range, 1.26.60 - 1.26.70.

### Known limits on Minecraft 1.26.70

- Chams, Walls, Outline ESP, Hand Chams and the Block ESP styles colour one at a time: with several switched on, the
  first one is drawn.

## 1.5.0-beta

### Added

- Auto Web (Combat): places a cobweb from your hotbar at the feet of nearby enemies.
- Throw Aimbot (Combat): aims your snowballs, eggs and ender pearls at targets.
- Anchor Optimizer (Combat): removes a detonated respawn anchor on your side right away.
- Auto Crouch Reset (Movement): sneaks for a moment after each of your hits.
- Zip Line (Movement): builds a floor under you and a roof over your head so your jumps go very fast.
- Bow Aimbot has a Predict setting: it aims ahead of a moving target.
- The launcher's Home shows a small Discord card with the member count, above "Load into Minecraft".
- Pack Switcher (Utility) is listed as "Soon": changing resource packs without leaving the world is not ready yet.

### Changed

- The launcher and the in-game menu show the running version instead of "V1 Beta".
- Nickel AI is no longer planned: its "Soon" rows are gone from Settings.

### Fixes

- Bow Aimbot and Trajectories work again on Minecraft 1.26.65: a drawn bow was never seen as ready, so there was no
  target and no indicator.
- Hitbox and Piercing tell you when their game hook could not be installed (another client, or a modified game),
  instead of drawing enlarged boxes that hits did not use.

## 1.3.4-beta

### Fixes

- Aim Assist keeps its locked target while another module turns your view for a moment (Auto Block Reset looking down
  to place its block, Kill Aura turning to hit). Before, it dropped the target and only helped again once the target
  was back inside the FOV, so it seemed to switch off at random.

## 1.3.3-beta

### Fixes

- Throw Pot, Spear Dash, Wind Charge, Pearl Catch and Auto Block Reset do one action, then turn themselves off. They
  now tell you why when they did nothing (the item is not in your hotbar, you are not on the ground), instead of
  switching off silently.
- Auto Block Reset no longer needs to be pressed at the exact top of a jump: press its key, then jump, and it places
  the block as soon as there is room under you (it waits up to 1.5 seconds).
- Aim Assist with Hold Click keeps helping between two clicks. Before, it only helped while the attack button was
  physically held down, so it worked part of the time for players who click.

## 1.3.2-beta

### Fixes

- Base Finder no longer fills the chat or drops the frame rate in built-up places such as server lobbies: at most four
  chat lines every ten seconds, then one line that counts the rest, and a cap on the blocks highlighted at once.
- Two-point sliders (Kill Aura, Auto Clicker and others) can be moved again when both points sit on the same value.
- Auto Block Reset tells you why it switched itself off when it placed nothing. It acts once, while you are in the
  air, then turns itself off.

## 1.3.1-beta

### Other clients

- Nickel works next to another client loaded in the same game (Flarial, for example). Load the other client first,
  then Nickel: both menus open and Nickel's modules work. Before, the launcher refused such a game or Nickel kept its
  game modules off.
- If the other client is ejected while you play, the Nickel modules that share game functions with it stop until
  Minecraft restarts.

### Fixes

- Nickel loads again for players who got "The ordinal 101 could not be located in the dynamic link library
  ...Nickel.Overlay.dll" when they clicked Load. It happened when the Direct3D 12 file the game found was not the one
  of Windows (a graphics add-on placed next to the game, for example).

## 1.3.0-beta

### Game versions

- Minecraft 1.26.65 (the current Microsoft Store / Xbox app version) is supported, along with 1.26.62 and 1.26.63.
- Nickel loads into any copy of Minecraft 1.26.60 or later, from any launcher: when the game is not a build Nickel
  was tested on (a launcher's own copy, a game patched by another program, a newer update), Nickel finds every game
  function it uses by itself and checks each one before hooking it. If one is missing or changed, the menu, HUD and
  scripts still work, game modules stay off, and the launcher says which function differs.
- A refused game now says why ("Load failed" with the reason).

### Launcher

- When a new version is out, the launcher says so in a pop-up as it opens: Update now downloads it, checks its
  signature, and restarts the launcher on the new version; Later closes the pop-up; What's new opens the release notes.

### Nickel AI (soon)

- Nickel AI, an assistant inside the menu that answers questions about modules and servers and can change settings
  or write scripts for you, is coming. It shows as "Soon" in Settings > Connection and cannot be turned on yet.

### PUBLIC

- The online community (PUBLIC) is now on by default; turn it off in Settings > Connection > Online community
  (PUBLIC). A player who already turned it off keeps it off.

### Menu

- The menu fits the game window: it scales down on smaller windows instead of going past the edges.
- Client keys (module binds, Right Shift, mouse buttons for Auto Clicker, Kill Aura and Aim Assist) no longer act
  while the game is paused, a game screen is open or Minecraft is not the window in front.

## 1.2.0-beta

### PUBLIC

- New PUBLIC pages in the menu: browse the Scripts and Configs shared by the community on nickelclient.com.
- Sort by Popular, Trending or Recent, search, and keep local favourites with Star (listed in the Starred tab;
  starring sends nothing).
- Scripts are always shown as source before install and are installed held: they run only when you press Start.
  Installed items can be updated or uninstalled, and any item can be reported.
- Publish your own scripts and configs, and publish updates to them, from OTHER > Scripting and OTHER > Configs.
  Publishing is final once the site's automatic check passes.
- No account and no sign-in: publishing and reports use an anonymous key created for this install.
- PUBLIC is off by default (Settings > Connection > Online community (PUBLIC)). While it is off, Nickel sends nothing
  to the site.

### Fixes

- A script call past its time limit can no longer be resumed with `pcall`, and callbacks keep their call's limit.
- `client.isKeyDown` and Hold modules read keys only while Minecraft is in the foreground.
- Path Finder no longer reports a false arrival after a finished next-segment search.
- Hidden editor settings are added once, even when the renderer restarts.
- Launcher: an error in one Minecraft check no longer closes the launcher; the error is shown under Load.

### Internal

- Scripts reach the menu, modules and drawing through interfaces (ScriptHost, ScriptCanvas, ScriptLibrary): held
  scripts, Luau compile errors with their line, and a write contract for script files.
- A shared HTTPS and JSON layer (WinHTTP) for PUBLIC and the future Nickel AI; CI builds the release signer and
  checks the update trust chain offline.
