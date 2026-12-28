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

"""The colours of the window and of the pages in a dark and a light theme.

These tests read colours from the screen, so they need ImageMagick.  A region
is a part of the window.  Its background is the most frequent colour.  Text is
readable if one colour in the region has enough contrast to the background.
"""

import collections
import os
import threading

from server import ClosedPort
from timing import SLOW, stays, wait_for

SETTINGS = """[Settings]
gtk-application-prefer-dark-theme={dark}
gtk-theme-name={theme}
"""

# x, y, width and height for the normal and for the compact tab style
REGIONS = {
    "tabs": (14, 8, 120, 30),
    "address": (140, 55, 400, 30),
    "page": (12, 95, 600, 400),
    "status": (20, 725, 300, 24),
}
COMPACT = dict(REGIONS, address=(140, 40, 400, 24), page=(12, 85, 600, 400))
CONTRAST = 4.5          # the limit of WCAG 2 for text
YELLOW = (255, 255, 102)
CSS_DARK = (0x12, 0x34, 0x56)   # the background of the page /colors

INTERNAL = ("about", "history", "favorites", "dl", "cookiejar", "set", "stats",
            "help", "js", "cookie", "runtime")
ADDRESSES = ("startpage", "webkit", "allthethings", "marco", "search", "plwl",
             "https", "jswl", "cookiewl", "certs")


def luminance(color):
    """Return the relative luminance of WCAG 2: 0 is black, 1 is white."""
    red, green, blue = (
        value / 255 / 12.92 if value / 255 <= 0.03928
        else ((value / 255 + 0.055) / 1.055) ** 2.4 for value in color)
    return 0.2126 * red + 0.7152 * green + 0.0722 * blue


def contrast(one, two):
    high, low = sorted((luminance(one), luminance(two)), reverse=True)
    return (high + 0.05) / (low + 0.05)


def is_dark(color):
    return luminance(color) < 0.18


def is_green(colors):
    red, green, blue = colors.most_common(1)[0][0]
    return green > red + 50 and green > blue + 50


def measure(browser, region):
    """Return the background of a region and the best contrast in it."""
    colors = collections.Counter(browser.pixels(*region))
    background = colors.most_common(1)[0][0]
    return background, max(contrast(background, color) for color in colors)


class Look:
    """Check regions of the window for a dark or a light theme."""

    def __init__(self, test, browser, dark, regions):
        self.test = test
        self.browser = browser
        self.dark = dark
        self.regions = regions

    def readable(self, region, message, background=None, dark=None):
        """Wait until the text in the region is readable."""
        found = []

        def good():
            found[:] = measure(self.browser, region)
            if background and found[0] != background:
                return False
            if dark is not None and is_dark(found[0]) != dark:
                return False
            return found[1] >= CONTRAST
        self.test.check(wait_for(good, 6), message,
                        f"background and contrast: {found}")

    def at(self, page, *names, dark=None):
        """Check that regions have the colours of the theme."""
        dark = self.dark if dark is None else dark
        word = "dark" if dark else "light"
        for name in names:
            self.readable(self.regions[name],
                          f"{page}: the {name} region is {word} and readable",
                          dark=dark)


def start(t, dark, theme, config="", url=None):
    """Start the browser with a GTK theme."""
    t.need_tool("import")

    def prepare(browser):
        browser.write(".config/gtk-3.0/settings.ini",
                      SETTINGS.format(dark=int(dark), theme=theme))
    return t.browser(config, url or t.url("/colors"), prepare=prepare)


def pages(t, dark):
    """Check the window, web pages and internal pages."""
    b = start(t, dark, "Adwaita", "external_editor=true <file>\n")
    look = Look(t, b, dark, REGIONS)
    b.shows("Dark" if dark else "Light", "a page can ask for the theme")
    look.at("a page with its own colours", "tabs", "address", "status")
    t.check(wait_for(lambda: (b.pixels(600, 400, 1, 1)[0] == CSS_DARK)
                     == dark),
            "the page uses its colours for the theme",
            b.pixels(600, 400, 1, 1)[0])
    b.open("/scheme", "Scheme")
    look.at("a page that accepts the theme", "tabs", "address", "page",
            "status")
    b.open("/plain", "Plain")
    look.at("a page without colours", "page", dark=False)

    for command in INTERNAL:
        b.open("/plain", f"Plain {command}", id=command)
        b.command(command)
        t.check(wait_for(lambda: not b.title().startswith("Plain")),
                f"the command {command} opens its page", b.title())
        look.at(f"the command {command}", "page")
    b.command(f"open http://localhost:{ClosedPort().port}/")
    t.check(wait_for(lambda: not b.title().startswith("Plain")),
            "a closed port gives an error page", b.title())
    look.at("the error page", "page")
    b.open("/form", "Form")
    b.key("ctrl+s")
    b.shows("Source", "the source is shown")
    look.at("the source view", "page")
    b.command("tabnew")
    t.check(wait_for(
        lambda: is_dark(b.pixels(600, 400, 1, 1)[0]) == dark),
            "an empty tab has the colour of the theme")
    if not dark:
        return

    no_flash(t, b)
    b.open("/plain", "Plain style", id="style")
    b.key("s")
    look.at("a page with the user style", "page")
    b.key("s")
    look.at("a page without the user style", "page", dark=False)


