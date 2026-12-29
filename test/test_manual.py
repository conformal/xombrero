#
# Copyright (c) 2026 Marco Peereboom <marco@peereboom.us>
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

"""The manual agrees with the tables in the code."""

import glob
import os
import re

from isolation import SOURCE

# names in the code that need no text in the manual
SILENT = {"1", "secviolation"}
# the default is a path or a long expression, or WebKit has it
NO_DEFAULT = {"download_dir", "include_config", "resource_dir", "url_regex",
              "userstyle", "work_dir"}
# the names of values in the manual
VALUES = {"TRUE": "1", "FALSE": "0", "NULL": "empty", "": "empty",
          "XT_BM_NORMAL": "normal", "XT_COOKIE_ALWAYS": "accept",
          "XT_DM_START": "start", "XT_EM_HYBRID": "hybrid",
          "XT_GM_CLASSIC": "classic", "XT_REFERER_ALWAYS": "always",
          "XT_STATUSBAR_URL": "url", "XT_TABS_NORMAL": "normal"}
KEYS = {"/": "slash", "?": "question", ":": "colon", "$": "dollar",
        "C-<": "C-less", "C->": "C-greater", "'.'": "period",
        "','": "comma"}
MASKS = {"0": "", "CTRL": "C-", "MOD1": "M1-", "SHFT": "S-"}


def read(name):
    with open(os.path.join(SOURCE, name), encoding="utf-8") as f:
        return f.read()


def table(name, start):
    """Return the text of a C table, without comments."""
    text = read(name)
    text = text[text.index(start):]
    return re.sub(r"/\*.*?\*/", "", text[:text.index("\n}")], flags=re.S)


def part(pattern):
    """Return the text of the manual that the pattern selects."""
    text = read("xombrero.1").replace("\\&", "")
    found = re.search(pattern, text, re.M | re.S)
    if found is None:
        raise ValueError(f"the manual has no text for {pattern}")
    return found[1]


def items(section, macro="Cm"):
    """Return the names and the text of each entry in a section."""
    found = re.findall(rf"^\.It {macro} (.*)\n((?:(?!\.It ).*\n)*)",
                       part(rf"^\.Sh {section}\n(.*?)^\.Sh "), re.M)
    return [(name, re.sub(r" ([.,])(?= |$)", r"\1", " ".join(
        re.sub(r"^\.[A-Z][a-z] ", "", x) for x in body.splitlines())), body)
        for name, body in found]


def same(t, what, code, manual):
    """Check that the code and the manual have the same names."""
    code, manual = set(code) - SILENT, set(manual) - SILENT
    t.check(code and manual, f"the test finds {what}")
    t.check(not code - manual, f"no text is missing for {what}",
            "missing: " + "; ".join(sorted(map(str, code - manual))))
    t.check(not manual - code, f"the code has all {what} of the text",
            "not in the code: " + "; ".join(sorted(map(str, manual - code))))


def test_manual_settings(t):
    """The manual has each setting with its default."""
    rows = re.findall(r'{ "(\w+)",(.*)}', table("settings.c", "rs[] = {"))
    entries = items("CONFIGURATION")
    names = [name for name, _, _ in entries]
    same(t, "settings", dict(rows), names)
    t.check(names == sorted(names), "the settings are in alphabetical order",
            [b for a, b in zip(names, names[1:]) if a > b])
    fixed = part(r"need a new start:\n\.Bd.*?\n(.*?)^\.Ed")
    same(t, "settings that need a new start",
         [name for name, row in rows if not re.search(r"\bset_\w+", row)],
         re.findall(r"\b(?!and\b|Cm\b)\w+", fixed))

    macros = dict(re.findall(r"^#define (XT_DS_\w+)[ \t]+(\S+(?: \S+)*)",
                             read("xombrero.h"), re.M))
    values = dict(re.findall(r"^\w+\s+\*?(\w+)(?:\[\w+\])?(?: = (.+?))?;",
                             read("settings.c"), re.M))
    values.update(re.findall(r"^\t+(\w+) = g_strdup\((.+)\);",
                             read("xombrero.c"), re.M))
    texts = {name: text for name, text, _ in entries}
    for name, row in rows:
        if name in NO_DEFAULT or re.search("s_page_font|XT_SF_RUNTIME", row):
            continue
        value = values.get(name) or values.get(name + "_name") or \
            values.get(name + "_mode") or \
            macros.get("XT_DS_" + name.upper(), "")
        value = macros.get(value, value).strip('()"')
        value = VALUES.get(value, value)
        found = re.search(r'The default is "?(.+?)"?[.,](?: |$)',
                          texts.get(name, ""))
        t.check(found and found[1] == value,
                f"the manual has the default of {name}",
                f"the manual has {found and found[1]}, the code {value}")


