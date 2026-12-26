#!/usr/bin/env python3
"""Writes src/pmbuttons.h: for each MPC model, the notes of the buttons that change what MPC shows (the Manager leaves the screen on them) and
of the data wheel's press, from the controller-mode maps of Akai's MPC SDK (MIT licence).
    python3 tools/gen_pmbuttons.py <mpc-sdk>/features/protocols/controller-mode-midi/data > src/pmbuttons.h"""
import glob, json, os, sys

SCREENS = """menu main arrange program_edit program_mix pad_mixer channel_mixer mix mixer sample_edit sequence_edit song sampler next_seq
step_seq pad_perform pad_mute track_mute browse load save sounds xyfx matrix clip launch note knobs navigate edit chop""".split()

maps = []
for f in sorted(glob.glob(os.path.join(sys.argv[1], "*.json"))):
    d = json.load(open(f))
    c = {x["control"]: x.get("notes") or [] for x in d["controls"]}
    leave = sorted({n for k in SCREENS for n in c.get(k, [])})
    # the Force has no cursor_centre: its wheel press is the Enter note
    press = sorted(set(c.get("cursor_centre") or c.get("keypad_enter") or []))
    maps.append((d["map"], leave, press))

print("/* Made by tools/gen_pmbuttons.py from the button maps of Akai's MPC SDK (MIT licence): do not edit. */")
print("#ifndef PM_BUTTONS_H\n#define PM_BUTTONS_H")
print("typedef struct { const char *model; unsigned char press[2]; unsigned char leave[32]; } pm_model_t;   /* 0 ends a list early (note 0 is no screen button on any model we list) */")
print("static const pm_model_t pm_models[] = {")
for name, leave, press in maps:
    leave = [n for n in leave if n]
    assert len(leave) <= 31 and 1 <= len(press) <= 2, (name, leave, press)
    print('    { "%s", { %s }, { %s } },' % (name, ", ".join(map(str, press)), ", ".join(map(str, leave))))
print("};\n#endif")
