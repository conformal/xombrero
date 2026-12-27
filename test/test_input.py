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

"""Insert mode, text entries and the external editor."""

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


def test_editor(t):
    """An external editor changes the text of an entry."""
    def prepare(browser):
        # the browser compares the time of the file in seconds
        browser.write("editor.sh", '#!/bin/sh\ntext=$(cat "$1")\nsleep 1.1\n'
                      'echo "EDITED $text" > "$1"\n'
                      f'touch {browser.home}/edited\n', 0o700)

    b = t.browser(EDITOR, t.url("/form"), prepare=prepare)
    b.shows("Form", "the page loads")
    b.key("i")
    b.shows("Focus", "the insert mode starts")
    b.type("hey")
    b.key("ctrl+i")
    t.check(wait_for(lambda: "edited" in b.files(".")),
            "ctrl and i starts the editor")
    # the browser removes the file after it read the text
    t.check(wait_for(lambda: not b.files(".xombrero/tmp")),
            "the browser removes the temporary file")
    t.check(wait_for(lambda: b.value("q.value") == "EDITED hey"),
            "the entry has the text of the editor", b.title())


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
