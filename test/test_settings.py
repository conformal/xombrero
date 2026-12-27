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

"""Settings that change the window, and errors in the settings."""

import re

from timing import wait_for


def test_fonts(t):
    """A font can be changed and removed many times."""
    b = t.browser(url=t.url("/form"), env={"MALLOC_PERTURB_": "165"})
    b.shows("Form", "a page loads")
    for command in ("set oops_font=", "set oops_font=",
                    "set oops_font=monospace 20", "set oops_font=",
                    "set oops_font", "set cmd_font"):
        b.command(command)
    b.open("/single", "Single", "the browser works after the font commands")


def test_window(t):
    """Full screen, zoom, encoding, inspector and print."""
    b = t.browser(url=t.url("/zoom"))
    b.shows("Zoom", "a page loads")
    b.key("ctrl+plus", "ctrl+plus")
    b.shows("Larger", "ctrl and plus makes the page larger")
    b.command("focusreset")
    b.shows("Zoom", "focusreset sets the normal size")
    b.command("fullscreen")
    b.command("fullscreen")
    b.command("encoding ISO-8859-1")
    b.open("/form", "Form", "the browser works after full screen and encoding")
    b.command("print")
    t.check(wait_for(lambda: b.xdotool("search", "--onlyvisible", "--name",
                                       "Print").split()),
            "print opens the print dialog")
    b.key("Escape")
    b.xdotool("windowfocus", "--sync", b.window)
    b.command("inspector")
    b.open("/single", "Single", "the browser works with the inspector")


def test_kiosk(t):
    """The kiosk mode has one tab and causes no error in GTK."""
    b = t.browser("browser_mode=kiosk\n", t.url("/single"))
    b.shows("Single", "a page loads")
    b.key("period")
    b.shows("Form", "hints work")
    b.command(f"tabnew {t.url('/plain')}")
    b.command("tabclose")
    b.command("tabclose")
    b.command(f"open {t.url('/plain', id='end')}")
    t.check(wait_for(lambda: t.server.requests("/plain", id="end")),
            "a page loads after the commands for tabs")
    output = b.read("output")
    t.check("g_object_unref" not in output, "there is no reference error",
            output[-800:])


def test_missing_extension(t):
    """The start page reports that the web extension is not there."""
    b = t.browser(url=t.url("/form"),
                  env={"XOMBRERO_EXT_DIR": "/nonexistent"})
    b.shows("Startup Exception", "a missing extension is reported")
    text = b.value("document.body.innerText")
    t.check(re.search("nonexistent.*force_https", text),
            "the report names the settings without effect", text)
