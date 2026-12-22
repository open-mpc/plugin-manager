#!/usr/bin/env python3
"""DISCOVER's shelf home (DESIGN.md, "Shelf home"): writes its widgets into layout.conf and its parameters into params.json / params.lock.

    python3 vst/make_shelf.py          then vst/make_manage.py (MANAGE is copied from DISCOVER), then the build

The block sits in [tab DISCOVER] between "# shelf home begin" and "# shelf home end", before the first card list (vst/make_rows.py only
replaces from there on). The engine's side is src/manager.c (home_field and the hk_/hn_/hp_ actions). New parameters are appended after the
existing ones (saved projects bind by index, params.lock). The tiles' screenshots are pictures (one each), listed from openmpc_shots.txt in the
r<N>_shot option order; vst/shots.py keeps them in step when the catalog grows.
Screen (layout coordinates, the list area is x 24..1256, y 210..630): kind pads 236..290, New this week 296..456, Picks 462..616."""
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
X0, TW, TG = 24, 400, 16               # three tiles 400 wide, 16 apart
NEW_Y, PICK_Y, TH = 332, 492, 124      # the tiles' tops and their height
PAD_Y, PAD_H = 236, 54


def tx(k):
    return X0 + k * (TW + TG)


def layout():
    o = []
    a = o.append
    a("# shelf home begin (vst/make_shelf.py writes this block; edit it there; it follows the rows so it is drawn over their placeholders)")
    a("art file=images/shelf_bg.svg x=24 y=210 w=1232 h=420 when=home:on")
    # the way back from a list, left of the search in the header
    a('button cx=104 cy=178 label="" key=home_show img=images/shelves_btn.svg w=150 h=44 when=home:list')
    PW, PG = 234, 15   # five pads a row: Instruments, Effects, MIDI, Addins, Apps (the engine's kind numbers 1, 2, 4, 3, 5)
    for i, (k, col, img) in enumerate(((1, "ff9a93", 1), (2, "f0b44a", 2), (4, "7fd6a8", 4), (3, "c3a6ff", 3), (5, "7fb5ff", 5))):
        x = X0 + i * (PW + PG)
        a("art file=images/pad_%d.svg x=%d y=%d w=%d h=54 when=home:on" % (img, x, PAD_Y, PW))
        a('readout box=0 w=70 h=30 cx=%d cy=%d label="" key=hk_n%d tsize=22 tweight=bold tcolor=%s talign=right tpad=0 when=home:on'
          % (x + PW - 16 - 35, PAD_Y + 26, k, col))
        a('button cx=%d cy=%d label="" key=hk_open%d img=images/hit_pad.svg w=%d h=54 when=home:on' % (x + PW // 2, PAD_Y + 27, k, PW))
    # an app's page (info only; the Apps list itself is the card rows): over the list, back left of the title
    a("art file=images/app_panel.svg x=24 y=210 w=1232 h=420 when=apps:detail")
    a('button cx=100 cy=250 label="" key=app_back img=images/btn_back.svg w=120 h=48 when=apps:detail')
    a('readout box=0 w=900 h=50 cx=%d cy=248 label="" key=app_dt tsize=46 tweight=bold tcolor=ececed talign=left tpad=0 when=apps:detail' % (190 + 450))
    a('readout box=0 w=900 h=26 cx=%d cy=286 label="" key=app_db tsize=24 tweight=regular tcolor=b4b7bc talign=left tpad=0 when=apps:detail' % (190 + 450))
    a('readout box=0 w=900 h=26 cx=%d cy=316 label="" key=app_dv tsize=22 tweight=bold tcolor=9da1a7 talign=left tpad=0 when=apps:detail' % (190 + 450))
    for j in range(4):
        a('readout box=0 w=1100 h=30 cx=%d cy=%d label="" key=app_d%d tsize=28 tweight=regular tcolor=d6d8db talign=left tpad=0 when=apps:detail' % (60 + 550, 380 + j * 32, j + 1))
    a('readout box=0 w=1100 h=26 cx=%d cy=520 label="" key=app_dl tsize=22 tweight=regular tcolor=7fb5ff talign=left tpad=0 when=apps:detail' % (60 + 550))
    a('readout box=0 w=1100 h=26 cx=%d cy=566 label="" key=app_dn tsize=22 tweight=regular tcolor=9da1a7 talign=left tpad=0 when=apps:detail' % (60 + 550))
    # New this week: heading, the tiles' pager and SEE ALL NEW
    a('readout box=0 w=700 h=26 cx=%d cy=311 label="" key=hn_head tsize=21 tweight=bold tcolor=9da1a7 talign=left tpad=0 when=home:on' % (X0 + 350))
    a('button cx=980 cy=311 label="" key=hn_prev img=images/arrow_left.svg w=34 h=34 when=hn_less:on')
    a('button cx=980 cy=311 label="" key=hn_prev img=images/arrow_left_dim.svg w=34 h=34 when=hn_less:off')
    a('readout box=0 w=70 h=26 cx=1030 cy=311 label="" key=hn_pg tsize=21 tweight=bold tcolor=ececed talign=center tpad=0 when=home:on')
    a('button cx=1080 cy=311 label="" key=hn_next img=images/arrow_right.svg w=34 h=34 when=hn_more:on')
    a('button cx=1080 cy=311 label="" key=hn_next img=images/arrow_right_dim.svg w=34 h=34 when=hn_more:off')
    a('button cx=1186 cy=311 label="" key=hn_all img=images/seeall_btn.svg w=140 h=32 when=home:on')
    for k in range(1, 4):
        x, y = tx(k - 1), NEW_Y
        n = "hn%d_" % k
        a("art file=images/tile_new.svg x=%d y=%d w=400 h=124 when=%svis:on" % (x, y, n))
        a("picture x=%d y=%d w=136 h=68 key=%sshot fit=stretch files=\",\"" % (x + 12, y + 14, n))
        a("art file=images/tile_new.svg x=%d y=%d w=400 h=124 when=%sns:on" % (x, y, n))   # under the initials' plate (same condition)
        a('readout box=0 w=136 h=40 cx=%d cy=%d label="" key=%sinit tsize=38 tweight=bold tcolor=ececed talign=center tpad=0 when=%sns:on'
          % (x + 80, y + 46, n, n))
        a('readout box=0 w=130 h=22 cx=%d cy=%d label="" key=%sb tsize=19 tweight=bold tcolor=1a1205 talign=center tpad=0 when=%svis:on' % (x + 80, y + 103, n, n))
        a('readout box=0 w=224 h=34 cx=%d cy=%d label="" key=%st tsize=31 tweight=bold tcolor=ececed talign=left tpad=0 when=%svis:on' % (x + 276, y + 28, n, n))
        a('readout box=0 w=224 h=26 cx=%d cy=%d label="" key=%ss tsize=22 tcolor=b4b7bc talign=left tpad=0 when=%svis:on' % (x + 276, y + 54, n, n))
        a('readout box=0 w=224 h=26 cx=%d cy=%d label="" key=%sw tsize=22 tcolor=9da1a7 talign=left tpad=0 when=%svis:on' % (x + 276, y + 76, n, n))
        a('readout box=0 w=222 h=26 cx=%d cy=%d label="" key=%sc tsize=21 tweight=bold tcolor=ececed talign=center tpad=0 when=%svis:on' % (x + 276, y + 103, n, n))
        a('button cx=%d cy=%d label="" key=hn_open%d img=images/hit_tile.svg w=400 h=124 when=%svis:on' % (x + 200, y + 62, k, n))
    # the Picks label: a button picture (art would sit under the hidden rows' plates)
    a('button cx=%d cy=476 label="" key=noop img=images/picks_label.svg w=620 h=24 when=home:on' % (X0 + 310))
    # Picks: the tiles carry the install button (the cards' own pictures)
    for k in range(1, 4):
        x, y = tx(k - 1), PICK_Y
        n = "hp%d_" % k
        a("art file=images/tile_pick.svg x=%d y=%d w=400 h=124 when=%svis:on" % (x, y, n))
        a("picture x=%d y=%d w=136 h=68 key=%sshot fit=stretch files=\",\"" % (x + 12, y + 14, n))
        a("art file=images/tile_pick.svg x=%d y=%d w=400 h=124 when=%sns:on" % (x, y, n))
        a('readout box=0 w=136 h=40 cx=%d cy=%d label="" key=%sinit tsize=38 tweight=bold tcolor=ececed talign=center tpad=0 when=%sns:on'
          % (x + 80, y + 46, n, n))
        a('readout box=0 w=224 h=34 cx=%d cy=%d label="" key=%st tsize=31 tweight=bold tcolor=ececed talign=left tpad=0 when=%svis:on' % (x + 276, y + 22, n, n))
        a('readout box=0 w=224 h=26 cx=%d cy=%d label="" key=%ss tsize=22 tcolor=b4b7bc talign=left tpad=0 when=%svis:on' % (x + 276, y + 46, n, n))
        a('readout box=0 w=224 h=24 cx=%d cy=%d label="" key=%sok tsize=21 tcolor=7fd6a8 talign=left tpad=0 when=%svis:on' % (x + 276, y + 68, n, n))
        a('button cx=%d cy=%d label="" key=hp_open%d img=images/hit_tile.svg w=400 h=124 when=%svis:on' % (x + 200, y + 62, k, n))
        for st, img in (("install", "btn_install"), ("update", "btn_update"), ("installed", "btn_installed"), ("q_install", "btn_q_install"),
                        ("q_update", "btn_q_update"), ("q_remove", "btn_q_remove"), ("disabled", "btn_disabled"),
                        ("register", "btn_register"), ("q_register", "btn_q_register")):
            a('button cx=%d cy=%d label="" key=hp_act%d img=images/%s.svg w=150 h=40 when=%sstate:%s' % (x + 276, y + 101, k, img, n, st))
    a("# shelf home end")
    return o


def backdrop():
    return ["# shelf backdrop begin (vst/make_shelf.py)",
            "art file=images/list_bg.svg x=24 y=210 w=1232 h=420 when=home:list",
            "# shelf backdrop end"]


def params(r1_state):
    ps = []
    onoff = lambda k, name: ps.append({"key": k, "name": name, "options": ["off", "on"]})   # noqa: E731
    text = lambda k, name: ps.append({"key": k, "name": name, "type": "readout", "display": "string"})   # noqa: E731
    trig = lambda k, name: ps.append({"key": k, "name": name, "type": "trigger", "momentary": True})   # noqa: E731
    ps.append({"key": "home", "name": "Shelf home", "options": ["off", "on", "list"]})
    ps.append({"key": "apps", "name": "Apps list", "options": ["off", "list", "detail"]})   # detail: one app's page
    trig("app_back", "Back from an app")
    for f, what in (("dt", "title"), ("db", "by"), ("dv", "version"), ("d1", "summary 1"), ("d2", "summary 2"), ("d3", "summary 3"), ("d4", "summary 4"), ("dl", "link"), ("dn", "note")):
        text("app_" + f, "App page " + what)
    for k in range(1, 6):   # pads 4 (MIDI) and 5 (Apps) came with the STYLE menu
        text("hk_n%d" % k, "Kind pad %d count" % k)
        trig("hk_open%d" % k, "Kind pad %d" % k)
    trig("kind_pick5", "Filter 5")
    trig("kind_pick6", "Filter 6")
    # the STYLE menu of the chosen kind (engine: style_list): a chip, and up to 16 rows (1 is All) with their counts
    onoff("style_show", "STYLE chip shown")
    onoff("style_open", "STYLE menu open")
    text("style_txt", "STYLE chip text")
    ps.append({"key": "style_hl", "name": "STYLE menu selection", "options": ["none"] + ["r%d" % i for i in range(1, 17)]})
    trig("style_btn", "STYLE chip")
    for k in range(1, 17):
        text("style_name%d" % k, "STYLE row %d" % k)
        text("style_cnt%d" % k, "STYLE row %d count" % k)
        trig("style_pick%d" % k, "STYLE row %d" % k)
    text("hn_head", "New this week heading")
    text("hn_pg", "New this week page")
    ps.append({"key": "hn_more", "name": "New this week next page", "options": ["off", "on", "hide"]})   # hide: no shelf, no arrow
    ps.append({"key": "hn_less", "name": "New this week previous page", "options": ["off", "on", "hide"]})
    trig("hn_next", "New this week next")
    trig("hn_prev", "New this week previous")
    trig("hn_all", "See all new")
    trig("home_show", "Back to the shelves")
    for k in range(1, 4):
        n = "hn%d_" % k
        onoff(n + "vis", "New tile %d shown" % k)
        onoff(n + "batch", "New tile %d is a batch" % k)
        onoff(n + "ns", "New tile %d has no screenshot" % k)
        ps.append({"key": n + "kind", "name": "New tile %d kind" % k, "options": ["none", "one", "batch"]})
        for f, what in (("t", "title"), ("s", "line 2"), ("w", "line 3"), ("b", "badge"), ("init", "initials"), ("c", "button text")):
            text(n + f, "New tile %d %s" % (k, what))
        trig("hn_open%d" % k, "New tile %d" % k)
    for k in range(1, 4):
        n = "hp%d_" % k
        onoff(n + "vis", "Pick %d shown" % k)
        onoff(n + "ns", "Pick %d has no screenshot" % k)
        ps.append({"key": n + "state", "name": "Pick %d state" % k, "options": list(r1_state)})
        for f, what in (("t", "name"), ("s", "developer"), ("ok", "tested on"), ("init", "initials")):
            text(n + f, "Pick %d %s" % (k, what))
        trig("hp_open%d" % k, "Pick %d details" % k)
        trig("hp_act%d" % k, "Pick %d action" % k)
    return ps


def main():
    # parameters: appended once (the picture options are shots.py's; here a placeholder it replaces)
    pj = os.path.join(HERE, "params.json")
    p = json.load(open(pj))
    have = {x["key"] for x in p["params"]}
    r1_state = next(x for x in p["params"] if x["key"] == "r1_state")["options"]
    shots = next(x for x in p["params"] if x["key"] == "r1_shot")["options"]
    new = [x for x in params(r1_state) if x["key"] not in have]
    for k in range(1, 4):
        for pre in ("hn", "hp"):
            key = "%s%d_shot" % (pre, k)
            if key not in have:
                new.append({"key": key, "name": "%s %d screenshot" % ("New tile" if pre == "hn" else "Pick", k), "options": list(shots)})
    p["params"] += new
    open(pj, "w").write(json.dumps(p, indent=1) + "\n")
    lock = os.path.join(HERE, "params.lock")
    keys = [l.strip() for l in open(lock) if l.strip()]
    add = [x["key"] for x in new if x["key"] not in keys]
    if add:
        open(lock, "w").write("\n".join(keys + add) + "\n")

    # layout: the backdrop before the first card list of DISCOVER, the shelf block after the last row (make_rows.py replaces the rows between)
    lc = os.path.join(HERE, "layout.conf")
    lines = open(lc).read().split("\n")
    for begin, end in (("# shelf home begin", "# shelf home end"), ("# shelf backdrop begin", "# shelf backdrop end")):
        while True:
            a = next((i for i, l in enumerate(lines) if l.startswith(begin)), None)
            if a is None:
                break
            del lines[a:lines.index(end, a) + 1]
    a = lines.index("[tab DISCOVER]")
    b = lines.index("[tab LOCATIONS]")
    ids = [x.strip() for x in open(os.path.join(HERE, "openmpc_shots.txt")) if x.strip()]
    flist = ",".join("images/shots/%s.png" % i for i in ids)
    blk = [re.sub(r'files=","', 'files=",%s"' % flist, l) if l.startswith("picture ") else l for l in layout()]
    last = max(i for i in range(a, b) if re.search(r"key=r\d_more\b", lines[i]))
    lines[last + 1:last + 1] = blk
    first = next(i for i in range(a, b) if re.match(r"list x=24 y=\d+ .*key=card1\b", lines[i]))
    lines[first:first] = backdrop()
    open(lc, "w").write("\n".join(lines))
    print("shelf home: %d layout lines, %d new params" % (len(blk) + len(backdrop()), len(new)))


if __name__ == "__main__":
    main()
