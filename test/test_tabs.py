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

"""The elements of the normal tabs, as the setting tab_elems selects them.

These tests find the elements in the pixels of the tab bar, so they need
ImageMagick.
"""

from test_settings import runtime, save
from test_theme import SETTINGS
from timing import stays, wait_for

BAR = (10, 12, 960, 22)     # the tabs without the line below the active one
MIDDLE = 24                 # the height of a click on a tab
RED = (255, 0, 0)           # the favicon of the page /red-icon


def elements(b):
    """Return [letter, left side, right side] for each element in the bar.

    The letters are those of tab_elems, and R is the red favicon.
    """
    left, top, width, height = BAR
    pixels = b.pixels(*BAR)
    found = []
    for x in range(width):
        column = pixels[x::width]
        # the background of a tab is one grey colour from the top down
        if len(set(column)) == 1 and column[0] != RED:
            continue
        if found and x + left - found[-1][2] < 10:
            found[-1][2] = x + left
            found[-1][0] += column
        else:
            found.append([column, x + left, x + left])
    for element in found:
        colors, first, last = element
        if RED in colors:
            element[0] = "R"
        elif any(max(color) - min(color) > 60 for color in colors):
            element[0] = "F"
        elif last - first > 18:
            element[0] = "T"
        else:
            element[0] = "C" if last - first < 11 else "S"
    return found


def letters(b):
    return "".join(element[0] for element in elements(b))


def start(t, config="", url=None):
    """Start the browser with a light theme and a spinner that stands still."""
    t.need_tool("import")

    def prepare(browser):
        browser.write(".config/gtk-3.0/settings.ini",
                      SETTINGS.format(dark=0, theme="Adwaita")
                      + "gtk-enable-animations=0\n")
    return t.browser(config, url or t.url("/form"), prepare=prepare)


def shows(t, b, wanted, message):
    """Wait until the tab bar has the elements."""
    t.check(wait_for(lambda: letters(b) == wanted, 6), message,
            f"the elements are {elements(b)}, not {wanted}")


