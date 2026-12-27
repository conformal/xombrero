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

"""Programs that the browser starts, and access to local files.

A web page must not start a program or open a local file.  Only an action of
the user can do this.
"""

from timing import QUIET, stays, wait_for

SETTINGS = ("custom_uri=foo:,{home}/run.sh\n"
            "mime_type=application/x-doc,{home}/run.sh\n"
            "mime_type=application/octet-stream,{home}/run.sh\n")


def prepare(browser):
    """Make a program that records its arguments, and two local pages."""
    browser.write("run.sh",
                  f'#!/bin/sh\necho "$@" >> {browser.home}/ran\n', 0o700)
    browser.write("local.html", '<title>Local</title>'
                  f'<a href="file://{browser.home}/second.html">second</a>')
    browser.write("second.html", "<title>Second</title>")


class Programs:
    """Count the programs that ran."""

    def __init__(self, test, browser):
        self.test = test
        self.browser = browser
        self.known = 0

    def lines(self):
        return self.browser.read("ran").splitlines()

    def none(self, message):
        self.test.check(stays(lambda: len(self.lines()) == self.known),
                        message, self.lines()[self.known:])
        self.known = len(self.lines())

    def one(self, message):
        """Check that exactly one more program ran."""
        wait_for(lambda: len(self.lines()) > self.known)
        stays(lambda: len(self.lines()) == self.known + 1, QUIET / 3)
        self.test.check(len(self.lines()) == self.known + 1, message,
                        self.lines()[self.known:])
        self.known = len(self.lines())