def command_tree():
    """Return the commands as nested dictionaries."""
    path = [{}]
    for name, level in re.findall(r'{ "([^"]+)",\s*(\d)',
                                  table("xombrero.c", "} cmds[] = {")):
        del path[int(level) + 1:]
        path.append(path[-1].setdefault(name, {}))
    return path[0]


def full_name(tree, command):
    """Return the complete name of a command, as cmd_execute() finds it."""
    names = []
    for word in command.lstrip("0123456789").split():
        found = [x for x in tree if x == word] or \
                [x for x in tree if x.startswith(word)]
        if not tree:
            names.append(word)      # an argument
            continue
        if len(found) != 1:
            return f"{command} (not a command)"
        names += found
        tree = tree[found[0]]
    return " ".join(names)


def all_names(tree, start=""):
    for name, below in tree.items():
        yield start + name
        yield from all_names(below, f"{start}{name} ")


def test_manual_commands(t):
    """The manual has each command and each default key."""
    tree = command_tree()
    listed = [full_name(tree, re.sub(r" (Op|Ar) .*", "", name))
              for names, _, _ in items("COMMAND PROMPT")
              for name in names.split(" , ")]
    manual, actions = set(), []
    for names, text, body in items("KEY BINDINGS"):
        action = re.search(r'^\.Pq Cm (.*)|^Alias for "(.*)"', body, re.M)
        if action is None or names == "C-MB1, MB2":
            continue    # the notation and the mouse
        action = action[1] or action[2]
        if not action.startswith(":"):
            actions.append(full_name(tree, action.replace(" [1..9]", "")))
        for key in names.split(", "):
            key = KEYS.get(key, key)
            for n in "123456789" if "[1..9]" in key else "0":
                manual.add((key.replace("[1..9]", n),
                            action.replace("[1..9]", n)))
    same(t, "commands", all_names(tree), listed + actions)

    code = re.findall(r'{ "([^"]+)",\s*(\w+),\s*\d,\s*GDK_(\w+)',
                      table("settings.c", "keys[] = {"))
    # the shift key also makes a capital letter
    simple = {(re.sub(r"^S-(?=[A-Z]$)", "", MASKS[mask] + key),
               name if name[0] == ":" else full_name(tree, name))
              for name, mask, key in code}
    same(t, "default keys", (f"{k} {a}" for k, a in simple),
         (f"{k} {a if a[0] == ':' else full_name(tree, a)}"
          for k, a in manual if k != "gg"))


def test_manual_tables(t):
    """The manual has the buffer commands, about pages and options."""
    same(t, "buffer commands",
         (name.replace("[$]", "$") for name in re.findall(
             r'{ "\^(.+?)\$",', table("xombrero.c", "} buffercmds[] = {"))),
         (name for name, _, _ in items("BUFFER COMMANDS")))
    names = dict(re.findall(r'#define (XT_URI_ABOUT_\w+)\s+\("(\w+)"\)',
                            read("xombrero.h")))
    same(t, "about pages",
         (names[name] for name in re.findall(
             r"{ (XT_URI_ABOUT_\w+)", table("about.c", "about_list[] = {"))),
         (name for name, _, _ in items("ABOUT SCREENS")))
    code = read("xombrero.c")
    same(t, "options",
         re.search(r'getopt\(argc, argv, "(.+?)"', code)[1].replace(":", ""),
         (name[0] for name, _, _ in items("DESCRIPTION", "Fl")))
    elems = code[code.index("for (p = statusbar_elems"):]
    same(t, "elements of the status bar",
         re.findall(r"case '(.)'", elems[:elems.index("illegal flag")]),
         re.findall(r"^(\S) - ", dict((name, body) for name, _, body in items(
             "CONFIGURATION"))["statusbar_elems"], re.M))
    same(t, "environment variables",
         (name for path in glob.glob(os.path.join(SOURCE, "*.c"))
          for name in re.findall(r'getenv\("(\w+)"', read(path))),
         (name for names, _, _ in items("ENVIRONMENT", "Ev")
          for name in names.split(" , ")))
