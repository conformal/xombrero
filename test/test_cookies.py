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

"""Cookies: the white list, volatile cookies, the file and other storage.

The page /cookie sets the session cookie sess=1 and the cookie keep=2.  The
site localhost is in the white list of most tests, the site other.test is not.
"""

import re

from server import OTHER
from timing import SLOW, stays, wait_for

JAR = ".xombrero/cookies.txt"
WHITELIST = "enable_cookie_whitelist=1\ncookie_wl=localhost\n"
VOLATILE = WHITELIST + "allow_volatile_cookies=1\n"
# Cookies of an earlier run: one of a permitted site, one of another site.
SAVED = ("#HttpOnly_localhost\tFALSE\t/\tFALSE\t2999999999\tlogin\tL1\tLax\n"
         ".old.test\tTRUE\t/\tFALSE\t2999999999\told\tO1\n")


class Site:
    """Set cookies on a site, and look at the cookies that it gets back."""

    def __init__(self, test, browser, host="localhost"):
        self.test = test
        self.browser = browser
        self.host = host

    def set(self):
        ident = str(len(self.test.server.log))
        self.browser.open("/cookie", re.compile(f"Cookie {ident}\\b"),
                          f"{self.host} sets cookies", host=self.host,
                          id=ident)

    def sent(self):
        """Load a page and return the cookies that the browser sent."""
        ident = str(len(self.test.server.log))
        url = self.test.url("/headers", host=self.host, id=ident)
        self.browser.command(f"open {url}")
        requests = wait_for(
            lambda: self.test.server.requests("/headers", id=ident))
        return requests[-1].cookie if requests else "no request"

    def accepted(self, message):
        """Check that the browser sends the cookie keep."""
        self.set()
        # the cookie arrives in another process
        found = []

        def kept():
            found[:] = [self.sent()]
            return "keep=2" in found[0]
        self.test.check(wait_for(kept), message, found)

    def sends(self, wanted, message):
        found = self.sent()
        self.test.check(wanted in found, message, found)

    def sends_none(self, message):
        found = self.sent()
        self.test.check(not found, message, found)

    def rejected(self, message):
        """Check that the browser does not keep a new cookie."""
        self.set()
        self.test.check(stays(lambda: not self.sent()), message,
                        self.sent())


def prepare(browser):
    browser.write(JAR, SAVED)


def saved(browser, name):
    """Wait until the file has the name."""
    return wait_for(lambda: name in browser.read(JAR))


def test_whitelist(t):
    """Only the sites in the white list can keep a cookie."""
    b = t.browser(WHITELIST, t.url("/form"))
    b.shows("Form", "a page loads")
    Site(t, b, OTHER).rejected("a site that is not in the list has no cookie")
    Site(t, b).accepted("a site in the list has its cookies")
    b.command("cookiejar")
    b.shows("Cookie Jar", "the cookie jar opens")
    text = b.value("document.body.innerText")
    t.check("keep" in text and OTHER not in text,
            "the cookie jar shows only the permitted cookies", text)


def test_toggle(t):
    """cookie toggle permits a site for this session."""
    b = t.browser("browser_mode=whitelist\nsave_rejected_cookies=1\n",
                  t.url("/plain"))
    b.shows("Plain without scripts", "a page loads")
    site = Site(t, b)
    site.rejected("the mode whitelist rejects cookies")
    b.command("cookie toggle")
    site.accepted("cookie toggle permits the cookies")
    site.sends("sess=1", "the session cookie is there too")

    b = t.browser("enable_cookie_whitelist=1\n", t.url("/plain"))
    b.shows("Plain", "a page loads with an empty white list")
    site = Site(t, b)
    site.rejected("an empty white list permits no cookie")
    b.command("cookie toggle fqdn")
    site.accepted("the first entry turns the cookies on")
    b.command("cookie toggle fqdn")
    site.sends_none("no cookie is sent after the last entry is removed")


