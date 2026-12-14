# Coo d’État

A turn-based artillery game for Logos Basecamp. Lead a flock of pigeons against the computer across destructible islands, canyons and rooftops.

## Play the beta

1. Download both LGX packages from [Releases](../../releases).
2. In Basecamp, open **Package Manager** and install **Delivery Module** (0.3.3 or newer) from the Logos Official list, if you do not have it already. Basecamp does not add it for you.
3. Choose **Install Local Package** and install `coo_d_etat_core.lgx`.
4. Choose **Install Local Package** again and install `coo_d_etat.lgx`.
5. Open **Coo d’État** from the sidebar and choose **Practice**.

If the game's icon shows a red ✕, Delivery Module is missing. Install it, then restart Basecamp.

Basecamp warns that the packages are unsigned and asks you to confirm each install. That is expected for this beta.

The beta targets Apple Silicon Macs and uses unsigned LGX test packages. Live RLN claims are unverified.

Music and sound effects play on macOS. Use the ♫ and SFX buttons at the top right to turn them off.

## Controls

| Action | Keys |
|---|---|
| Walk | A / D or ← / → |
| Aim | W / S or ↑ / ↓ |
| Flap | Z or Enter |
| Charge and fire | Space |
| Choose an item | 1–9 or click |
| Guide | H |
| Pause | P |

## Build from source

With [Nix](https://nixos.org/download/) installed:

```sh
nix build "git+file://$PWD?dir=core#lgx-portable" -o result-core
nix build "git+file://$PWD?dir=ui#lgx-portable" -o result-ui
```

| Folder | What |
|---|---|
| `core/` | The rules and the game engine. `core/gk/` is the [GameKit](https://github.com/vpavlin/gamekit) SDK ([licence](LICENSES/gamekit-MIT.txt)) |
| `ui/` | The Basecamp view and artwork |
| `verifier/` | Replay verifier and recorded games |
| `tools/` | Audio and packaging scripts |
