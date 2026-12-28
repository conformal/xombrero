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

"""Pages, links, tabs, and movement in a page."""

import os
import re

from server import ClosedPort
from timing import wait_for


def test_hints_and_history(t):
    """Follow links with hints, and go back."""
    b = t.browser(url=t.url("/script"))
    b.shows("Script", "the page of the command line loads, scripts run")
    b.key("period", "1")
    b.shows("Form", "the hint command and 1 follow the first link")
    b.key("BackSpace")
    b.shows("Script", "BackSpace goes back")
    b.key("shift+BackSpace")
    b.shows("Form", "shift and BackSpace goes forward")
    b.open("/link", "Link", to="/single", target="_blank")
    b.click()
    b.shows("Single", "a link with target=_blank opens a tab")
    b.command("tabclose")
    b.shows("Link", "the first tab is still there")


def test_hint_in_new_tab(t):
    """The comma hint and the middle mouse button open a background tab."""
    b = t.browser("tab_style=compact\n", t.url("/single"))
    b.shows("Single", "the page loads")
    b.key("comma")
    t.check(wait_for(lambda: t.server.requests("/form")),
            "the comma hint loads the link")
    b.keeps("Single", "the comma hint does not change the shown tab")
    b.command("tabclose")
    b.shows("Form", "the link is in the next tab")

    b.open("/link", "Link", to="/form?id=middle")
    b.click(button=2)
    t.check(wait_for(lambda: t.server.requests("/form", id="middle")),
            "the middle button loads the link")
    b.keeps("Link", "the middle button does not change the shown tab")
    b.command("tabclose")
    b.shows("Form middle", "the link of the middle button is in the next tab")


def test_hint_target(t):
    """The period hint opens a link with target=_blank in the current tab."""
    b = t.browser("tab_style=compact\n", t.url("/form"))
    b.shows("Form", "a page loads")
    for path, title in (("/link", "Link"), ("/framed", "Framed")):
        b.open(path, title, to="/single", target="_blank")
        b.key("period")
        b.shows("Single", f"target=_blank in {path} opens in the tab")
        b.command("tabnext")
        b.keeps("Single", "there is no other tab")

        b.open(path, f"{title} new", to="/single", target="_blank", id="new")
        b.key("comma")
        b.keeps(f"{title} new", "the comma hint does not change the tab")
        b.command("tabnext")
        b.shows("Single", f"the comma hint in {path} opens a new tab")
        b.command("tabonly")
    for target in ("_self", "box"):
        b.open("/framed", f"Framed {target}", id=target, target=target,
               to=f"/single?id=in{target}")
        b.key("period")
        t.check(wait_for(lambda: t.server.requests(
            "/single", id=f"in{target}")), "the hint loads the link")
        b.keeps(f"Framed {target}",
                f"a link with target={target} stays in its frame")

    # only some frames with a sandbox can replace the page
    same = "allow-same-origin"
    for name, tokens, wanted in (
            ("none", same, "Framed none"),
            ("top", f"{same} allow-top-navigation", "Single top"),
            ("user", f"{same} allow-top-navigation-by-user-activation",
             "Single user")):
        b.open("/framed", f"Framed {name}", id=name, sandbox=tokens,
               to=f"/single?id={name}", target="_blank")
        b.key("period")
        t.check(wait_for(lambda: t.server.requests("/single", id=name)),
                f"the hint loads the link with sandbox={tokens}")
        b.shows(wanted, "the page opens in the correct place")


def test_hint_text(t):
    """A hint can be selected with the text of the link, also with quotes."""
    def prepare(browser):
        browser.write("quotes.html",
                      '<title>Quotes</title><a href="q1.html">it\'s $l one</a>'
                      ' <a href="q2.html">it\'s $l "two"</a>'
                      ' <a href="q3.html">other</a>')
        for i in (1, 2, 3):
            browser.write(f"q{i}.html", f"<title>Target {i}</title>")

    b = t.browser(prepare=prepare)
    b.shows("Favorites", "without an address the browser shows the home page")
    address = f"file://{b.home}/quotes.html"
    for text, target in (("t's $l O", 1), ('l "', 2), ("t's $l o", 1),
                         ("other", 3)):
        b.command(f"open {address}")
        b.shows("Quotes", "the page with quotes in the links loads")
        b.key("period")
        b.type(text)
        b.shows(f"Target {target}", f"the hint text {text} selects a link")