def press(b, letter, number=0, button=1):
    """Click on an element in the tab bar."""
    _, first, last = [e for e in elements(b) if e[0] == letter][number]
    b.click((first + last) // 2, MIDDLE, button)


def test_default(t):
    """Without the setting, the tab has the look that it always had."""
    b = start(t)
    b.shows("Form", "a page loads")
    shows(t, b, "CT", "a tab has a close button and then the title")
    loaded = elements(b)
    b.command(f"open {t.url('/slow', seconds=300)}")
    shows(t, b, "CTS", "the spinner is on the right side of the title")
    loading = elements(b)
    t.check(loading[:2] == loaded, "the spinner moves no other element",
            f"{loaded} and {loading}")
    middle = [(first + last) / 2 for _, first, last in loading]
    # the title is in the middle of its space, so the font has no effect
    for name, found, wanted in (
            ("close button and the border", middle[0] - 12, 16),
            ("title and the close button", middle[1] - middle[0], 62),
            ("spinner and the title", middle[2] - middle[1], 58)):
        t.check(abs(found - wanted) <= 3,
                f"the distance between the {name} is {wanted}", found)


def test_order(t):
    """The setting selects the elements and their order in open tabs."""
    b = start(t)
    b.shows("Form", "a page loads")
    shows(t, b, "CT", "the default is a close button and the title")
    default = b.pixels(*BAR)
    b.command(f"open {t.url('/slow', seconds=300)}")
    shows(t, b, "CTS", "the default has a spinner while a page loads")
    loads = b.pixels(*BAR)
    b.command("stop")
    for value, loaded, loading in (
            ("TSC", "TC", "TSC"), ("TCS", "TC", "TCS"), ("SCT", "CT", "SCT"),
            ("FT", "FT", "FT"), ("FTSC", "FTC", "FTSC"), ("T", "T", "T"),
            ("TC", "TC", "TC"), ("CTS", "CT", "CTS")):
        b.command(f"set tab_elems={value}")
        shows(t, b, loaded, f"{value}: the open tab changes")
        b.command(f"open {t.url('/slow', seconds=300)}")
        shows(t, b, loading, f"{value}: the tab while a page loads")
        if value == "CTS":
            t.check(wait_for(lambda: b.pixels(*BAR) == loads, 6),
                    "CTS gives the picture of the default while a page loads")
        b.command("stop")
        shows(t, b, loaded, f"{value}: the tab after the load")
    t.check(wait_for(lambda: b.pixels(*BAR) == default, 6),
            "CTS gives the picture of the default")

    b.command("set tab_elems=T")
    b.command(f"open {t.url('/slow', seconds=300)}")
    shows(t, b, "T", "there is no spinner without S")
    b.command("set tab_elems=TS")
    shows(t, b, "TS", "a new S shows the spinner of a load that runs")


def test_values(t):
    """A value that makes no sense does not change the tabs."""
    b = start(t, "tab_elems=TSC\n")
    b.shows("Form", "a page loads")
    shows(t, b, "TC", "the configuration file sets the elements")
    for value in ("TT", "CTC", "TX", "tc", "T C", "C", "FS"):
        b.command(f"set tab_elems={value}")
        t.check(stays(lambda: letters(b) == "TC", 0.3),
                f"the value {value!r} changes nothing", elements(b))
    value = runtime(b, "tab_elems")
    t.check(value == "TSC", "the setting keeps its value", value)
    save(b, "tab_elems=CC")
    text = b.value("document.body.innerText")
    t.check("invalid" in text.split("Save Settings")[0]
            and "CC" in text.split("Save Settings")[0],
            "about:runtime reports a value that is not valid", text[:200])
    changed = "document.getElementsByName('tab_elems')[0].closest('tr').id"
    b.is_value(changed, "modified", "about:runtime marks the changed value")
    save(b, "tab_elems=")
    b.is_value(changed, "", "an empty value is the default")
    shows(t, b, "CT", "an empty value gives the default elements")

    b = start(t, "tab_elems=CTC\n")
    b.shows("Startup Exception", "a bad value in the file is reported")
    shows(t, b, "CTCT", "the tabs have the default elements")
    text = b.value("document.body.innerText")
    t.check("invalid value for tab_elems: CTC" in text,
            "the report names the setting and the value", text)


def test_favicon(t):
    """The favicon belongs to the page in the tab."""
    b = start(t, "tab_elems=FTC\n")
    b.shows("Form", "a page without a favicon loads")
    shows(t, b, "FTC", "a page without a favicon shows a general icon")
    b.open("/red-icon", "Icon")
    shows(t, b, "RTC", "the favicon of the page is in the tab")
    b.key("ctrl+r")
    t.check(wait_for(lambda: len(t.server.requests("/red-icon")) == 2),
            "the page loads again")
    shows(t, b, "RTC", "the favicon is there after a reload")
    b.command("set tab_elems=T")
    shows(t, b, "T", "the favicon goes away")
    b.command("set tab_elems=TF")
    shows(t, b, "TR", "the favicon of the open page comes back")
    b.open("about:stats", "Statistics")
    shows(t, b, "TF", "an internal page shows its own icon")
    b.open("/single", "Single")
    shows(t, b, "TF", "the next page does not keep the red favicon")


def test_new_tabs(t):
    """All ways to open a tab use the setting."""
    b = start(t, "tab_elems=FTC\n",
              t.url("/link", to="/red-icon", target="_blank"))
    b.shows("Link", "a page loads")
    b.click()
    b.shows("Icon", "a link opens a tab")
    shows(t, b, "FTCRTC", "a tab that a page opens has the elements")
    b.command("tabclose")
    b.shows("Link", "the tab closes")
    b.command("tabundoclose")
    b.shows("Icon", "the closed tab comes back")
    shows(t, b, "FTCRTC", "the tab that comes back has its favicon")
    b.command("tabnew")
    shows(t, b, "FTCRTCFTC", "an empty tab has the elements")
    b.command("set tab_elems=TC")
    shows(t, b, "TCTCTC", "all open tabs change")
    b.command("tabclose")
    b.command("restart")
    b.find_window()
    # the restart also opens the page of the first start
    shows(t, b, "FTCRTCFTC", "a restart uses the file again")


def test_mouse(t):
    """The mouse works on the elements at their new places."""
    b = start(t, "tab_elems=FTC\n")
    b.shows("Form", "a page loads")
    b.command(f"tabnew {t.url('/red-icon')}")
    b.shows("Icon", "a second tab opens")
    shows(t, b, "FTCRTC", "the tabs have three elements")
    for letter in "TF":
        press(b, letter)
        b.shows("Form", f"a click on {letter} shows the tab")
        press(b, "R")
        b.shows("Icon", "a click on the other favicon shows its tab")
    press(b, "T", button=2)
    b.keeps("Icon", "the middle button on a title does nothing")

    # move the second tab in front of the first one
    _, first, last = elements(b)[4]
    b.xdotool("mousemove", str((first + last) // 2), str(MIDDLE),
              "mousedown", "1")
    for x in range((first + last) // 2, 15, -10):
        b.xdotool("mousemove", str(x), str(MIDDLE))
    b.xdotool("mouseup", "1")
    shows(t, b, "RTCFTC", "a tab moves with the mouse")
    press(b, "C", 1)
    shows(t, b, "RTC", "the close button closes its own tab")
    b.keeps("Icon", "the other tab stays")


def test_compact(t):
    """The compact tabs do not use the setting."""
    pictures = []

    def steady():
        """Take a picture and return True if it stays the same."""
        now = b.pixels(0, 0, 1024, 34)
        if not stays(lambda: b.pixels(0, 0, 1024, 34) == now, 0.5):
            return False
        pictures.append(now)
        return True

    for value in ("CTS", "FT"):
        b = start(t, f"tab_style=compact\ntab_elems={value}\n")
        b.shows("Form", "a page loads")
        b.xdotool("mousemove", "512", "790")
        t.check(wait_for(steady), f"{value}: the tab bar does not change")
    t.check(len(pictures) == 2 and pictures[0] == pictures[1],
            "the compact tabs look the same with both values")
    b.command("tabnextstyle")
    shows(t, b, "FT", "the normal tab uses the setting")
