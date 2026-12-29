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

import os
import re

from browser import WINDOW
from isolation import SOURCE
from test_pages import KEY
from timing import stays, wait_for


def runtime(b, name):
    """Return the value of a setting on the page about:runtime."""
    b.open("about:runtime", "Runtime Settings")
    return b.value(f"document.getElementsByName('{name}')[0].value")


def save(b, query):
    """Save settings with the page about:runtime."""
    b.open("about:runtime", "Runtime Settings")
    b.value("1")        # another title shows when the page is new
    b.run_script(KEY + "location='xxxt://8/'+key+'/1?" + query + "'")
    b.shows("Runtime Settings", f"about:runtime saves {query}")


def start_again(t, b):
    """End the browser and start it with a page."""
    b.quit()
    b.start(t.url("/single"))
    b.shows("Single", "a page loads after a new start")


def test_hash(t):
    """A backslash before # puts this character in a value."""
    b = t.browser("external_editor=ed \\#top # comment\n"
                  "url_regex=a\\.b\\\\c\\d\\\\#comment\n",
                  t.url("/form"))
    b.shows("Form", "a page loads")
    for name, wanted in (("external_editor", "ed #top"),
                         ("url_regex", "a\\.b\\\\c\\d\\\\")):
        value = runtime(b, name)
        t.check(value == wanted, f"{name} has the correct value", value)
    save(b, "external_editor=vi%23a%23b")
    start_again(t, b)
    value = runtime(b, "external_editor")
    t.check(value == "vi#a#b",
            "a saved value with # is complete after a new start", value)

    saved = b.read(".xombrero/runtime")
    save(b, "external_editor=a%5C%23b")
    t.check(b.read(".xombrero/runtime") == saved,
            "a value that the file cannot hold is not saved")
    save(b, "external_editor=a%5C%5C%23b")
    start_again(t, b)
    value = runtime(b, "external_editor")
    t.check(value == "a\\\\#b", "two backslashes before # stay", value)


def test_empty(t):
    """An empty value means that a setting has its default."""
    def submit(script):
        b.open("about:runtime", "Runtime Settings")
        b.value("1")    # another title shows when the page is new
        b.run_script(f"{script};document.forms[0].submit()")
        b.shows("Runtime Settings", "the button of about:runtime works")

    cleared = {
        "cmd_font": "monospace normal 9",
        "external_editor": "",
        "home": "about:favorites",
        "session_timeout": "3600",
        "ssl_ca_file": "",
        "userstyle": os.path.join(SOURCE, "style.css"),
    }
    b = t.browser("cmd_font=monospace 12\nexternal_editor=false\n"
                  "home=about:blank\n"
                  "session_timeout=5\nssl_ca_file={home}/ca\n"
                  "userstyle={home}/my.css\n",
                  t.url("/form"), prepare=lambda b: b.write("ca", ""))
    b.shows("Form", "a page loads")
    submit("")
    lines = b.read(".xombrero/runtime").splitlines()[1:]
    t.check(not lines, "a page without a change writes no setting", lines)
    submit(f"for(const x of {list(cleared)})"
           "document.getElementsByName(x)[0].value=''")
    lines = b.read(".xombrero/runtime").splitlines()
    t.check("userstyle=" in lines,
            "the default style has no fixed folder in the file", lines)
    start_again(t, b)
    b.command("editsrc")
    for name, wanted in cleared.items():
        value = runtime(b, name)
        t.check(value == wanted, f"{name} stays at its default", value)
    output = b.read("output")
    t.check("CRITICAL" not in output,
            "editsrc without an editor causes no error in GLib", output)


def test_locale(t):
    """A number in a page has a point, also if the locale has a comma."""
    b = t.browser("default_zoom_level=1.25\n", t.url("/form"),
                  env=t.comma_locale())
    b.shows("Form", "a page loads")
    value = runtime(b, "default_zoom_level")
    t.check(value == "1.250000", "about:runtime shows the zoom level", value)
    save(b, "default_zoom_level=1.5")
    start_again(t, b)
    value = runtime(b, "default_zoom_level")
    t.check(value == "1.500000",
            "the new zoom level stays after a new start", value)

    b.command(f"open {t.url('/endless.bin')}")
    # a new page before this time stops the download
    t.check(wait_for(lambda: b.files("dl")), "a download starts")
    b.command("dl")
    b.shows("Downloads", "the list of downloads opens")
    width = b.value("document.querySelector('.progress-inner').style.width")
    t.check(re.fullmatch(r"[0-9.]+%", width),
            "the progress bar of the download has a width", width)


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


def shown(b, name):
    """Return the value of a setting on the page about:set."""
    b.open("about:set", "Settings")
    return b.value("[...document.querySelectorAll('tr')].find("
                   f"r=>r.cells[0].innerText=='{name}').cells[1].innerText")


