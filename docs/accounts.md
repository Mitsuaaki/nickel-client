# Xbox profiles in Nickel

Click **Xbox account** at the bottom center of the Minecraft title screen or press **F4**. You can also use **Settings → Xbox account → Manage** in Nickel. The button remains visible on the title screen. Nickel reserves plain F4 on supported account screens to avoid opening the People panel. Alt+F4 still goes to Windows. The shortcut is independent of the general menu shortcut. The account dialog does not allow profile operations in a world. Escape dismisses the confirmation first.

The dialog requests the default Xbox profile from Gaming Runtime only when opened or refreshed. **Switch account** invokes the Microsoft account picker with XUserAddAsync and XUserAddOptions::None. Nickel compares the returned profile with the system default before displaying a result. The game owns its own player, so check the gamertag in Minecraft. If it is unchanged, switch profiles in the Xbox app and reopen the game.

## Several accounts at once

Every Minecraft window has its own account, and some launchers (LeviLauncher for example) can run several windows at
once. **Load** puts Nickel into each running Minecraft that does not have it yet, one after the other. An error in one
game is shown and does not stop the others, and Home says in how many games Nickel is loaded. Automatic loading does
the same for each game that starts. The launcher then follows every loaded game until it closes. Each game passes the
same checks as a single one. When several games run, one that already holds another client is left alone: close the
others first to load Nickel into it. The games of another signed-in Windows user are left out.
`Nickel.exe --load-pid <process id>` loads into that process only.

All games of a Windows account share one settings file, `%APPDATA%\Nickel\module-preferences.ini`. A game reads its
modules and settings when Nickel is loaded into it, or when a config is loaded in its menu, and saves each setting you
change there. A change made in one window therefore reaches the other windows only when Nickel is loaded into them
again, and when two windows change the same setting the last change stays. The language and the menu key are the
exception: every window follows them within seconds.

## Optional sign-out row in Minecraft

On Windows 1.26.71.1 the launcher offers an optional sign-out row in the installed
Minecraft profile menu. It is off by default. Using the launcher button requires
an exact package, version and file digest, explicit confirmation and a closed game.
The change persists when Nickel is closed. Restore the menu in the same settings
page before updating the game. A verified backup and an outstanding transaction
marker allow an interrupted update to be restored after confirmation. Other
unrecognized menu versions remain untouched.

The command line only accepts `--profile-menu status` and `--profile-menu test-copy`.
The latter exercises install, repeat, restore, interruption and unknown-file
rejection on a disposable copy. Neither command changes installed game files.

## System account actions

**Sign out** requires confirmation. Windows Gaming Services handles sign-out in the Xbox app. The user opens their avatar menu and selects **Sign out** there. On a runtime reporting native sign-out support, Nickel first checks that the current signed-in profile still matches the confirmation. It never removes Windows accounts, Microsoft Store licenses or saved credentials. Closing a temporary user handle does not count as signing out.

The launcher also has **Settings → Xbox account → Open Xbox**. Use it before launching Minecraft to change profiles in Xbox. The system UI handles authentication. The overlay contains no login form and stores no account list. The [Minecraft 1.21.130 release notes](https://www.minecraft.net/en-us/article/minecraft-1-21-130-bedrock-changelog) explain the Windows menu change.

## Build and verification

The Windows build uses the public Microsoft GDK package. For the native picker use the following configuration in an x64 MSVC developer prompt.

~~~powershell
cmake -S . -B build -DNICKEL_FETCH_GDK=ON -DNICKEL_ENABLE_RENDERER_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
~~~

The download is pinned by version and SHA-256. For an offline build with an installed public GDK, pass NICKEL_GDK_ROOT pointing at the folder containing include/XUser.h and lib/x64/xgameruntime.lib. Builds without either option delegate to the Xbox app: the dialog says that the build has no picker, **Switch account** and **Sign out** open the Xbox app, and there is no **Refresh** because no profile can be read. `tools/build_desktop.ps1 -Release` builds with the picker and fails when the finished `Nickel.exe` does not contain it.

The account tests use synthetic profiles, including cancelled selection, stale identity and loss of focus. The renderer probe options --xbox-entry-preview, --account-preview and --signout-preview render only synthetic data in a hidden window. They make no Xbox calls. Interactive validation must be done by the account owner. Keep worlds closed during account changes.

Microsoft documents [the account picker](https://learn.microsoft.com/en-us/xbox/gdk/docs/reference/system/xuser/functions/xuseraddasync?view=gdk-2604) and [the Windows sign-out limitation](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/user/xuser-crossplatform?view=gdk-2610).
