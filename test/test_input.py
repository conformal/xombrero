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

"""Input modes, the focus, text entries and the external editor."""

import re

import sys

from timing import wait_for

EDITOR = "external_editor={home}/editor.sh <file>\n"


def submitted(t, **query):
    """Wait for the form page that was sent with these values."""
    return wait_for(lambda: t.server.requests("/headers", **query))


def test_insert_mode(t):
    """In insert mode the keys go to the page, not to the browser."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "the page loads")
    b.key("i")
    b.shows("Focus", "i starts the insert mode in the first entry")
    b.type("jjG:x")
    b.key("Return")
    b.shows("Headers", "Return sends the form")
    t.check(submitted(t, q="jjG:x"), "the form has the typed text",
            t.server.log[-1].address)

    b.open("/form", "Form hint", id="hint")
    b.key("period", "1")
    b.shows("Focus", "a hint selects an entry")
    b.type("hint")
    b.key("Return")
    t.check(submitted(t, q="hint"), "the text after the hint is in the entry",
            t.server.log[-1].address)


def test_mouse(t):
    """A click in an entry starts the insert mode, a click outside ends it."""
    b = t.browser(url=t.url("/entry"))
    b.shows("Entry", "the page loads")
    b.click(y=250)
    b.shows("Focus", "a click in the entry gives it the focus")
    b.type("q1:x")
    b.key("Return")
    t.check(submitted(t, q="q1:x"), "the entry gets the typed text",
            t.server.log[-1].address)
    b.open("/entry", "Entry two", id="two")
    b.click(y=250)
    b.shows("Focus", "a second click in the entry gives it the focus")
    b.click(y=600)
    b.shows("Blur", "a click on plain text takes the focus away")
    b.type(f":open {t.url('/single')}")
    b.key("Return")
    b.shows("Single", "the command mode is active after the click")


def test_page_focus(t):
    """A page cannot take the keys of the browser with a focus script."""
    b = t.browser(url=t.url("/autofocus"))
    b.shows("Autofocus", "a page with autofocus loads")
    b.key("j")
    b.keeps("Autofocus", "a key does not go to an entry with autofocus")
    for i in range(4):
        b.open("/latefocus", "Focused",
               message=f"load {i}: a script of the page takes the focus")
        b.key("j")
        b.keeps("Focused", f"load {i}: a key does not go to that entry")
        b.open("/plain", f"Plain {i}", id=i)

    b.open("/autofocus", "Autofocus")
    b.key("i")
    b.type("ok")
    b.shows("V:ok", "the insert mode works on that page")
    b.open("/latefocus", "Focused")
    b.key("period")
    b.type("hi")
    b.shows("V:hi", "a hint to the entry works on that page")


def test_autofocus_setting(t):
    """autofocus_onload=1 starts the insert mode after the load."""
    b = t.browser("autofocus_onload=1\n", t.url("/form"))
    b.shows("Focus", "the first entry gets the focus")
    b.type("zz")
    b.key("Return")
    t.check(submitted(t, q="zz"), "the entry gets the typed text")
    b.shows("Headers", "the next page has no entry")
    b.type(f":open {t.url('/single')}")
    b.key("Return")
    b.shows("Single", "the command mode is active on a page without an entry")


def follow(t, browser, title, **query):
    """Let the shown page /follow load its next page."""
    t.server.go.set()
    browser.shows(title, f"the next page {title!r} loads", **query)
    t.server.go.clear()


def test_load_while_typing(t):
    """A load that the page starts does not take the focus from a text."""
    b = t.browser(f"search_string={t.url('/headers')}?s=%s\n",
                  t.url("/follow", to="/script"))
    for keys, name in ((":", "command bar"), ("F6", "address entry")):
        b.shows("Follow", "a page waits")
        if keys == ":":
            b.type(":open ")
        else:
            b.key(keys)
        b.type(t.url("/follow") + "?to=/posi")
        follow(t, b, "Script")
        b.type("tion")
        b.key("Return")
        b.shows("Follow", f"the text in the {name} is complete")
        b.type("/line 9")
        follow(t, b, "Position")
        b.type("9")
        b.key("Return")
        b.shows(re.compile(r"P\d"), "the text of a search is complete")
        b.command(f"open {t.url('/follow', to='/script')}")

    b.shows("Follow", "a page waits")
    b.key("F7")
    b.type("one")
    follow(t, b, "Script")
    b.type("two")
    b.key("Return")
    t.check(submitted(t, s="onetwo"), "the text in the search entry is "
            "complete", t.server.log[-1].address)

    b.open("/follow", "Follow", to="/script")
    b.key("F6")
    b.type("none")
    follow(t, b, "Script")
    count = len(t.server.requests("/script"))
    b.key("Escape", "F6", "Return")
    t.check(wait_for(lambda: len(t.server.requests("/script")) > count),
            "the address entry shows the new page after Escape",
            t.server.log[-1].address)


def test_address_after_load(t):
    """The address entry does not keep a typed text for a different page."""
    b = t.browser("enable_socket=1\n", t.url("/follow", to="/script"))
    b.shows("Follow", "a page waits")
    b.key("F6")
    b.type("none.example")
    b.xdotool("windowfocus", "0")
    t.check(wait_for(lambda: b.xdotool("getwindowfocus", "-f").strip()
                     != b.window), "the window loses the focus")
    follow(t, b, "Script")
    b.run_again("-e", f"tabnew {t.url('/plain')}")
    b.shows("Plain", "a new tab opens")
    b.xdotool("windowfocus", "--sync", b.window)
    b.key("ctrl+Left")
    b.shows("Script", "the first tab is back")
    count = len(t.server.requests("/script"))
    b.key("F6", "Return")
    t.check(wait_for(lambda: len(t.server.requests("/script")) > count),
            "the entry shows the address of the page",
            t.server.log[-1].address)


def test_load_takes_focus(t):
    """A load that the user starts gives the focus to the page."""
    b = t.browser("auto_load_images=0\nkeybinding=loadimages,!F8\n",
                  t.url("/plain"))
    b.shows("Plain", "a page loads")
    for number, key in enumerate(("F5", "ctrl+j", "alt+c", "F8", "alt+Left")):
        b.open("/headers", re.compile("Headers"))
        count = len(t.server.log)
        b.key("F6", key)
        t.check(wait_for(lambda: len(t.server.log) > count),
                f"{key} in the address entry loads a page")
        # no Escape here: it gives the focus to the page
        b.type(f":open {t.url('/plain', id=number)}")
        b.key("Return")
        b.shows(re.compile(f"Plain {number}"), "the next key is a command")


def test_autofocus_while_typing(t):
    """autofocus_onload=1 does not close the command bar."""
    b = t.browser("autofocus_onload=1\n", t.url("/follow", to="/form"))
    b.shows("Follow", "a page waits")
    b.type(f":open {t.url('/sin')}")
    follow(t, b, "Form")
    b.keeps("Form", "the entry does not get the focus")
    b.type("gle")
    b.key("Return")
    b.shows("Single", "the text in the command bar is complete")


def test_new_tab_focus(t):
    """The focus is on the page before the load in a new tab starts."""
    b = t.browser("custom_uri=foo:,/bin/true\n", t.url("/plain"))
    b.shows("Plain", "a page loads")
    # this load never starts, so it does not take the focus
    b.command("tabnew foo:x")
    b.type(f":open {t.url('/single')}")
    b.key("Return")
    b.shows("Single", "the next key after tabnew is a command")


def test_window_focus(t):
    """The command bar stays when the window loses the focus."""
    b = t.browser(url=t.url("/plain"))
    b.shows("Plain", "a page loads")
    b.type(f":open {t.url('/sin')}")
    b.xdotool("windowfocus", "0")
    t.check(wait_for(lambda: b.xdotool("getwindowfocus", "-f").strip()
                     != b.window), "the window loses the focus")
    b.xdotool("windowfocus", "--sync", b.window)
    b.type("gle")
    b.key("Return")
    b.shows("Single", "the text in the command bar is complete")


def test_passthrough(t):
    """In the passthrough mode all keys go to the page, until Escape."""
    b = t.browser(url=t.url("/keys"))
    b.shows("Keys", "a page that lists its keys loads")
    b.key("ctrl+z", "a")
    b.shows("Keys a", "ctrl and z starts the mode")
    b.click()
    b.key("b", "j", "j")
    b.shows("Keys a b j j", "a click does not end the mode")
    b.key("Escape")
    b.shows("Keys a b j j Escape", "the page gets Escape")
    b.command("passthrough")
    b.key("c")
    b.shows("Keys a b j j Escape c", "the mode starts again without a "
            "lost key")

    b.open("/keys", "Keys slow", id="slow", busy=400)
    b.key("ctrl+z")
    b.type("jj\x1b:open " + t.url("/single"))
    b.shows("Keys j j Escape", "a slow page gets the keys")
    b.key("Return")
    b.shows("Single", "the keys that come back do not change the command")


def test_key_of_other_tab(t):
    """A key that a slow page returns does not go to a different tab."""
    b = t.browser("enable_socket=1\n", t.url("/keys", busy=1500))
    b.shows("Keys", "a slow page loads")
    b.command(f"tabnew {t.url('/keys', id='two')}")
    b.shows("Keys two", "a second tab opens")
    b.key("ctrl+Left")
    b.shows("Keys", "the first tab is back")
    b.key("ctrl+z", "j")
    b.run_again("-e", "tabnext")
    b.shows("Keys two", "the second tab is there before the key comes back")
    t.check(wait_for(lambda: t.server.requests("/ran", id="key")),
            "the slow page is done with the key")
    b.keeps("Keys two", "the second tab does not get the key")
    b.run_again("-e", "tabprevious")
    b.shows("Keys j", "the first tab got the key")
    b.key("k")
    b.shows("Keys j k", "the first tab gets the next key")


def test_editor(t):
    """An external editor changes the text of an entry."""
    def prepare(browser):
        # the change has the same second as the file before the change
        browser.write("editor.py", """