def first_move(t, browser, message):
    """Press j until the page moves.

    Directly after a load, a movement key can have no effect.
    """
    start = browser.title()

    def moved():
        browser.key("j")
        return browser.title() != start
    t.check(wait_for(moved), message)


def test_scroll(t):
    """The movement keys scroll the element that can scroll."""
    b = t.browser(url=t.url("/scroll"))
    b.shows("Scroll", "the page loads")
    first_move(t, b, "j moves an inner element")
    position = int(settled(b)[1:])
    for _ in range(2):
        position += 40
        b.key("j")
        b.shows(f"S{position}", f"j moves by one step to {position}")
    b.key("G")
    b.shows(re.compile(r"S\d{4,}"), "G goes to the end")
    b.key("g", "g")
    b.shows("S0", "gg goes to the start")


def open_tab(t, browser, path, title, **query):
    """Let a page open another page in a new tab."""
    browser.open("/link", f"Link {title}", id=title, target="_blank",
                 to=t.url(path, **query))
    browser.click()
    browser.shows(title, f"the link opens the page {title!r} in a new tab")


def test_opened_tab(t):
    """The keys belong to the tab on the screen, not to its opener."""
    b = t.browser(url=t.url("/form"))
    open_tab(t, b, "/position", "Position")
    first_move(t, b, "j scrolls in the new tab")
    b.command("tabclose")
    b.shows("Link Position", "the tab closes")

    open_tab(t, b, "/entry", "Entry")
    b.click(y=250)
    b.shows("Focus", "a click in the entry gives it the focus")
    b.key("ctrl+Left")
    b.shows("Link Entry", "the first tab is shown")
    b.type(f":open {t.url('/position', id='first')}")
    b.key("Return")
    b.shows("Position first",
            "the entry in the other tab does not get the keys of this tab")
    b.key("ctrl+Right")
    b.shows("Focus", "the new tab is shown")
    b.type("q1:x")
    b.key("Return")
    t.check(wait_for(lambda: t.server.requests("/headers", q="q1:x")),
            "its entry still gets the keys", t.server.log[-1].address)
    b.command("tabclose")

    open_tab(t, b, "/position", "Position last", id="last")
    b.key("ctrl+Left")
    b.shows("Link Position last", "the first tab is shown")
    b.command("tabclose")
    b.shows("Position last", "the opener closes")
    first_move(t, b, "j scrolls after the opener closed")


def test_marks_and_search(t):
    """The title of the page is the scroll position."""
    b = t.browser(url=t.url("/position"))
    b.shows("Position", "the page loads")
    first_move(t, b, "j moves the page")
    b.key("5", "0", "percent")
    b.shows(re.compile(r"P\d{3,}"), "50% goes to the middle")
    middle = settled(b)
    b.key("m", "a", "g", "g")
    b.shows("P0", "gg goes to the start")
    b.key("apostrophe", "a")
    b.shows(middle, "the mark a goes to the marked position")

    b.key("g", "g")
    b.shows("P0", "gg goes to the start again")
    b.key("slash")
    b.type("needle")
    b.key("Return")
    b.shows(re.compile(r"P[1-9]"), "/ finds the text")
    b.key("n")
    first = settled(b)
    b.key("n")
    t.check(wait_for(lambda: b.title() != first),
            "n goes to the next match", b.title())
    settled(b)
    b.key("N")
    t.check(wait_for(lambda: b.title() == first),
            "N goes to the match before", f"{b.title()}, not {first}")
    b.key("g", "g")
    b.shows("P0", "gg goes to the start after a search")
    b.key("question")
    b.type("line 299")
    b.key("Return")
    b.shows(re.compile(r"P\d{4,}"), "? finds text in the other direction")


def settled(browser):
    """Return the title when it does not change any more."""
    last = [None, 0]

    def same():
        title = browser.title()
        last[1] = last[1] + 1 if title == last[0] else 0
        last[0] = title
        return last[1] >= 8
    wait_for(same)
    return last[0]


