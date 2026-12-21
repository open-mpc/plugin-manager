#!/usr/bin/env python3
"""A thumbnail pack for a released Plugin Manager (DESIGN.md 6c): the skin files that a rebuild with newer catalog screenshots changed.

  thumbs_pack.py <released plugin folder> <rebuilt plugin folder> <out dir> --version 2.2.0 --rev 202611301200
                 [--params-old released/params.json --params-new rebuilt/params.json]

Each folder holds "Plugin Skins.dark" and "Plugin Skins.light" (the release zip's plugin folder, and vst/build/skin/<folder>/ after
vst/build_themes.sh at the release's tag with the new thumbnails). Writes <out>/thumbs-pack.zip with every file of the rebuilt skin that the
released one lacks or has with other bytes: as common/<file> when both themes need it with the same bytes (the screenshots), else as
<theme>/<file> (the device lays common/ and then <theme>/ over each skin), and <theme>/.thumbs-manifest (sha256sum -c lines for every
file of the rebuilt skin, so the device can check the result is whole), and <out>/thumbs-pack.json (version, rev, ids, new ids, the zip's
sha256 and size). Nothing is deleted on the device: a file nothing references costs disk only.

Refuses (exit 2) when the released skin has no openmpc_shots.txt (a release from before the fixed capacity: its option counts follow its
ids, so no other skin fits it) or when the parameters differ in anything but the shot options' labels: the pack's skin must bind the same
parameters, by index and option count, as the plugin binary on the device."""
import argparse
import hashlib
import json
import os
import re
import sys
import zipfile

THEMES = ("dark", "light")
SHOT_KEY = re.compile(r"^(r\d+_shot|d_shot|h[np]\d_shot)$")


def files(root):
    out = {}
    for d, _, fs in os.walk(root):
        for f in fs:
            p = os.path.join(d, f)
            out[os.path.relpath(p, root)] = p
    return out


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def ids(skin):
    p = os.path.join(skin, "openmpc_shots.txt")
    return [x.strip() for x in open(p) if x.strip()] if os.path.isfile(p) else None


def same_params(old, new):
    """None when the two params.json bind alike (same keys in order, same option counts, labels may differ only in shot options)."""
    a, b = json.load(open(old))["params"], json.load(open(new))["params"]
    if [x["key"] for x in a] != [x["key"] for x in b]:
        return "the parameter keys differ"
    for x, y in zip(a, b):
        if len(x.get("options") or []) != len(y.get("options") or []):
            return "%s: %d options, the release has %d" % (x["key"], len(y.get("options") or []), len(x.get("options") or []))
        if not SHOT_KEY.match(x["key"]) and x != y:
            return "%s differs from the release" % x["key"]
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("old"); ap.add_argument("new"); ap.add_argument("out")
    ap.add_argument("--version", required=True); ap.add_argument("--rev", required=True, type=int)
    ap.add_argument("--params-old"); ap.add_argument("--params-new")
    a = ap.parse_args()
    if bool(a.params_old) != bool(a.params_new):
        sys.exit("give both --params-old and --params-new, or neither")
    if a.params_old:
        why = same_params(a.params_old, a.params_new)
        if why:
            print("no pack: %s" % why, file=sys.stderr); sys.exit(2)
    os.makedirs(a.out, exist_ok=True)
    zp = os.path.join(a.out, "thumbs-pack.zip")
    total, new_ids, n_ids = 0, [], None
    need = {}   # theme -> {rel: (path, sha)} of the files that theme's skin must get
    mans = {}
    with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for t in THEMES:
            o, n = os.path.join(a.old, "Plugin Skins." + t), os.path.join(a.new, "Plugin Skins." + t)
            if not os.path.isdir(o) or not os.path.isdir(n):
                sys.exit("no Plugin Skins.%s in %s or %s" % (t, a.old, a.new))
            if ids(o) is None:
                print("no pack: the released skin has no openmpc_shots.txt (a release before the fixed thumbnail capacity)", file=sys.stderr); sys.exit(2)
            ni = ids(n)
            if ni is None:
                sys.exit("the rebuilt skin has no openmpc_shots.txt")
            if n_ids is None:
                n_ids, new_ids = len(ni), [i for i in ni if i not in set(ids(o))]
            of, nf = files(o), files(n)
            man, need[t] = [], {}
            for rel in sorted(nf):
                if rel == ".thumbs-manifest":
                    continue
                h = sha(nf[rel])
                man.append("%s  %s\n" % (h, rel))
                if rel not in of or sha(of[rel]) != h:
                    need[t][rel] = (nf[rel], h)
            mans[t] = "".join(man)
        common = {r for r in need[THEMES[0]] if all(need[t].get(r, (0, 0))[1] == need[THEMES[0]][r][1] for t in THEMES)}
        for r in sorted(common):
            z.write(need[THEMES[0]][r][0], "common/" + r); total += 1
        for t in THEMES:
            for r in sorted(need[t]):
                if r not in common:
                    z.write(need[t][r][0], t + "/" + r); total += 1
            z.writestr(t + "/.thumbs-manifest", mans[t])
    meta = {"version": a.version, "rev": a.rev, "ids": n_ids, "new": new_ids, "files": total,
            "sha256": sha(zp), "size": os.path.getsize(zp)}
    json.dump(meta, open(os.path.join(a.out, "thumbs-pack.json"), "w"), indent=1)
    print("thumbs-pack.zip: %d files changed, %d new ids (%s), %d bytes" % (total, len(new_ids), " ".join(new_ids) or "none", meta["size"]))


if __name__ == "__main__":
    main()
