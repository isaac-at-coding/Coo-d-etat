# Coo d’État

A turn-based artillery game for Logos Basecamp. Lead a flock of pigeons across destructible islands, canyons and rooftops. Play against the computer, share a keyboard or invite a friend over Logos Delivery.

## Local GameKit multiplayer (0.8.0)

Adapted from vpavlin's PR #1. Install both 0.8.0 packages on both Macs. Create a new invite. Online turns default to 20 seconds. The opponent normally receives a complete turn, then watches movement and aiming at 1.5× and action at normal speed. Long input streams may be split. Leaving awards the match to the opponent. A missed turn can be recovered within the deadline (three minutes plus twice the configured turn length).

The game uses gk::mp over Delivery. The separate real-time simulation in core/test/rt_duel.sh requires GK_SDK_DIR pointing to GameKit's SDK (tested at dba21cc). It exercises gk::rt with the game engine on a simulated network. The packaged UI does not provide real-time rooms.

## Play the game on Apple Silicon Macs

1. In Basecamp, open **Package Manager** and choose **Manage Repositories**.
2. Add this link as a new repository:

   ```
   https://raw.githubusercontent.com/isaac-at-coding/Coo-d-etat/main/logos-repo.json
   ```

3. Go back to the package list, choose **Reload**, and install **Coo d’État**. It needs **Coo d’État Core** and **Delivery Module** (0.4.0 or newer, from the Logos Official list). Install those too if Basecamp does not add them for you. The first install can be about 450 MB, nearly all of it Logos modules.
4. Open **Coo d’État** from the sidebar and choose **Practice** for a solo match. You can also share a keyboard or invite a friend over Logos Delivery.

For updates, reload the package list and update both Core and the game. Restart Basecamp afterwards.

### Playing with a friend

Both players should install both **0.8.0** packages and create a fresh invite. The sudden death rules have changed since the previous public beta. On islands, the sea now rises between turns only, after movement and impacts have finished.

Private matches use Logos Delivery and do not award RLN membership. If the connection drops, leave the match open while the game tries to reconnect. Loopback tests covered shuffled and duplicate messages. Live two-Mac testing is pending.

### Or install from files

1. Download both LGX packages from [Releases](https://github.com/isaac-at-coding/Coo-d-etat/releases).
2. Install **Delivery Module** from the Logos Official list, if you do not have it already.
3. Choose **Install Local Package** and install `coo_d_etat_core.lgx`, then `coo_d_etat.lgx`.

### Good to know

A flock shares at most 300 hit points: up to three birds have 100 each, in flocks of four, five and six it is 75, 60 and 50.

If the game's icon shows a red ✕, Delivery Module is missing. Install it, then restart Basecamp.

Basecamp warns that the packages are unsigned and asks you to confirm each install. That is expected for this beta.

Live RLN claims are unverified.

Music and sound effects play on macOS. Use the ♫ and SFX buttons at the top right to turn them off.

## Controls

| Action | Keys |
|---|---|
| Walk | A / D or ← / → |
| Aim | W / S or ↑ / ↓ |
| Flap | Z or Enter |
| Charge and fire | Space |
| Fast-forward while watching | hold Space |
| End the turn | hold E (a tap while retreating) |
| Choose an item | 1–9 or click |
| Guide | H |
| Pause | P or Esc |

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
