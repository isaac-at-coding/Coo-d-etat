# Coo d’État

A turn-based artillery game for Logos Basecamp. Lead a flock of pigeons against the computer across destructible islands, canyons and rooftops.

## Play the beta

Download both LGX packages from [Releases](../../releases). In Basecamp, open **Package Manager → Install Local Package**. Install `coo_d_etat_core.lgx` first, then `coo_d_etat.lgx`. Open **Coo d’État** and choose **Practice** to try a match.

The beta targets Apple Silicon Macs and uses unsigned LGX test packages. Live RLN claims are unverified.

Sound does not play inside Basecamp yet.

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
