#!/usr/bin/env bash
# Live duel over the real Logos Delivery 0.4 (logos.test): two isolated logosctl 0.4 sessions (A hosts,
# B joins by invite), each with the official Delivery + RLN modules and coo_d_etat_core. Every frame is
# a real `logosctl call … frame`, so turns play slowly; it stops once each side has played TURNS turns.
# usage: PROBE_LGX=coo_d_etat_core.lgx DEPS=... LOGOSCTL=... TURNS=2 core/test/live/two-node.sh
set -euo pipefail
export M=coo_d_etat_core
export COO_DUEL_DEADLINE_MS=${COO_DUEL_DEADLINE_MS:-1200000}   # frames here are ~1/s, not 30/s
source "$(dirname "$0")/lib.sh"
M=coo_d_etat_core
node_up() { true; }   # the core starts its Delivery node with the first match
setup_sessions
TURNS=${TURNS:-2}
A=$(call a newGame 'str:{"practice":true,"duel":"host","setup":{"teamSize":2,"turnSeconds":10}}')
ID=$(echo "$A" | field gameId); INV=$(echo "$A" | field invite)
log "A hosts $ID, invite ${INV:0:12}…(${#INV})"
B=$(call b newGame "str:{\"practice\":true,\"duel\":\"join\",\"invite\":\"$INV\"}")
log "B joins: $(echo "$B" | field gameId) side $(echo "$B" | field side)"
python3 - "$ID" "$TURNS" "$R" "$LOGOSCTL" <<'PY'
import json, os, subprocess, sys, time
gid, turns, R, ctl = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
def call(s, *args):
    env = dict(os.environ, HOME=f"{R}/{s}/home", LOGOSCTL_CONFIG_DIR=f"{R}/{s}/cfg", QT_QPA_PLATFORM="offscreen")
    out = subprocess.run(["timeout", "60", ctl, "call", "coo_d_etat_core", *args, "-j"], env=env, capture_output=True, text=True).stdout
    raw = [l for l in out.strip().splitlines() if l.strip()]
    d = json.loads(raw[-1]); r = d.get("result", d) if isinstance(d, dict) else d
    while isinstance(r, str): r = json.loads(r)
    return r
last = {"a": None, "b": None}; f = {"a": {}, "b": {}}
t0 = time.time(); seen = {}
def move(fr):
    if not fr or fr.get("waiting") or fr.get("over"): return "{}"
    st = fr.get("stats", {})
    return '{"slot":9}' if st.get("weapon") != 9 else '{"fire":true}'
while time.time() - t0 < 1800:
    for s in "ab":
        f[s] = call(s, "frame", f"str:{gid}", f"str:{move(f[s])}")
        st = f[s].get("stats", {})
        key = (f[s].get("waiting"), st.get("turns"), st.get("activeTeam"), f[s].get("over"), f[s].get("closed"))
        if key != last[s]:
            print(f"[{time.time()-t0:7.1f}s] {s}: tick {f[s].get('tick')} turns {st.get('turns')} active {st.get('activeTeam')} "
                  f"waiting {f[s].get('waiting')!r} over {f[s].get('over')} closed {f[s].get('closed')}", flush=True)
            last[s] = key
            if st.get("turns") is not None and (s, st.get("turns")) not in seen: seen[(s, st.get("turns"))] = time.time() - t0
    ta, tb = f["a"].get("stats", {}).get("turns", 0), f["b"].get("stats", {}).get("turns", 0)
    if f["a"].get("closed") or f["b"].get("closed"): print("FAIL closed"); sys.exit(1)
    if f["a"].get("over") and f["b"].get("over"):
        print(f"FAIL: the match ended early (A won {f['a'].get('won')}, B won {f['b'].get('won')}, why {f['a'].get('why')!r})"); sys.exit(1)
    if ta >= 2 * turns and tb >= 2 * turns and not f["a"].get("waiting") and not f["b"].get("waiting"):
        print(f"OK: both at turn {ta}/{tb}, ticks {f['a'].get('tick')}/{f['b'].get('tick')}")
        for n in range(1, ta + 1):
            if ("a", n) in seen and ("b", n) in seen:
                print(f"  turn {n}: A at {seen[('a', n)]:.1f}s, B at {seen[('b', n)]:.1f}s")
        sys.exit(0)
print("FAIL timeout"); sys.exit(1)
PY
rc=$?
for s in a b; do log "$s data: $(ls $R/$s/home -R 2>/dev/null | grep -c '\.log$') room logs"; done
exit $rc
