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

from test_downloads import message
from timing import QUIET, stays, wait_for

SETTINGS = ("custom_uri=foo:,{home}/run.sh\n"
            "mime_type=application/x-doc,{home}/run.sh\n"
            "mime_type=application/octet-stream,{home}/run.sh\n")

# the types of the file /file.bin: from the server, and from its content
FIRST = ("mime_type=@application/octet-stream,{home}/run.sh\n"
         "mime_type=@text/plain,{home}/run.sh\n")


def complete(browser):
    """Return the names of the files that are complete."""
    return [name for name in browser.files("dl")
            if len(browser.read(f"dl/{name}")) == 5000]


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

    b.command("open " + t.url("/many-frames", to="/redirect?to=foo:x",
                              id="redirect"))
    b.shows("Frames redirect", "20 frames redirect to a custom address")
    programs.none("such a redirect in a frame starts no program")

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
            (f"open {t.url('/document')}?a b", "an address with a space"),
            (f"open {t.url('/redirect', to='/document')}",
             "a redirect to a file"),
            (f"open {t.url('/redirect', to='foo:typed')}",
             "a redirect to a custom address"),
            (f"tabnew {t.url('/document')}", "a file in a new tab")):
        b.command(command)
        programs.one(f"a typed address starts a program: {name}")
    b.command("tabonly")
    b.key("F6")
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