def test_gui_mode(t):
    """about:runtime knows the defaults of gui_mode=minimal."""
    names = ("fancy_bar show_scrollbars show_statusbar show_tabs show_url "
             "tab_style").split()
    b = t.browser("gui_mode=minimal\n", t.url("/form"))
    b.shows("Form", "a page loads")
    value = shown(b, "gui_mode")
    t.check(value == "minimal", "about:set shows the mode", value)
    b.command("set show_url=1")
    b.open("about:runtime", "Runtime Settings")
    value = b.value("[...document.querySelectorAll('#modified')].map("
                    "r=>r.cells[0].innerText.trim())").split(",")
    t.check([name for name in names if name in value] == ["show_url"],
            "only the changed setting has the mark", value)
    value = b.value("document.getElementsByName('show_tabs')[0]"
                    ".closest('td').title")
    t.check(re.search(r"minimal:\s*Enabled", value),
            "the text for show_tabs has the correct default", value)


def test_url_regex(t):
    """An empty url_regex is the default, a wrong one changes nothing."""
    b = t.browser("guess_search=1\n"
                  f"search_string={t.url('/headers')}?s=%s\n", t.url("/form"))
    b.shows("Form", "a page loads")
    b.command("set url_regex=.")
    b.command("set url_regex=")
    b.command("open one")
    t.check(wait_for(lambda: t.server.requests("/headers", s="one")),
            "an empty url_regex uses the default expression")
    b.command("set url_regex=(")
    b.command("open two")
    t.check(wait_for(lambda: t.server.requests("/headers", s="two")),
            "a wrong url_regex does not replace the expression")


def test_wrong_and_empty(t):
    """A wrong value is refused, an empty value sets the default."""
    b = t.browser("enable_cache=1\n", t.url("/form"))
    b.shows("Form", "a page loads")
    b.command("set enable_cache=")
    value = shown(b, "enable_cache")
    t.check(value == "0", "enable_cache has the default 0", value)
    save(b, "statusbar_style=x")
    text = b.value("document.body.innerText")
    t.check(re.search("invalid.*statusbar_style", text, re.DOTALL),
            "a wrong statusbar_style is refused", text[:300])


def test_statusbar_font(t):
    """The font of the status bar is also for the number of the tab."""
    b = t.browser("statusbar_elems=T\n", t.url("/plain"))
    b.shows("Plain", "a page loads")

    def large():
        """Look at the dark pixels in the corner with the text "1/1"."""
        size = (90, 60)
        return 200 < sum(max(pixel) < 100 for pixel in b.pixels(
            WINDOW[0] - size[0], WINDOW[1] - size[1], *size)) < 2000
    b.command("set statusbar_font=monospace 30")
    b.key("Escape")     # remove the message
    # the corner can be dark for a moment while the bar grows
    t.check(wait_for(large) and stays(large),
            "the number of the tab has the new font")


def test_setting_text(t):
    """The text for cookie_policy names a valid value."""
    b = t.browser(url="about:runtime")
    b.shows("Runtime Settings", "the page loads")
    text = b.value("document.getElementsByName('cookie_policy')[0]"
                   ".closest('td').title")
    t.check(re.search(r"normal:\s*accept", text),
            "the default is accept", text)


def test_resource_dir(t):
    """The default userstyle is in the folder of the setting resource_dir."""
    def prepare(b):
        os.symlink(SOURCE, b.path("res"))
        b.write(".xombrero.conf", f"resource_dir={b.path('res')}\n"
                "enable_adblock=0\n")

    b = t.browser(url=t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    value = runtime(b, "userstyle")
    t.check(value == b.path("res/style.css"), "userstyle is in this folder",
            value)


def test_zoom(t):
    """NZ sets the zoom to N percent, z0 sets default_zoom_level."""
    b = t.browser("default_zoom_level=1.5\n", t.url("/form"))
    b.shows("Form", "a page loads")
    full = 150 * float(b.value("innerWidth"))

    def is_zoom(percent):
        return abs(full / float(b.value("innerWidth")) - percent) < 1
    for keys, percent in (("100Z", 100), ("200Z", 200), ("z0", 150),
                          ("zi", 154), ("zo", 150), ("zo", 146)):
        b.type(keys)
        t.check(wait_for(lambda: is_zoom(percent)),
                f"{keys} sets {percent}%", b.value("innerWidth"))
    b.key("ctrl+0")
    t.check(wait_for(lambda: is_zoom(150)), "ctrl and 0 sets 150%",
            b.value("innerWidth"))
    b.command("set default_zoom_level=1.25")
    t.check(wait_for(lambda: is_zoom(125)), "a new default is active",
            b.value("innerWidth"))