import os, sys
second = os.stat(sys.argv[1]).st_mtime_ns // 10 ** 9
with open(sys.argv[1], "r+") as file:
    text = file.read()
    file.seek(0)
    file.write("EDITED " + text)
os.utime(sys.argv[1], ns=(0, second * 10 ** 9 + 999999999))
with open("edited", "w") as file:
    file.write(str(os.stat(sys.argv[1]).st_mtime_ns % 10 ** 9))
""")
        browser.write("editor.sh", "#!/bin/sh\n"
                      f'exec "{sys.executable}" editor.py "$1"\n', 0o700)

    b = t.browser(EDITOR, t.url("/form"), prepare=prepare)
    b.shows("Form", "the page loads")
    b.key("i")
    b.shows("Focus", "the insert mode starts")
    b.type("hey")
    b.key("ctrl+i")
    t.check(wait_for(lambda: b.read("edited")),
            "ctrl and i starts the editor")
    # the browser removes the file after it read the text
    t.check(wait_for(lambda: not b.files(".xombrero/tmp")),
            "the browser removes the temporary file")
    wanted = "the entry has the text of the editor"
    if b.read("edited") == "0":
        t.skip(wanted, "the file system has no time below one second")
        return
    t.check(wait_for(lambda: b.value("q.value") == "EDITED hey"), wanted,
            b.title())


def test_editor_closed_tab(t):
    """The tab closes while the editor runs."""
    def prepare(browser):
        browser.write("editor.sh", '#!/bin/sh\ntouch started\n'
                      'while [ ! -e go ]; do sleep 0.1; done\n'
                      'echo EDITED > "$1"\n', 0o700)

    b = t.browser(EDITOR, t.url("/single"), prepare=prepare,
                  env={"MALLOC_PERTURB_": "165"})   # find a use after free
    b.shows("Single", "the first page loads")
    b.command(f"tabnew {t.url('/form')}")
    b.shows("Form", "the page with the entry loads")
    b.key("i")
    b.shows("Focus", "the insert mode starts")
    b.type("hey")
    b.key("ctrl+i")
    t.check(wait_for(lambda: "started" in b.files(".")), "the editor starts")
    b.key("Escape")
    b.command("tabclose")
    b.shows("Single", "the tab closes while the editor runs")
    t.check(b.files(".xombrero/tmp"), "the temporary file is still there")
    b.write("go", "")
    t.check(wait_for(lambda: not b.files(".xombrero/tmp")),
            "the temporary file is removed at the end of the editor",
            b.files(".xombrero/tmp"))
    b.open("/form", "Form end", id="end",
           message="the browser works after that")


def test_helpers(t):
    """Spell check and automatic scroll do not stop the browser."""
    b = t.browser("enable_spell_checking=1\nspell_check_languages=en_US\n"
                  "enable_autoscroll=1\n", t.url("/form"))
    b.shows("Form", "the page loads with the spell check on")
    b.key("i")
    b.shows("Focus", "the insert mode starts")
    b.type("helo wrold ")
    b.is_value("q.value+'.'", "helo wrold .",
               "the entry has the text with the errors")

    b.open("/position", "Position")
    b.click(400, 300, button=2)
    b.xdotool("mousemove", "400", "600")
    t.check(wait_for(lambda: b.title().startswith("P")
                     and b.title() not in ("P0", "Position")),
            "the middle button starts the automatic scroll", b.title())
    b.click(400, 600, button=2)


def test_entry_key(t):
    """ctrl and Return does the work for the entry with the focus."""
    b = t.browser(f"search_string={t.url('/headers')}?s=%s\n"
                  f"http_proxy=http://localhost:{t.server.port}\n"
                  "keybinding=modurl,!F8\n", t.url("/plain"))

    def loads(host):
        # all requests go to the proxy, so no request leaves the test
        return wait_for(lambda: [r for r in t.server.log if host in r.address])
    b.shows("Plain", "a page loads")
    for key, name in (("ctrl+Return", "one"), ("F8", "two")):
        b.key("F6")
        b.type(name)
        b.key(key)
        t.check(loads(f"www.{name}.com"),
                f"{key} in the address entry adds www. and .com",
                t.server.log[-1].address)
    b.open("/plain", "Plain")
    b.key("F7")
    b.type("three")
    b.key("F8", "ctrl+Return")
    b.shows("Headers", "ctrl and Return in the search entry opens the result")
    t.check(submitted(t, s="three"), "the search has the typed text",
            t.server.log[-1].address)
    b.command("tabprevious")
    b.shows("Plain", "the result is in a new tab")


def test_entry_key_without_tabs(t):
    """A search for a new tab does not stop a browser without tabs."""
    b = t.browser("single_instance=1\n", t.url("/plain"), options=["-t"])
    b.shows("Plain", "a page loads")
    b.key("F7")
    b.type("one")
    b.key("ctrl+Return")
    b.open("/single", "Single", "the browser works after the key")


def test_meta_key(t):
    """The name M- is the same modifier as M1-."""
    b = t.browser(f"keybinding=open {t.url('/single')},M-x\n",
                  t.url("/plain"))
    b.shows("Plain", "a page loads")
    b.key("x")
    b.keeps("Plain", "the key without the modifier does nothing")
    b.key("Escape", "alt+x")
    b.shows("Single", "the key with alt runs the command")