def test_pages_start_nothing(t):
    """Frames, a refresh and a script of a page start no program."""
    b = t.browser(SETTINGS, t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    b.command(f"open {t.url('/many-frames', to='foo:x', id='custom')}")
    t.check(wait_for(lambda: b.title().startswith("Frames")),
            "a page with 20 frames loads")
    programs.none("20 frames with a custom address start no program")
    b.command(f"open {t.url('/many-frames', to='/document?', id='type')}")
    t.check(wait_for(lambda: len(t.server.requests("/document")) >= 20),
            "20 frames ask for a file for a program")
    programs.none("20 frames with such a file start no program")

    b.open("/watch", "Watch custom", id="custom", to="foo:refresh")
    programs.none("a refresh to a custom address starts no program")
    count = len(t.server.requests("/document"))
    b.open("/watch", "Watch type", id="type", to="/document")
    t.check(wait_for(lambda: len(t.server.requests("/document")) > count),
            "a refresh asks for a file for a program")
    programs.none("a refresh to such a file starts no program")

    b.command(f"open {t.url('/many-frames', to='foo:c', click=1, id='c')}")
    b.shows("Frames c", "a page waits for a click")
    b.click()
    programs.one("one click starts only one program, not 20")


def test_user_starts_program(t):
    """A click, a hint and a typed address start one program each."""
    b = t.browser(SETTINGS, t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    for name, to in (
            ("a custom address", "foo:link"),
            ("a file", "/document"),
            ("a redirect to a file", "/redirect?to=/document"),
            ("a redirect to a custom address", "/redirect?to=foo:r")):
        b.open("/link", f"Link {name}", id=name, to=to)
        b.click()
        programs.one(f"a click starts a program: {name}")
        b.key("Escape", "period")
        programs.one(f"a hint starts a program: {name}")
        b.key("Escape", "comma")
        programs.one(f"a hint for a new tab starts a program: {name}")
        b.command("tabonly")
        b.open("/link", f"Link new {name}", id=f"new {name}", to=to,
               target="_blank")
        b.click()
        programs.one(f"a click on a link for a new tab: {name}")
        b.command("tabonly")

    for command, name in (
            (f"open {t.url('/document')}", "a file"),
            (f"open {t.url('/redirect', to='/document')}",
             "a redirect to a file"),
            (f"open {t.url('/redirect', to='foo:typed')}",
             "a redirect to a custom address"),
            (f"tabnew {t.url('/document')}", "a file in a new tab")):
        b.command(command)
        programs.one(f"a typed address starts a program: {name}")
    b.command("tabonly")
    b.key("F6")
    b.key("ctrl+a")
    b.type("foo:bar")
    b.key("Return")
    programs.one("a custom address in the address entry starts a program")
    t.check("foo:bar" in b.read("ran"), "the program gets the address",
            b.read("ran"))

    b.open("/download", "Download")
    b.key("period")
    programs.one("a download with a mime_type entry starts a program")
    t.check("file.bin" in b.read("ran") or "evil.bin" in b.read("ran"),
            "the program gets the download", b.read("ran"))
    b.open("/plain", "Plain")
    b.command(f"run_script {b.home}/run.sh")
    programs.one("the command run_script starts a program")
    t.check(t.url("/plain") in b.read("ran"),
            "the program gets the address of the page", b.read("ran"))


def test_local_files(t):
    """A web page has no access to local files."""
    b = t.browser(SETTINGS, t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    local = f"file://{b.home}/local.html"
    b.open("/link", "Link", to=local)
    b.key("period")
    b.keeps("Link", "a hint in a web page does not open a local file")
    for name, action in (("a hint for a new tab", lambda: b.key("comma")),
                         ("the middle button", lambda: b.click(button=2))):
        b.open("/link", f"Link {name}", to=local, id=name)
        action()
        b.keeps(f"Link {name}", f"{name} does not leave the web page")
        b.command("tabnext")
        t.check(stays(lambda: b.title() not in ("Local", "Second")),
                f"{name} opens no local file in a tab", b.title())
        b.command("tabonly")
    b.open(local, "Local", "a typed address opens a local file (control)")
    b.key("comma")
    b.command("tabnext")
    b.shows("Second", "a hint in a local file opens a local file")

    b = t.browser("tabless=1\n", t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads in a window without tabs")
    b.open("/link", "Link", to=f"file://{b.home}/local.html", target="_blank")
    b.click()
    b.keeps("Link", "a link for a new tab does not open a local file")
    b.open("/link", "Link web", id="web", to="/single", target="_blank")
    b.click()
    b.shows("Single", "a link for a new tab opens a web page (control)")


def with_favorite(browser):
    """Make one favorite, which is a local file."""
    prepare(browser)
    browser.write(".xombrero/favorites",
                  f"Own file\nfile://{browser.home}/local.html\n")


def test_internal_links(t):
    """A link in an internal page opens a local file, also in a new tab."""
    b = t.browser("save_global_history=1\n", "about:favorites",
                  prepare=with_favorite)
    b.shows("Favorites", "the favorites open")
    b.key("period")
    b.shows("Local", "a hint in the favorites opens a local file")
    for page, title in (("favorites", "Favorites"), ("history", "History")):
        for name, action, tab in (
                ("a click", b.click, False),
                ("the middle button", lambda: b.click(button=2), True),
                ("ctrl and a click", b.ctrl_click, True)):
            b.open(f"about:{page}", title)
            # the link of the file covers the page
            b.run_script("[...document.links].find(a=>/^file:/.test(a.href))"
                         ".style='position:fixed;inset:0';"
                         "document.title='Ready'")
            b.shows("Ready", "the link covers the page")
            action()
            if tab:
                b.keeps("Ready", f"{name} does not leave the page {page}")
                b.command("tabnext")
            b.shows("Local", f"{name} in the page {page} opens the file")
            b.command("tabonly")


def test_forged_links(t):
    """A web page cannot use the path of the internal pages.

    The script checks its document, and the browser checks the page of the
    tab.  Each check alone stops both attempts here, so this test fails only
    without the two checks.
    """
    b = t.browser(url="about:favorites", prepare=with_favorite)
    b.shows("Favorites", "an internal page opens")
    local = f"file://{b.home}/local.html"

    def refused(message):
        shown = b.title()
        b.keeps(shown, f"{message}: the page stays")
        b.command("tabnext")
        t.check(stays(lambda: b.title() != "Local"),
                f"{message}: no tab shows the file", b.title())
        b.command("tabonly")

    b.open("/link", "Link", to=local)
    b.click()
    refused("a click after an internal page")
    b.is_value("window.webkit?.messageHandlers?.xt===undefined", "true",
               "a web page cannot send a message to the browser")

    # the opener moves an internal page away and writes a link into the tab
    b.open("/plain", "Plain")
    b.run_script("window.w=open('about:blank')")
    t.check(wait_for(lambda: b.title() != "Plain"), "a script opens a tab")
    b.open("about:favorites", "Favorites")
    b.command("tabprevious")
    b.shows("Plain", "the opener is shown")
    b.run_script(f"""w.location="about:blank";
        const timer=setInterval(()=>{{
            try {{w.document.body.innerHTML="<a href='{local}'>x</a>"}}
            catch (e) {{return}}
            clearInterval(timer);
            w.document.title="Written";
            const a=w.document.links[0];
            a.click();
            for (const init of [{{}},{{ctrlKey:true}},{{button:1}}])
                a.dispatchEvent(new w.MouseEvent("click",
                    {{bubbles:true,cancelable:true,...init}}));
            document.title="Forged"}},50)""")
    b.shows("Forged", "the opener clicks its own link in the other tab")
    b.command("tabnext")
    b.shows("Written", "the page of the opener is in the other tab")
    refused("a link that the opener wrote")
