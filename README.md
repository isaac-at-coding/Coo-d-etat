# Coo d’État

A turn-based artillery game for Logos Basecamp. Lead a flock of pigeons against the computer across destructible islands, canyons and rooftops.

## Play the beta on Apple Silicon Macs

1. In Basecamp, open **Package Manager** and choose **Manage Repositories**.
2. Add this link as a new repository:

   ```
   https://raw.githubusercontent.com/isaac-at-coding/Coo-d-etat/main/logos-repo.json
   ```

3. Go back to the package list, choose **Reload**, and install **Coo d’État**. It needs **Coo d’État Core** and **Delivery Module** (0.3.3 or newer, from the Logos Official list). Install those too if Basecamp does not add them for you. The first install can be about 450 MB, nearly all of it Logos modules.
4. Open **Coo d’État** from the sidebar and choose **Practice** for a solo match. You can also share a keyboard or invite a friend over Logos Delivery.

For updates, reload the package list and update both Core and the game. Restart Basecamp afterwards.

### Or install from files

1. Download both LGX packages from [Releases](../../releases).
2. Install **Delivery Module** from the Logos Official list, if you do not have it already.
3. Choose **Install Local Package** and install `coo_d_etat_core.lgx`, then `coo_d_etat.lgx`.

### Good to know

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
| `catalog/` | The download list Basecamp reads through `logos-repo.json` |

After publishing a new release, put its packages in `dist/` and run `python3 tools/make_catalog.py <tag> <release time>`, then push.