def test_tabs(t):
    """Open, close, select and restore tabs."""
    b = t.browser("cmd_alias=xx,tabnew\nkeybinding=tabnew,C-y\n",
                  t.url("/plain"))
    b.shows("Plain", "the page loads")
    b.command(f"tabnew {t.url('/single')}")
    b.shows("Single", "tabnew opens a tab and shows it")
    b.key("period")
    b.shows("Form", "a hint follows the only link without a number")
    b.command("tabclose")
    b.shows("Plain", "tabclose shows the other tab")
    b.command("tabundoclose")
    b.shows("Form", "tabundoclose opens the closed tab again")
    b.key("BackSpace")
    b.shows("Single", "the restored tab has its history")

    b.key("ctrl+Left")
    b.shows("Plain", "ctrl and Left shows the tab before")
    b.key("2", "t")
    b.shows("Single", "2t shows the second tab")
    b.command("tabprevious")
    b.shows("Plain", "tabprevious shows the tab before")
    b.command("tabnext")
    b.shows("Single", "tabnext shows the next tab")
    b.command(f"xx {t.url('/form', id='alias')}")
    b.shows("Form alias", "a command alias works")
    b.key("ctrl+y")
    t.check(wait_for(lambda: b.title() != "Form alias"),
            "a keybinding setting works", b.title())
    b.command("tabs")
    b.key("Escape")
    b.command("tabonly")
    b.command("tabclose")
    b.open("/plain", "Plain last", id="last",
           message="the browser works after the tab list and tabonly")


def test_many_tabs(t):
    """Many tabs open and close without a crash."""
    b = t.browser(url=t.url("/plain"))
    b.shows("Plain", "the first tab loads")
    for i in range(12):
        b.command(f"tabnew {t.url('/script', id=i)}")
        b.shows(f"Script {i}", f"new tab {i} loads")
    for i in range(10, -1, -1):
        b.command("tabclose")
        b.shows(f"Script {i}", f"tab {i} is shown again")
    b.command("tabclose")
    b.shows("Plain", "the first tab is shown again")


def test_addresses(t):
    """Aliases, quick marks, the home page, the search entry, the clipboard."""
    b = t.browser(f"home={t.url('/single', id='home')}\n"
                  f"alias=zz,{t.url('/headers')}?alias=%s\n"
                  f"search_string={t.url('/headers')}?search=%s\n",
                  t.url("/form"))
    b.shows("Form", "the page loads")
    b.key("M", "q")
    b.key("g", "h")
    b.shows("Single home", "gh opens the page of the home setting")
    b.key("g", "o", "q")
    b.shows("Form", "goq opens the quick mark q")
    b.command("open zz word")
    b.shows("Headers", "an address alias opens its page")
    t.check(t.server.requests("/headers", alias="word"),
            "the address alias uses its argument", t.server.log[-1].address)
    b.key("F7")
    b.type("hello world")
    b.key("Return")
    t.check(wait_for(lambda: t.server.requests(
        "/headers", search="hello world")),
            "the search entry uses search_string", t.server.log[-1].address)
    b.open("/form", "Form yank", id="yank")
    b.key("y")
    b.open("/plain", "Plain", message="another page loads")
    b.key("p")
    b.shows("Form yank", "y and p copy and open an address")