def test_enabled_setting(t):
    """cookies_enabled=0 sends no cookie, and keeps the file."""
    b = t.browser(url=t.url("/plain"))
    b.shows("Plain", "a page loads")
    site = Site(t, b)
    site.accepted("cookies are on")
    b.command("set cookies_enabled=0")
    site.sends_none("cookies_enabled=0 sends no cookie")
    site.set()
    site.sends_none("cookies_enabled=0 keeps no new cookie")
    b.command("set cookies_enabled=1")
    site.sends("keep=2", "cookies_enabled=1 finds the cookie again")
    b.quit()
    t.check("keep" in b.read(JAR), "the cookie is in the file", b.read(JAR))

    b.configure("cookies_enabled=0\n")
    b.start(t.url("/plain", id="again"))
    b.shows("Plain again", "the browser starts with cookies_enabled=0")
    site.sends_none("it sends no cookie")
    t.check("keep" in b.read(JAR), "the cookie is still in the file")
    b.command("set cookies_enabled=1")
    site.sends("keep=2", "cookies_enabled=1 sends the cookie of the file")
    Site(t, b, OTHER).accepted("a new cookie is possible")
    t.check(saved(b, OTHER), "the new cookie is in the file", b.read(JAR))
    b.quit()
    t.check(OTHER in b.read(JAR) and "localhost" in b.read(JAR),
            "both cookies are in the file at the end", b.read(JAR))


def volatile(t, end, how):
    """Volatile cookies live until the browser ends, in each case."""
    b = t.browser(VOLATILE, t.url("/plain"), prepare=prepare)
    b.shows("Plain", "a page loads")
    Site(t, b, OTHER).accepted(
        "a site that is not in the list has a volatile cookie")
    Site(t, b).accepted("a site in the list has its cookies")
    t.check(saved(b, "keep"), "the permitted cookie is in the file")
    end(b)
    jar = b.read(JAR)
    if how == "quit":
        t.check(OTHER not in jar, "the end removes the volatile cookies", jar)
    t.check("login" in jar and "keep" in jar,
            f"the permitted cookies stay after {how}", jar)

    # without the white list, nothing removes the cookie later
    b.configure("")
    b.start(t.url("/plain", id="next"))
    b.shows("Plain next", "the next start is without a white list")
    other = Site(t, b, OTHER)
    other.sends_none("the volatile cookie is gone")
    jar = b.read(JAR)
    t.check(OTHER not in jar and "login" in jar and "keep" in jar,
            "the file has only the permitted cookies", jar)
    Site(t, b).sends("login=L1", "the login cookie is still sent")
    other.accepted("a normal cookie is possible now")
    t.check(saved(b, OTHER), "it is in the file")
    b.quit()
    t.check(OTHER in b.read(JAR) and "login" in b.read(JAR),
            "a normal end keeps all cookies", b.read(JAR))
    b.start(t.url("/plain", id="last"))
    b.shows("Plain last", "the last start")
    other.sends("keep=2", "the normal cookie is sent after a new start")


def test_volatile_quit(t):
    """The normal end of the browser removes the volatile cookies."""
    volatile(t, lambda browser: browser.quit(), "quit")


def test_volatile_kill(t):
    """The next start removes the volatile cookies after a crash."""
    volatile(t, lambda browser: browser.kill(), "a crash")


def test_volatile_restart(t):
    """The restart command removes the volatile cookies."""
    # without an address: a restart also opens the address of the start again
    b = t.browser(VOLATILE)
    b.shows("Favorites", "the browser starts")
    other = Site(t, b, OTHER)
    other.accepted("a site that is not in the list has a volatile cookie")
    Site(t, b).accepted("a site in the list has its cookies")
    t.check(saved(b, "keep"), "the permitted cookie is in the file")
    b.open("/form", "Form")
    b.restart()
    b.shows("Form", "restart opens the page again")
    jar = b.read(JAR)
    t.check(OTHER not in jar and "keep" in jar,
            "the restart removes only the volatile cookies", jar)
    other.sends_none("the volatile cookie is not sent")
    b.command("set enable_cookie_whitelist=0")
    other.accepted("cookies are possible when the white list is off")
    b.quit()
    t.check(OTHER in b.read(JAR),
            "a cookie stays when the white list is off at the end",
            b.read(JAR))


def test_session_entry(t):
    """An entry for the session loses its cookies, a saved entry does not."""
    b = t.browser(WHITELIST, t.url("/plain", host=OTHER))
    b.shows("Plain", "a page loads")
    other = Site(t, b, OTHER)
    b.command("cookie toggle fqdn")
    other.accepted("an entry for the session permits cookies")
    b.quit()
    t.check(OTHER not in b.read(JAR), "the end removes these cookies",
            b.read(JAR))
    b.start(t.url("/plain", host=OTHER, id="two"))
    b.shows("Plain two", "the second start")
    b.command("cookie save fqdn")
    other.accepted("a saved entry permits cookies")
    b.quit()
    t.check(OTHER in b.read(JAR), "the end keeps these cookies", b.read(JAR))
    b.start(t.url("/plain", host=OTHER, id="three"))
    b.shows("Plain three", "the third start")
    other.sends("keep=2", "the browser sends them again")
    b.kill()
    t.check(OTHER in b.read(JAR), "a crash keeps them too", b.read(JAR))