def no_flash(t, browser):
    """Look at the page while a dark page loads slowly in a new tab."""
    seen = []
    stop = threading.Event()

    def watch():
        while not stop.is_set():
            seen.extend(browser.pixels(600, 400, 1, 1))
    watcher = threading.Thread(target=watch)
    watcher.start()
    browser.command(f"tabnew {t.url('/slow-colors', id='slow')}")
    browser.shows("Dark", "a slow page loads in a new tab")
    stop.set()
    watcher.join()
    light = [color for color in seen if not is_dark(color)]
    t.check(len(seen) > 10 / SLOW and not light,
            "a new tab shows no white area while a page loads",
            f"{len(light)} of {len(seen)} samples: {light[:3]}")


def test_dark_setting(t):
    """A dark theme that the setting for applications selects."""
    pages(t, True)


def test_light(t):
    """A light theme."""
    pages(t, False)


def test_dark_name(t):
    """A theme that is dark because of its name."""
    theme = "Adwaita-dark"
    b = start(t, False, theme)
    if not wait_for(lambda: b.title() in ("Dark", "Light")) or \
            b.title() == "Light" and not has_theme(theme):
        t.skip("a theme with a dark name is dark", f"{theme} is not installed")
        return
    look = Look(t, b, True, REGIONS)
    b.shows("Dark", "a page can ask for the theme")
    look.at("a page with its own colours", "tabs", "address", "status")
    b.open("about:stats", "Statistics")
    look.at("an internal page", "tabs", "address", "page", "status")
    b.open("/scheme", "Scheme")
    look.at("a page that accepts the theme", "page")


def has_theme(name):
    """Return True if a file of the GTK 3 theme is installed."""
    folders = os.environ.get("XDG_DATA_DIRS",
                             "/usr/local/share:/usr/share").split(":")
    return any(os.path.exists(f"{folder}/themes/{name}/gtk-3.0/gtk.css")
               for folder in folders)


def links(t, dark):
    """Check links, warnings and the other internal pages."""
    b = start(t, dark, "Adwaita",
              "ssl_strict_certs=0\ntab_style=compact\nuserstyle_global=0\n"
              f"ssl_ca_file={t.certificate('ca')}\n", t.url("/form"))
    look = Look(t, b, dark, COMPACT)
    b.shows("Form", "a page loads")
    b.command("history")
    b.shows("History", "the history opens")
    look.readable((20, 200, 170, 12), "a visited link in the history is "
                  "readable")
    for name in ADDRESSES:
        b.open("/plain", f"Plain {name}", id=name)
        b.command(f"open about:{name}")
        t.check(wait_for(lambda: not b.title().startswith("Plain")),
                f"about:{name} opens", b.title())
        look.at(f"about:{name}", "page")
    b.open("/dark-link", "Dark link")
    look.readable((12, 84, 200, 24), "a visited link on a dark page is "
                  "readable")
    b.open("/single", "Single")
    look.readable((12, 84, 60, 20), "a visited link on a light page is "
                  "readable")
    b.key("s")
    look.readable((12, 84, 60, 20), "a link with the user style is readable")
    b.key("s")

    b.open("/form", "Form", tls="self")
    for name in ("address", "status"):
        look.readable(COMPACT[name], "a bad certificate gives a readable "
                      f"yellow {name} region", background=YELLOW)
    b.open("about:stats", "Statistics")
    look.at("a page after the warning", "address", "status")
    b.open("/write-popup", "Opener")
    b.click()
    b.shows("Written script", "a page opens a window")
    look.at("a window without an address", "page", dark=False)


def test_links_dark(t):
    """Links and warnings in a dark theme."""
    links(t, True)


def test_links_light(t):
    """Links and warnings in a light theme."""
    links(t, False)


def test_style(t):
    """The style of the key s has the colours of the theme."""
    color = "getComputedStyle(document.body).backgroundColor"
    for dark, wanted in ((True, "rgb(32, 33, 36)"),
                         (False, "rgb(255, 255, 255)")):
        b = start(t, dark, "Adwaita", url=t.url("/plain"))
        b.shows("Plain", "a page loads")
        b.key("s")
        word = "dark" if dark else "light"
        t.check(wait_for(lambda: b.value(color) == wanted),
                f"the style is {word} in a {word} theme", b.title())
        b.key("s")
        b.open("about:favorites", "Favorites")
        found = b.value(color.replace("body", "documentElement"))
        t.check(found == wanted, f"an internal page has the same {word} colour",
                found)


def test_cursor(t):
    """The cursor has the colour of the text, also in a coloured entry."""
    def prepare(browser):
        browser.write(".config/gtk-3.0/settings.ini",
                      SETTINGS.format(dark=1, theme="Adwaita")
                      + "gtk-cursor-blink=false\n")
    t.need_tool("import")
    b = t.browser(url=t.url("/plain", tls="signed"), prepare=prepare)
    b.shows("Plain", "a page with TLS loads")
    b.key("F6")
    b.key("End")

    def colors():
        return collections.Counter(b.pixels(*REGIONS["address"]))
    # a white cursor is one line of this height
    t.check(wait_for(lambda: is_green(colors())), "the entry is green",
            colors().most_common(3))
    t.check(stays(lambda: sum(n for color, n in colors().items()
                              if min(color) > 230) < 10),
            "there is no white cursor on the green colour",
            colors().most_common(5))


def test_first_page(t):
    """An internal page has the colour of the theme as the first page."""
    for dark in (True, False):
        word = "dark" if dark else "light"
        for name in ("startpage", "stats", "help"):
            b = start(t, dark, "Adwaita", url=f"about:{name}")
            Look(t, b, dark, REGIONS).at(
                f"about:{name} as the first page", "page")
        b = start(t, dark, "Adwaita", url="about:blank")
        t.check(wait_for(
            lambda: is_dark(b.pixels(600, 400, 1, 1)[0]) == dark),
                f"about:blank as the first page is {word}")