def test_default_home(t):
    """Without a home setting, gh opens the favorites."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "the page loads")
    b.key("g", "h")
    b.shows("Favorites", "gh opens the favorites")


def test_failed_load(t):
    """The error page keeps the address of the page that did not load."""
    closed, other = ClosedPort(), ClosedPort()

    def prepare(browser):
        browser.write(".xombrero/js/localhost.js",
                      f'new Image().src="{t.url("/ran", id="auto")}&u="'
                      "+encodeURIComponent(location.href)")
        for name in (".xombrero", ".xombrero/js"):
            browser.chmod(name, 0o700)

    b = t.browser("save_global_history=1\nenable_js_autorun=1\n",
                  t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    t.check(wait_for(lambda: t.server.requests("/ran", id="auto")),
            "a script in the folder js runs on its site")

    gone = f"http://localhost:{closed.port}/single"
    b.command(f"open {gone}")
    t.check(wait_for(lambda: b.title() != "Form"),
            "an address that refuses the connection replaces the page")
    settled(b)
    t.check(not [r for r in t.server.requests("/ran", id="auto")
                 if str(closed.port) in r.address],
            "the script in the folder js does not run on the error page")
    b.command("session save error")
    t.check(wait_for(lambda: gone in b.read(".xombrero/sessions/error")),
            "a session keeps the address of the failed page",
            b.read(".xombrero/sessions/error"))
    closed.open()
    b.key("Escape", "F5")
    b.shows("Single", "a reload of the error page loads the address again")

    # a load that ends without a page keeps the error page
    b.open("/watch", "Watch x", id="x",
           to=f"http://localhost:{other.port}/never")
    t.check(wait_for(lambda: b.title() != "Watch x"),
            "a page can go to an address that refuses the connection")
    b.command(f"open {t.url('/no-content', id='error')}")
    t.check(wait_for(lambda: t.server.requests("/no-content", id="error")),
            "the server gets the request with the answer 204")
    b.command("session save error2")
    saved = wait_for(lambda: b.read(".xombrero/sessions/error2"))
    t.check("/never" in saved or "/no-content" in saved,
            "an answer without a page keeps an address on the error page",
            saved)
    b.open("/recorded", "Recorded")
    b.quit()
    history = b.read(".xombrero/history").splitlines()
    t.check(t.url("/recorded") in history,
            "a page that loads is in the history", history)
    t.check(not [line for line in history if "/never" in line],
            "a page that did not load is not in the history", history)


def files_with(browser, text):
    """Return the files in the home folder that hold the text."""
    found = []
    for folder, _, names in os.walk(browser.home):
        for path in (os.path.join(folder, name) for name in names):
            if os.path.isfile(path):
                with open(path, "rb") as file:
                    if text.encode() in file.read():
                        found.append(os.path.relpath(path, browser.home))
    return found


def saved_address(browser, name):
    """Save the session and return the address of its only tab."""
    browser.command(f"session save {name}")
    file = f".xombrero/sessions/{name}"
    wait_for(lambda: len(browser.read(file).splitlines()) == 2)
    return browser.read(file).splitlines()[-1]


def test_login_in_address(t):
    """The login of an address works, but no file gets the password."""
    def prepare(browser):
        browser.write("run.sh", f'#!/bin/sh\necho "$@" > {browser.home}/ran\n',
                      0o700)

    def login(name):
        return t.url("/login", host="me:pa55word@localhost", id=name)

    b = t.browser("save_global_history=1\n", t.url("/form"), prepare=prepare)
    b.shows("Form", "a page loads")
    b.open(login("one"), "Login one", "the login of the address works")
    b.value("0")        # a different title, to see the end of the reload
    b.key("F5")
    t.check(wait_for(lambda: len([
        request for request in t.server.requests("/login", id="one")
        if request.headers.get("Authorization")]) == 2),
            "a reload sends the login again")
    b.shows("Login one", "the page is there after the reload")
    b.command("favadd")
    b.command(f"run_script {b.home}/run.sh")
    t.check(wait_for(lambda: b.read("ran")) == t.url("/login", id="one")
            + "\n", "a program gets the address without the login",
            b.read("ran"))
    b.key("F6", "End")
    b.type("x")
    b.key("Return")
    b.shows("Login onex", "an edited address keeps the login")
    b.open("/form", "Form back", id="back")
    b.key("BackSpace")
    b.shows("Login onex", "back keeps the login")
    b.command(f"tabnew {login('tab')}")
    b.shows("Login tab", "a new tab uses the login")
    b.command("tabclose")
    b.shows("Login onex", "the tab closes")
    b.key("U")
    b.shows("Login tab", "a tab that opens again keeps the login")
    b.command("session save work")
    t.check(wait_for(lambda: t.url("/login", id="tab")
                     in b.read(".xombrero/sessions/work")),
            "a session has the address without the login",
            b.read(".xombrero/sessions/work"))
    b.command("tabonly")

    closed = ClosedPort()
    gone = f"localhost:{closed.port}/login?id=gone"
    b.command(f"open http://me:pa55word@{gone}")
    t.check(wait_for(lambda: not b.title().startswith("Login")),
            "an address that refuses the connection replaces the page")
    settled(b)
    found = saved_address(b, "gone")
    t.check(found == f"http://{gone}",
            "the entry of a failed page shows no login", found)
    closed.open()
    b.key("Escape", "F5")
    b.shows("Login gone", "a reload of the error page keeps the login")
    b.quit()
    t.check(t.url("/login", id="one") in b.read(".xombrero/history"),
            "the history has the address without the login",
            b.read(".xombrero/history"))
    t.check(t.url("/login", id="one") in b.read(".xombrero/favorites"),
            "the favorites have the address without the login",
            b.read(".xombrero/favorites"))
    t.check(not files_with(b, "pa55word"), "no file has the password",
            files_with(b, "pa55word"))


def test_strange_logins(t):
    """The browser removes each login that WebKit accepts, and only a login."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    site = f"localhost:{t.server.port}/plain"
    for name, address, wanted in (
            ("user", f"http://me@{site}?id=user", f"http://{site}?id=user"),
            ("space", f"http://me:a pa55word@{site}?id=space",
             f"http://{site}?id=space"),
            ("at", f"http://me:a@pa55word@{site}?id=at",
             f"http://{site}?id=at"),
            ("percent", f"http://me:%zz%40pa55word@{site}?id=percent",
             f"http://{site}?id=percent"),
            ("slash", f"http:///me:pa55word@{site}?id=slash",
             f"http://{site}?id=slash"),
            ("none", f"http://{site}?id=none&b:c@d/%40%7e#e:f@g",
             f"http://{site}?id=none&b:c@d/%40%7e#e:f@g")):
        b.open(address, f"Plain {name}")
        found = saved_address(b, name)
        t.check(found == wanted, f"{address} becomes {wanted}", found)

    b.command(f"open http://me:pa55word@[::1]:{t.server.port}/x")
    t.check(wait_for(lambda: not b.title().startswith("Plain")),
            "the test server does not use IPv6")
    settled(b)
    found = saved_address(b, "six")
    t.check(found == f"http://[::1]:{t.server.port}/x",
            "an IPv6 address stays complete", found)