def test_read_only(t):
    """read_only_cookies=1 does not change the file."""
    b = t.browser(VOLATILE + "read_only_cookies=1\n",
                  t.url("/headers", id="first"), prepare=prepare)
    b.shows("Headers first", "a page loads")
    first = t.server.requests("/headers", id="first")[0].cookie
    t.check("login=L1" in first, "the first request has the saved cookie",
            first)
    before = b.read(JAR)
    Site(t, b).accepted("a new cookie is possible in memory")
    b.quit()
    t.check(b.read(JAR) == before and "old" in before,
            "the file did not change", b.read(JAR))


def test_session_timeout(t):
    """session_timeout is the life of a session cookie."""
    b = t.browser(url=t.url("/plain"))
    b.shows("Plain", "a page loads")
    Site(t, b).accepted("a site sets cookies")
    t.check(saved(b, "sess"), "the session cookie is in the file")
    b.quit()
    b.start(t.url("/plain", id="two"))
    b.shows("Plain two", "the second start")
    cookies = Site(t, b).sent()
    t.check("sess=1" in cookies and "keep=2" in cookies,
            "a session cookie stays by default", cookies)

    b = t.browser("session_timeout=0\n", t.url("/plain"))
    b.shows("Plain", "a page loads with session_timeout=0")
    Site(t, b).accepted("a site sets cookies")
    t.check(saved(b, "keep"), "the cookies are in the file")
    b.quit()
    b.start(t.url("/plain", id="two"))
    b.shows("Plain two", "the second start")
    cookies = Site(t, b).sent()
    t.check("sess" not in cookies and "keep=2" in cookies,
            "session_timeout=0 removes a session cookie at the end", cookies)

    seconds = int(3 * SLOW)
    b = t.browser(f"session_timeout={seconds}\n", t.url("/plain"))
    b.shows("Plain", f"a page loads with session_timeout={seconds}")
    site = Site(t, b)
    site.accepted("a site sets cookies")
    t.check(wait_for(lambda: "sess" not in site.sent(), 10 + seconds),
            "the session cookie ends after this time", site.sent())
    site.sends("keep=2", "the other cookie stays")


def test_many_cookies(t):
    """The start removes only the cookies that are not permitted."""
    def many(browser):
        lines = ["# comment\n", "\n"]
        for i in range(4000):
            only = "#HttpOnly_" if i % 3 == 0 else ""
            host = f".keep{i}.test" if i % 2 else f"drop{i}.test"
            lines.append(f"{only}{host}\tTRUE\t/\tFALSE\t2999999999\t"
                         f"n\tv{i}\tLax\n")
        browser.write(JAR, "".join(lines))

    b = t.browser(WHITELIST + "cookie_wl=re:^\\.keep[0-9]+\\.test$\n",
                  t.url("/plain"), prepare=many)
    b.shows("Plain", "the browser starts with 4000 saved cookies")
    Site(t, b).accepted("a site in the list has its cookies")

    def kept():
        return [line for line in b.read(JAR).splitlines() if ".test" in line]
    t.check(saved(b, "localhost"), "the new cookie is in the file")
    before = kept()
    t.check(len(before) == 2000 and all("keep" in line for line in before),
            "the start removes only the cookies that are not permitted",
            len(before))
    b.quit()
    t.check(kept() == before and "localhost" in b.read(JAR),
            "the end does not change the permitted cookies", len(kept()))
    t.check("cookies.keep" not in b.files(".xombrero"),
            "no temporary file stays", b.files(".xombrero"))


def test_other_storage(t):
    """The cache storage and the other storage follow the cookie list."""
    new = re.compile(r"Cache (new|old)")
    b = t.browser("enable_cookie_whitelist=1\ncookie_wl=other.test\n",
                  t.url("/cache-storage"))
    b.shows("Cache none", "a site that is not in the list has no cache "
            "storage")
    b.open("/other-storage", "no files, no database",
           "it has no other storage")
    b.command("cookie toggle fqdn")
    b.open("/other-storage", "no files, no database",
           "a permitted site has no file system and no database")
    b.open("/cache-storage", new, "a permitted site has the cache storage")
    b.command("cookie toggle fqdn")
    b.open("/cache-storage", "Cache none",
           "without the entry it has no cache storage again")

    b = t.browser(url=t.url("/cache-storage"))
    b.shows(new, "without a white list a site has the cache storage")
    b.open("/other-storage", "no files, no database",
           "without a white list there is no other storage")
