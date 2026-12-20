#!/usr/bin/env python3
"""Regenerates src/web_page.h from src/web_page.html (the Plugin Manager's web page) and src/web_shell.html (the device-mode shell), both served by src/web.c."""
import json, os
H = os.path.dirname(os.path.abspath(__file__))
def conv(name, var):
    lines = open(os.path.join(H, "..", "src", name)).read().splitlines(keepends=True)
    return "static const char %s[] =\n" % var + "".join("    %s\n" % json.dumps(l, ensure_ascii=False).replace("?", "\\?") for l in lines) + "    ;\n"
out = "/* src/web_page.html and src/web_shell.html, served by src/web.c; regenerate with vst/gen_web.py */\n" + conv("web_page.html", "WEB_PAGE") + conv("web_shell.html", "WEB_SHELL")
open(os.path.join(H, "..", "src", "web_page.h"), "w").write(out)
