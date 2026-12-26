#!/usr/bin/env python3
# patch_installer.py <add-in release folder> [--os-check]: what the Plugin Manager 3 add-in needs beyond the shared installer, put into its
# install.sh (SHA256SUMS follows): addin/replace-old.sh before anything is written, and with --os-check a refusal of MPC OS older than 3.11.
import hashlib, os, sys

folder = sys.argv[1]
script = os.path.join(folder, "install.sh")
s = open(script).read()


def insert(text, mark, block, after):
    assert text.count(mark) == 1, "the shared installer changed: no place for %r" % mark
    return text.replace(mark, mark + block if after else block + mark)


if "--os-check" in sys.argv[2:]:
    s = insert(s, 'cd "$(dirname "$0")"\n', '''v=$(head -n 1 "${PM_OS_FILE:-/usr/share/Akai/SME0/VERSION}" 2>/dev/null)
case "$v" in [12].*|3.[0-9].*|3.10.*) echo "error: Plugin Manager 3 needs MPC OS 3.11 or later; this one has $v. Nothing was changed." >&2; exit 1 ;; esac
''', True)
s = insert(s, 'mkdir -p "$DIR"\n# however this ends', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "addin", "replace-old.sh")).read(), False)
open(script, "w").write(s)
sums = os.path.join(folder, "SHA256SUMS")
line = "%s  install.sh\n" % hashlib.sha256(s.encode()).hexdigest()
lines = [line if l.endswith("  install.sh\n") else l for l in open(sums)]
assert line in lines, "no install.sh line in SHA256SUMS"
open(sums, "w").writelines(lines)
