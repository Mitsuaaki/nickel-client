# Releasing

Launchers install an update only when its manifest is signed by the release key pinned in
[desktop/ReleaseTrust.cs](../desktop/ReleaseTrust.cs), names a newer version, and the downloaded file matches the
manifest's size and SHA-256. Downloads come over HTTPS from nickelclient.com or GitHub only.

## Steps

1. Set `<Version>` in `desktop/Nickel.Desktop.csproj` (the launcher reads its version from it), for example
   `3.0.1`. Versions follow Semantic Versioning: `3.0.1-beta` < `3.0.1-beta.2` < `3.0.1`.
2. Build and run the checks:
   ```sh
   powershell -ExecutionPolicy Bypass -File tools/build_desktop.ps1 -OutputFolder dist/Nickel -Release
   dotnet run --project tests/launcher_checks -c Release
   ctest --test-dir build -C Release --output-on-failure
   ```
   `-Release` builds the in-game Xbox account picker in. It takes the GDK from the folder in the environment variable
   `NICKEL_GDK_ROOT`, or downloads the pinned public package ([accounts.md](accounts.md)), and fails when the finished
   `Nickel.exe` has no picker. Without `-Release` nothing is downloaded; a build from a new build folder then has no
   picker, and its account dialog says so.
3. Sign the build with the private release key (kept offline, never committed). The last argument is the channel:
   `stable` for a release, `beta` for a beta (`3.1.0-beta`).
   ```sh
   dotnet run --project tools/release-signer -c Release -- sign dist/Nickel/Nickel.exe 3.0.1 <private.pem> dist/release stable
   dotnet run --project tools/release-signer -c Release -- verify dist/release dist/Nickel/Nickel.exe
   ```
4. Publish the GitHub release `v3.0.1` with three assets: `Nickel.exe`, `release-manifest.json`,
   `release-manifest.sig`, uploaded from the exact files signed in step 3 (builds are not byte-for-byte reproducible:
   sign the artifact you publish, never a rebuild). Mark it as the latest release and not as a pre-release: launchers
   read `releases/latest/download/`, which skips pre-releases. Then download the three published assets and run
   `verify` on them.
   Also upload `build/Release/Nickel.Overlay.dll` from the same build, for people who load the client themselves
   (Proton or Wine on Linux, untested). It is the file embedded in `Nickel.exe`: its SHA-256 is the name of the
   `data/runtime/<sha256>` folder the launcher extracts it to; write it in the release notes. Launchers ignore this
   asset and the signed manifest does not cover it.
5. Copy the same three files to the website's data volume (`/data`), then write `{"tag":"v3.0.1"}` to
   `/data/release.json` for launchers older than 1.0.1, which still read `/api/release`.

## Channel

`channel` is `stable` or `beta`. A pre-release launcher (`3.1.0-beta`) accepts both; a release launcher (`3.0.1`)
accepts `stable` only, so a release signed as `beta` never reaches the players who run a release. Without a channel the
signer takes `stable` for a version without a `-`, else the word after it (`beta` for `3.1.0-beta.2`), and refuses any
other word.

Each source holds one manifest: while a beta is the published one, release launchers see no update, not even the last
stable release, and say that they are up to date. To reach them again, mark the stable release as latest and copy its
three files back to `/data`.

## What the launcher checks

Both sources are read; a manifest is used only if its signature verifies with the pinned key, its fields are valid,
its channel is accepted and its version is newer than the launcher's own. A right signature on a channel the launcher
does not accept is no update; the player reads about an invalid signature only when a manifest fails the check itself
and no other source has a release the launcher accepts. Every redirect hop must be HTTPS on
nickelclient.com, github.com, objects.githubusercontent.com or release-assets.githubusercontent.com. The download is
written next to the launcher, abandoned after 10 minutes or 60 seconds without data, and must match the manifest's
size and SHA-256 before it replaces the running EXE (the old one is kept as `Nickel.exe.old` until the next start
and put back if the swap fails). `Nickel.exe --self-test` and `release-signer self-test` run these checks offline.

## Key

- `keygen <private.pem>` creates a new key and prints its public half. Losing the private key means shipping a
  launcher with a new pinned key, which older launchers cannot verify: keep an offline backup.
- Never sign a file you did not build from a reviewed commit.
- The key file is not encrypted: keep it on an offline or encrypted medium, with a second copy.