def test_page_downloads(t):
    """A download that a page starts does not start a program."""
    b = t.browser(FIRST, t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    for number, way in enumerate(
            ("refresh", "location", "link", "frame", "redirect",
             "window"), 1):
        b.command(f"open {t.url('/own-download', way=way)}")
        t.check(wait_for(lambda: len(complete(b)) == number),
                f"the page downloads a file: {way}", b.files("dl"))
        programs.none(f"this starts no program: {way}")
        b.command("tabonly")

    b.open("/own-download", "Own window click", way="window", click=1,
           id="click")
    known = len(complete(b))
    b.click()
    t.check(wait_for(lambda: len(complete(b)) == known + 5),
            "one click downloads five files", b.files("dl"))
    programs.one("one click starts only one program")


def test_user_downloads(t):
    """A download that the user starts also starts the program."""
    b = t.browser(FIRST, t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    for name, path, title, query in (
            ("a link", "/link", "Link", {"to": "/file.bin"}),
            ("a redirect", "/link", "Link",
             {"to": "/redirect?to=/file.bin"}),
            ("a new tab", "/link", "Link",
             {"to": "/file.bin", "target": "_blank"}),
            ("a link with the attribute download", "/download-link",
             "Download link", {}),
            ("a link in a frame", "/framed", "Framed",
             {"to": "/file.bin"})):
        b.open(path, f"{title} {name}", id=name, **query)
        b.click()
        programs.one(f"a click starts a download and a program: {name}")
        b.command("tabonly")
    b.command(f"open {t.url('/redirect', to='/file.bin')}")
    programs.one("a typed address starts a download and a program")

    # a menu that the user closes is not a download
    b.open("/link", "Link own", id="own", to="/file.bin")
    count = len(complete(b))
    b.click(button=3)
    b.key("Escape")
    b.command(f"open {t.url('/own-download', way='location')}")
    t.check(wait_for(lambda: len(complete(b)) > count),
            "the page downloads the file of a link")
    programs.none("a menu that closed gives the page no program")

    b.open("/link", "Link menu", id="menu", to="/file.bin")
    b.click(button=3)
    # the entries: open, open in a new window, save
    b.key("Down", "Down", "Down", "Return")
    programs.one("the menu of a link starts a download and a program")


def test_download_answer(t):
    """The answer only permits the file; the list starts the program."""
    page = t.url("/follow", to="/file.bin")
    b = t.browser(FIRST + "download_mode=ask\n", page, prepare=prepare)
    programs = Programs(t, b)
    b.shows("Follow", "a page waits")
    t.server.go.set()
    t.check(wait_for(lambda: message(b)), "the page starts a download")
    b.key("y")
    t.check(wait_for(lambda: len(complete(b)) == 1), "y starts the download",
            b.files("dl"))
    programs.none("the answer y gives a page no program")
    b.open("/link", "Link", to="/file.bin")
    count = len(t.server.requests("/file.bin"))
    b.click()
    t.check(wait_for(lambda: len(t.server.requests("/file.bin")) > count and
                     message(b)), "the user starts a download")
    b.key("y")
    programs.one("the answer y keeps the program of the user")

    b = t.browser(FIRST + "download_mode=add\n", page, prepare=prepare)
    programs = Programs(t, b)
    t.check(wait_for(lambda: message(b)), "the page starts a download")
    programs.none("the download waits")
    b.command("dl")
    b.shows("Downloads", "the list of downloads opens")
    b.key("period", "2")
    programs.one("the link Start starts the program")

    b = t.browser(FIRST, t.url("/follow", to="/broken.bin"), prepare=prepare)
    programs = Programs(t, b)
    t.check(wait_for(lambda: b.files("dl")), "the page starts a download")
    b.command("dl")
    b.shows("Downloads", "the list of downloads opens")
    b.key("period", "2")
    b.open("/plain", "Plain", "the link Cancel stops the download")
    b.command("dl")
    b.shows("Downloads", "the list of downloads opens again")
    b.is_value("document.links[1].textContent", "Restart",
               "the list has the link Restart")
    b.key("period", "2")
    programs.one("the link Restart starts the program")


def test_forced_tls(t):
    """A typed address starts a program also when force_https changes it."""
    b = t.browser("force_https=localhost\nssl_strict_certs=0\n" + FIRST,
                  t.url("/form", tls="self"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    for path in ("/file.bin", "/redirect"):
        url = t.url(path, tls="self", to="/file.bin")
        b.command(f"open {url.replace('https:', 'http:')}")
        programs.one(f"an address with http starts a program: {path}")


def test_question_while_typing(t):
    """A question about a download waits while the user types in the page."""
    b = t.browser(FIRST + "download_mode=ask\n", t.url("/typing"),
                  prepare=prepare)
    b.shows("Typing", "a page with a text entry loads")
    b.click()
    b.type("da")
    b.shows("V:da", "the user types in the entry")
    t.server.go.set()
    t.check(wait_for(lambda: message(b)), "the page starts a download")
    b.type("y")
    b.shows("V:day", "the entry gets the y")
    t.check(not b.files("dl"), "this y is not the answer", b.files("dl"))
    b.key("Escape", "y")
    t.check(wait_for(lambda: complete(b)), "the next y is the answer",
            b.files("dl"))


def test_load_of_user(t):
    """The old page cannot use the right of a load that the user starts.

    The page asks all the time, but it can miss the short moment.
    """
    b = t.browser(FIRST + "custom_uri=foo:,{home}/run.sh\n",
                  t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    for number, (way, to) in enumerate((
            ("frame", "foo:"), ("frame", "/redirect?to=foo:"),
            ("frame", "/redirect?to=/numbered.bin?id="),
            ("page", "/redirect?to=/numbered.bin?id="))):
        for command in (f"open {t.url('/slow', seconds='1', id=number)}",
                        "reload"):
            b.open("/spam", f"Spam {number}", way=way, to=to, id=number)
            b.command(command)
            programs.none(f"{command.split()[0]}: no program for a {way} "
                          f"that asks for {to}")
            b.command("tabnew")
            b.command("tabonly")


def test_opened_again(t):
    """An address from a session or a closed tab starts no program."""
    def session(browser):
        prepare(browser)
        browser.write(".xombrero/sessions/main_session",
                      f"{t.url('/file.bin')}\n{t.url('/link', to='/form')}\n")

    b = t.browser(FIRST, prepare=session)
    programs = Programs(t, b)
    t.check(wait_for(lambda: len(complete(b)) == 1),
            "a session downloads a file", b.files("dl"))
    programs.none("the start of a session starts no program")
    b.command("session save again")
    b.write(".xombrero/sessions/again", t.url("/file.bin") + "\n")
    b.command("session open again")
    t.check(wait_for(lambda: len(complete(b)) == 2),
            "the command session downloads a file", b.files("dl"))
    programs.none("the command session starts no program")

    b.command(f"tabnew {t.url('/once.bin')}")
    b.shows("Once", "a page loads")
    b.command("tabclose")
    b.command("tabundoclose")
    t.check(wait_for(lambda: len(complete(b)) == 3),
            "a closed tab downloads a file", b.files("dl"))
    programs.none("a closed tab starts no program")


def test_download_first(t):
    """An entry with @ downloads a type that WebKit can show."""
    b = t.browser("mime_type=@text/plain,{home}/run.sh\n"
                  "mime_type=application/x-doc,{home}/run.sh\n"
                  "mime_type=@application/octet-stream,donothing\n",
                  t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    b.command(f"open {t.url('/shown.txt')}")
    programs.one("a typed address of a text starts the program")
    t.check(b.files("dl") == ["shown.txt"] and
            f"{b.home}/dl/shown.txt" in b.read("ran"),
            "the program gets the file", b.read("ran"))
    b.keeps("Form", "the page stays")
    b.open("/watch", "Watch text", id="text", to="/shown.txt")
    t.check(wait_for(lambda: len(b.files("dl")) == 2),
            "a refresh downloads the text", b.files("dl"))
    programs.none("the refresh starts no program")

    count = len(t.server.requests("/shown.txt"))
    b.open("/framed", "Framed", to="/form")
    b.run_script("document.querySelector('iframe').src='/shown.txt'")
    t.check(wait_for(lambda: len(t.server.requests("/shown.txt")) > count),
            "a frame asks for the text")
    t.check(stays(lambda: len(b.files("dl")) == 2),
            "a frame shows the text", b.files("dl"))

    login = t.url("/document").replace("://", "://me:pa55word@")
    b.command(f"open {login}")
    programs.one("an entry without @ starts the program with the address")
    t.check(b.read("ran").endswith(t.url("/document") + "\n"),
            "the program does not get the login", b.read("ran"))
    t.check(len(b.files("dl")) == 2, "this downloads nothing",
            b.files("dl"))

    b.command(f"open {t.url('/file.bin')}")
    t.check(wait_for(lambda: complete(b)), "the file is complete",
            b.files("dl"))
    b.command("tabnew")
    programs.none("donothing starts no program")
    t.check(not message(b), "donothing shows no error")


def test_first_custom_uri(t):
    """Only the first custom_uri entry that matches starts a program."""
    b = t.browser("custom_uri=foo:b,{home}/run.sh\n"
                  "custom_uri=foo:,{home}/second.sh\n", t.url("/form"),
                  prepare=lambda b: (prepare(b), b.write(
                      "second.sh", b.read("run.sh").replace("$@", "second"),
                      0o700)))
    b.shows("Form", "a page loads")
    programs = Programs(t, b)
    b.open("/link", "Link", to="foo:bar")
    b.click()
    programs.one("two entries match, and one program starts")
    t.check(b.read("ran") == "foo:bar\n", "it is the first entry",
            b.read("ran"))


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
