# Xbox profiles in Nickel

Click **Xbox account** at the bottom center of the Minecraft title screen or press **F4**. You can also use **Settings → Xbox account → Manage** in Nickel. The button remains visible on the title screen. Nickel reserves plain F4 on supported account screens to avoid opening the People panel. Alt+F4 still goes to Windows. The shortcut is independent of the general menu shortcut. The account dialog does not allow profile operations in a world. Escape dismisses the confirmation first.

The dialog requests the default Xbox profile from Gaming Runtime only when opened or refreshed. **Switch account** invokes the Microsoft account picker with XUserAddAsync and XUserAddOptions::None. Nickel compares the returned profile with the system default before displaying a result. The game owns its own player, so check the gamertag in Minecraft. If it is unchanged, switch profiles in the Xbox app and reopen the game.

## Local Minecraft profile action

On the exact supported Windows 1.26.71.1 menu the launcher can add a **Sign out** button under the gamertag in **Settings → Account** and restore the built-in **Profile → ... → Sign out** item. Both actions call the game's existing user-account service. The settings row checks the current login state and rechecks the world state when pressed. Close Minecraft and use **Settings → Minecraft profile menu**. This optional change persists in the installed game, even without Nickel, until restored or replaced by an update. The service may reject the request or sign the player in again on a restart. No action is triggered by opening the menu.

The launcher verifies the package, entry page, file length and both full-file SHA-256 values. A backup of the original is kept under %LOCALAPPDATA%\Nickel\ProfileMenu\1.26.71.1. The edit inserts a settings component from ui/profile-signout.js and changes the 19-byte PC visibility condition for the profile menu. The original owner check, in-world guard, Xbox console guard and Microsoft handler stay unchanged. The launcher can upgrade the previous profile-only build. Restore always returns to the verified original. The launcher refuses unknown or modified bundles. It verifies writes and attempts to restore the prior bytes if verification fails. No game bundle or backup is part of the release.

With the change installed, F4 displays local instructions. It does not open Xbox to sign out and only queries the default Xbox user on an explicit refresh or switch. Use the button under your gamertag in Minecraft Settings → Account to request sign-out. The Xbox profile reported in the panel is not proof of the current in-game session.

Run Nickel.exe with --profile-menu followed by status, test-copy, enable or restore. The first two options do not write to the installed game. The latter two require the game to be closed. The result is stored in data/profile-menu.json. Run node tests/profile_menu_checks.mjs with a local path to the exact UI bundle to validate the supported profile choices and a simulated selection. The test recognizes only the three registered hashes. It exercises both menu paths, including the direct settings handler, with simulated accounts.

## System account actions

With the original menu, **Sign out** requires confirmation. Windows Gaming Services handles sign-out in the Xbox app. The user opens their avatar menu and selects **Sign out** there. On a runtime reporting native sign-out support, Nickel first checks that the current signed-in profile still matches the confirmation. It never removes Windows accounts, Microsoft Store licenses or saved credentials. Closing a temporary user handle does not count as signing out.

The launcher also has **Settings → Xbox account → Open Xbox**. Use it before launching Minecraft to change profiles in Xbox. The system UI handles authentication. The overlay contains no login form and stores no account list. The [Minecraft 1.21.130 release notes](https://www.minecraft.net/en-us/article/minecraft-1-21-130-bedrock-changelog) explain the Windows menu change.

## Build and verification

The Windows build uses the public Microsoft GDK package. For the native picker use the following configuration in an x64 MSVC developer prompt.

~~~powershell
cmake -S . -B build -DNICKEL_FETCH_GDK=ON -DNICKEL_ENABLE_RENDERER_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
~~~

The download is pinned by version and SHA-256. For an offline build with an installed public GDK, pass NICKEL_GDK_ROOT pointing at the folder containing include/XUser.h and lib/x64/xgameruntime.lib. Builds without either option delegate to the Xbox app.

The account tests use synthetic profiles, including cancelled selection, stale identity and loss of focus. The renderer probe options --xbox-entry-preview, --account-preview and --signout-preview render only synthetic data in a hidden window. They make no Xbox calls. Interactive validation must be done by the account owner. Keep worlds closed during account changes.

Microsoft documents [the account picker](https://learn.microsoft.com/en-us/xbox/gdk/docs/reference/system/xuser/functions/xuseraddasync?view=gdk-2604) and [the Windows sign-out limitation](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/user/xuser-crossplatform?view=gdk-2610).