def test_login_of_slow_page(t):
    """A new tab shows no login before its page arrives."""
    t.need_tool("import")

    def look():
        """Return the tab bar without the spinner, address and status bar."""
        return [b.pixels(*region) for region in regions]

    def opened(address):
        """Open a tab and wait for the request, which gets no answer."""
        count = len(t.server.requests("/slow"))
        b.command(f"tabnew {address}")
        return wait_for(lambda: len(t.server.requests("/slow")) > count)

    path = f"localhost:{t.server.port}/slow?seconds=300"
    for style, regions in (
            ("normal", ((0, 0, 270, 45), (140, 55, 600, 30),
                        (20, 725, 600, 40))),
            ("compact", ((0, 0, 1024, 80), (20, 725, 600, 40)))):
        b = t.browser(f"tab_style={style}\n", t.url("/form"))
        b.shows("Form", "a page loads")
        for plain, login in ((f"http://{path}", f"http://me:pa55word@{path}"),
                             (f"http://{path}", f"me:pa55word@{path}"),
                             (f"http:///{path}",
                              f"http:///me:pa55word@{path}")):
            opened(plain)
            b.keeps("xombrero", "the page of the new tab does not arrive")
            wanted = look()
            b.command("tabclose")
            b.shows("Form", "the tab closes")
            t.check(opened(login), f"{style}: a tab opens {login}")
            t.check(wait_for(lambda: look() == wanted, 5),
                    f"{style}: the window looks the same as with {plain}")
            b.command("tabclose")
            b.shows("Form", "the tab closes")


def test_link_with_login(t):
    """The status bar shows a link without its login."""
    t.need_tool("import")

    def status():
        return b.pixels(20, 725, 600, 40)

    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    pictures = []
    for i, host in enumerate(("localhost", "me:pa55word@localhost")):
        b.xdotool("mousemove", "512", "790")
        b.open("/link", f"Link {i}", id=i, to=t.url("/recorded", host=host))
        before = status()
        b.xdotool("mousemove", "512", "384")
        t.check(wait_for(lambda: status() != before),
                "the status bar shows the link")
        settled(b)
        pictures.append(status())
    t.check(pictures[0] == pictures[1], "the login is not in the status bar")
    b.click()
    b.shows("Recorded", "the link works")
    b.open(t.url("/link", host="me:pa55word@localhost", id="visited",
                 to="/recorded"), "Link visited")
    t.check(wait_for(lambda: b.value("document.links[0].style.color")
                     == "purple"),
            "a visited link has its colour on a page with a login")


def test_tab_numbers(t):
    """The keys gt and gT take a number, as in vi."""
    b = t.browser(url=t.url("/plain", id=1))
    b.shows("Plain 1", "the first tab loads")
    for i in range(2, 6):
        b.command(f"tabnew {t.url('/plain', id=i)}")
        b.shows(f"Plain {i}", f"tab {i} opens")
    for keys, number in (("3gT", 2), ("4gt", 4), ("1gt", 1), ("2gT", 4),
                         ("gt", 5), ("gt", 1), ("gT", 5), ("gT", 4)):
        b.type(keys)
        b.shows(f"Plain {number}", f"{keys} goes to tab {number}")
    b.type("9gt")
    b.keeps("Plain 4", "9gt does nothing with 5 tabs")
