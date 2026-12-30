# Building the Basecamp packages

Run the **Basecamp Linux and Windows** workflow on a trusted checkout. A push to
`build/basecamp-085` starts three builds. The workflow only uploads build
artifacts to the run. It leaves the catalogue and releases unchanged.

| Target | Machine running the build | Command at the repository root |
| --- | --- | --- |
| Linux Intel/AMD | x86-64 Linux | `bash tools/basecamp/platform.sh x86_64-linux` |
| Linux ARM64 | ARM64 Linux | `bash tools/basecamp/platform.sh aarch64-linux` |
| Windows Intel/AMD | x86-64 Linux | `bash tools/basecamp/platform.sh x86_64-windows` |

Local builds need Nix with flakes and nix-command enabled. The workflow uses
the Logos binary cache. Both modules use the repository lockfiles. The Windows
build uses the Logos MinGW cross target. Each job checks the module version,
native binary architecture and required view assets before uploading the pair.

## Testing a successful build

Download the matching artifact and extract it. In Basecamp install Delivery
0.4.0 or newer, then coo_d_etat_core.lgx and coo_d_etat.lgx. Restart
Basecamp. These are unsigned development packages.

1. Check Settings reports 0.8.5 and Practice opens a six-pigeon match.
2. Test ambience and weapon sounds, including a Windows username with spaces
   or non-ASCII characters. Verify that the music and SFX switches work.
3. Fire a grenade, move immediately and watch the projectile and falling crates.
4. Host and join a new game with another 0.8.5 installation. Play at least
   two turns each. Restart the app and confirm the multiplayer identity persists.
5. Record the OS, Basecamp version, target and workflow run before release.
