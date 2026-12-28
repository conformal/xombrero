#
# Copyright (c) 2026 Marco Peereboom
#
# Permission to use, copy, modify, and distribute this software for any
# purpose with or without fee is hereby granted, provided that the above
# copyright notice and this permission notice appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
# WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
# ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
# ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
# OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

"""The sample files: xombrero.conf and the lists of headers."""

import json
import os
import re

from isolation import SOURCE
from server import OTHER

# These settings have no effect, so xombrero.conf does not show them.
NO_EFFECT = {"enable_plugins", "enable_plugin_whitelist", "pl_wl"}
# The default is empty, is a list, or depends on the installation.
EXAMPLES = {"default_script", "external_editor", "force_https",
            "gnutls_priority_string", "http_proxy", "resource_dir",
            "ssl_ca_file", "userstyle"}
MODIFIERS = {"0": "", "SHFT": "S-", "CTRL": "C-", "MOD1": "M1-"}
# The names in the code of the values in xombrero.conf.
VALUES = {"XT_COOKIE_ALWAYS": "accept",
          "XT_COOKIE_NO_THIRD_PARTY": "no3rdparty",
          "XT_REFERER_ALWAYS": "always",
          "XT_REFERER_SAME_DOMAIN": "same-domain",
          "XT_TABS_NORMAL": "normal", "XT_TABS_COMPACT": "compact"}


def source(name):
    with open(os.path.join(SOURCE, name), encoding="utf-8") as file:
        return file.read()


def entries(text):
    """Return the settings of a sample file, also those in a comment."""
    return re.findall(r"^(?:# ?)?([a-z_]+)[ \t]*=[ \t]*(\S.*)$", text, re.M)


def mode_in_code(name, mode):
    """Return the values that a mode sets in the C code."""
    body = re.search(rf'^set_{name}\(.*?"{mode}"\)\) {{(.*?)}}',
                     source("settings.c"), re.M | re.S)[1]
    return {key.replace("referer_mode", "referer"): VALUES.get(value, value)
            for key, value in re.findall(r"(\w+)\s*= (\w+);", body)
            if key != name and key not in NO_EFFECT}


def mode_in_sample(name, mode):
    """Return the values that xombrero.conf shows for a mode."""
    text = source("xombrero.conf").split(f'"{name} = {mode}" are:')[1]
    return dict(entries(re.search(r"\n\n(.*?)\n\n", text, re.S)[1]))


def test_config_tables(t):
    """xombrero.conf has all settings, modes and keys of the code."""
    code = source("settings.c")
    sample = entries(source("xombrero.conf"))
    table = re.search(r"\nstruct settings\t+rs.*?\n};", code, re.S)[0]
    known = set(re.findall(r'^\t{ "(\w+)"', table, re.M))
    shown = {name for name, _ in sample}
    t.check(len(known) > 90 and known - shown == NO_EFFECT,
            "xombrero.conf has each setting that has an effect",
            sorted(known - shown ^ NO_EFFECT))
    t.check(not shown - known, "xombrero.conf has no other name",
            sorted(shown - known))

    for name, mode in (("gui_mode", "classic"), ("gui_mode", "minimal"),
                       ("browser_mode", "normal"),
                       ("browser_mode", "whitelist")):
        wanted = mode_in_code(name, mode)
        found = mode_in_sample(name, mode)
        t.check(wanted and wanted == found,
                f"the list of {name} = {mode} is correct",
                sorted(wanted.items() ^ found.items()))

    table = re.search(r"\nstruct key_binding\tkeys.*?\n};", code, re.S)[0]
    wanted = sorted(
        f"{command},{'!' * int(entry)}{MODIFIERS[mask]}{key}"
        for command, mask, entry, key in re.findall(
            r'{ "([^"]+)",\s*(\w+),\s*(\d),\s*GDK_(\w+)', table))
    found = sorted(value for name, value in sample
                   if name == "keybinding" and value != "clearall")
    t.check(len(wanted) > 80 and wanted == found,
            "the list of the default keys is correct",
            sorted(set(wanted) ^ set(found)))


def test_config_defaults(t):
    """A line with 0 or 1 is not the default; each other line is."""
    b = t.browser(prepare=lambda b: b.write(".xombrero.conf", "\n"))
    b.shows("Favorites", "the browser starts without a setting")
    b.open("about:set", "Settings")
    default, start = {}, 0
    while True:     # a title is too short for all rows
        rows = json.loads(b.value(
            "JSON.stringify([...document.querySelectorAll('tr')].map(r=>"
            "[...r.cells].map(c=>c.textContent.trim()))"
            ".filter(r=>r.length==2&&r[0]!='keybinding')"
            f".slice({start},{start + 10}))"))
        if not rows:
            break
        default.update(rows)
        start += 10
    # the lists of the modes and of the keys have another rule
    text = source("xombrero.conf").split("## ADVANCED GUI SETTINGS")[0]
    shown = {}
    for name, value in entries(text):
        shown.setdefault(name, value)
    compared = [name for name in shown
                if name in default and name not in EXAMPLES]
    t.check(len(compared) > 50, "the browser shows the defaults", compared)
    for name in compared:
        value, found = shown[name], default[name].replace(b.home, "~")
        if value in ("0", "1") and name != "minimum_font_size":
            ok = found == str(1 - int(value))
        elif re.fullmatch(r"[0-9.]+", value):
            ok = float(found) == float(value)
        else:
            ok = found == value
        t.check(ok, f"xombrero.conf is correct for {name}",
                f"the file has {value}, the default is {found}")


def test_config_all(t):
    """The browser accepts each line of xombrero.conf."""
    def prepare(b):
        # these files are not there without an installation
        b.write(".xombrero.conf", "".join(
            f"{name}={value}\n" for name, value
            in entries(source("xombrero.conf"))
            if name not in ("ssl_ca_file", "resource_dir")))

    b = t.browser(url="about:about", prepare=prepare)
    b.shows("About", "the browser starts with all lines")
    b.open("about:startpage", "Welcome", "the browser reports no bad line")
    text = b.value("document.body.innerText")
    t.check("Exception" not in text, "the list of errors is empty", text)


def test_header_lists(t):
    """anonymize_headers sends two headers that belong together."""
    agents = [value for _, value in entries(source("user-agent-headers"))]
    accepts = [value for _, value in entries(source("http-accept-headers"))]
    t.check(20 <= len(agents) == len(accepts),
            "each User-Agent header has an Accept header",
            f"{len(agents)} and {len(accepts)}")
    pairs = list(zip(agents, accepts))
    b = t.browser("anonymize_headers=1\n", t.url("/headers", id="a"))
    b.shows("Headers a", "the browser reads the lists")
    b.open("/headers", "Headers b", id="b", host=OTHER)
    for ident in "ab":
        headers = t.server.requests("/headers", id=ident)[0].headers
        pair = headers["User-Agent"], headers["Accept"]
        t.check(pair in pairs, "the two headers are from one browser", pair)
