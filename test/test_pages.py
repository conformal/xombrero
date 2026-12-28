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

"""The internal pages (about:): content, escaped text and the session key.

An internal page shows text that comes from the web and from files.  This text
must never become markup.  The tests use the unknown element <xi>: a page with
an xi element did not escape its text.
"""

import os
import re
import time

from server import ClosedPort
from timing import stays, wait_for

TITLES = {
    "about": "About",
    "allthethings": "About All The Things _o/",
    "certs": None,
    "cookiejar": "Cookie Jar",
    "cookiewl": None,
    "downloads": "Downloads",
    "favorites": "Favorites",
    "help": "xombrero",
    "history": "History",
    "https": None,
    "jshosts": "JavaScript Hosts",
    "jshostwl": "Script Host Whitelist",
    "jswl": "JavaScript Whitelist",
    "marco": "Marco Sez...",
    "plwl": None,
    "runtime": "Runtime Settings",
    "search": "Choose a search engine",
    "set": "Settings",
    "startpage": None,
    "stats": "Statistics",
    "webkit": "About Webkit",
}

# The number of xi elements, and if the text <xi> is in the page or an entry.
MARKUP = ("document.querySelectorAll('xi').length+' '+"
          "(document.documentElement.textContent.includes('<xi>')||"
          "[...document.querySelectorAll('input')]"
          ".some(i=>i.value.includes('<xi>')))")

# The session key of the shown internal page.
KEY = ("const key=document.documentElement.innerHTML"
       ".match(/xxxt:\\/\\/[0-9]+\\/([0-9a-f]+)/)[1];")

# The title of the page /title-script.
SCRIPT = "<img src=x onerror=\"document.title='ESCAPED'\">"

FAVORITES = ".xombrero/favorites"


def is_escaped(browser, page):
    browser.is_value(MARKUP, "0 true",
                     f"{page} shows <xi> as text, not as markup")


def test_all_pages(t):
    """Each internal page opens, and the back command leaves it."""
    b = t.browser(f"ssl_ca_file={t.certificate('ca')}\n", t.url("/form"))
    b.shows("Form", "a web page loads")
    for name, title in TITLES.items():
        b.open("/plain", f"Plain {name}", id=name)
        b.command(f"open about:{name}")
        if title:
            b.shows(title, f"about:{name} opens")
        else:
            b.shows(re.compile(f"(?!Plain {name}$)."), f"about:{name} opens")
    for command, title in (("about", "About"), ("history", "History"),
                           ("favorites", "Favorites"), ("dl", "Downloads"),
                           ("cookiejar", "Cookie Jar"), ("set", "Settings"),
                           ("js hosts", "JavaScript Hosts"),
                           ("stats", "Statistics"), ("help", "xombrero")):
        b.open("/plain", f"Plain {title}", id=title)
        b.command(command)
        b.shows(title, f"the command {command} opens its page")
        b.key("BackSpace")
        b.shows(f"Plain {title}", "back leaves the internal page")


def test_first_start(t):
    """The first start of a version shows a welcome text, not an error."""
    def new(b):
        b.write(".xombrero/startofday", "0.1")

    b = t.browser(prepare=new)
    b.shows("Welcome", "the first start of a version shows the welcome page")
    b.is_value("/Exception/.test(document.body.innerText)", "false",
               "the welcome page reports no error")
    b.open("about:about", "About")
    b.open("about:startpage", "Welcome", "the page opens again")
    b = t.browser("bogus=1\n", prepare=new)
    b.shows("Startup Exception", "an error at the first start is reported")
    b.is_value("/Welcome[^]*bogus/.test(document.body.innerText)", "true",
               "the page has the welcome text and the error")


def test_help(t):
    """about:help holds the manual."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a web page loads")
    b.command("help")
    b.shows("xombrero", "the help page opens")
    # a page that is not complete has the same title
    b.keeps("xombrero", "the help page stays")
    b.is_value("['NAME','COMMAND PROMPT','allow_volatile_cookies']"
               ".every(x=>document.body.textContent.includes(x))", "true",
               "the help page has the text of the manual")
    b.is_value("document.body.textContent.length>50000", "true",
               "the help page has the complete manual")


def test_source_view(t):
    """ctrl and s changes between the page and its source."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "the page loads")
    for path, title in ((t.url("/form"), "Form"),
                        ("about:stats", "Statistics")):
        b.open(path, title)
        b.key("ctrl+s")
        b.shows("Source", f"the source of {title} is shown")
        b.is_value("document.body.textContent.includes('</title>')", "true",
                   "the source has the markup as text")
        b.key("ctrl+s")
        b.shows(title, f"the page {title} is shown again")

    b.key("ctrl+s")
    b.shows("Source", "the source is shown")
    b.open("/single", "Single", message="a new address leaves the source view")
    b.key("ctrl+s")
    b.shows("Source", "one key shows the source of the new page")

    # the source arrives after the next page started to load
    b.open("/plain", "Plain")
    b.key("ctrl+s")
    b.command(f"open {t.url('/single', id='late')}")
    b.shows("Single late", "a page loads directly after the source key")
    b.keeps("Single late", "a late source does not replace the new page")


def test_escape_settings(t):
    """Text of the configuration file is escaped."""
    b = t.browser("search_string=http://x.test/?q=%s'\"<xi>&amp;\n"
                  "js_wl=re:<xi>'\nbogus<xi>=1\n")
    b.shows("Startup Exception", "a bad line in the configuration file is "
            "reported on the start page")
    is_escaped(b, "about:startpage")
    b.open("about:set", "Settings")
    is_escaped(b, "about:set")
    b.open("about:runtime", "Runtime Settings")
    is_escaped(b, "about:runtime")
    b.is_value("document.getElementsByName('search_string')[0].value=="
               "'http://x.test/?q=%s\\'\"<xi>&amp;'", "true",
               "an entry on about:runtime has the complete value")
    b.open("about:runtime", "Runtime Settings")
    b.run_script(KEY + "document.title='wait';location="
                 "'xxxt://8/'+key+'/1?cookie_policy=%3Cxi%3E'")
    b.shows("Runtime Settings", "about:runtime rejects a bad value")
    is_escaped(b, "the list of rejected values")
    b.open("about:jswl", "JavaScript Whitelist")
    is_escaped(b, "about:jswl")


def test_escape_history(t):
    """The title and the address of a web page are escaped in the history."""
    b = t.browser(url=t.url("/title-script"))
    b.shows(SCRIPT, "a page has a script in its title")
    b.open(t.url("/quote'onmouseover='document.title=/ESCAPED/.source'x='"),
           "Quote", "the address of a page has a script")
    b.command("history")
    b.shows("History", "the history opens")
    b.is_value("['onmouseover=','onerror='].every("
               "x=>document.body.innerHTML.includes(x))", "true",
               "the history lists both pages (control)")
    b.command("history")
    b.shows("History", "the history opens")
    b.is_value("document.querySelectorAll('img[src=x],[onmouseover]').length",
               "0", "the history has no markup of a web page")
    b.command("history")
    b.shows("History", "the history opens again")
    b.run_script("for(const a of document.links)"
                 "a.dispatchEvent(new MouseEvent('mouseover'))")
    b.keeps("History", "the mouse over a link starts no script of an address")
    b.command("open about:allthethings")
    b.shows(TITLES["allthethings"], "the page with all lists opens")
    b.is_value("document.querySelectorAll('img[src=x],[onmouseover]').length",
               "0", "the page with all lists has no markup of a web page")


def test_escape_favorites(t):
    """The title of a web page is escaped in the favorites."""
    b = t.browser(url=t.url("/title-script"))
    b.shows(SCRIPT, "a page has a script in its title")
    b.command("favadd")
    t.check(wait_for(lambda: "<img src=x" in b.read(FAVORITES)),
            "favadd saves the title", b.read(FAVORITES))
    b.command("favorites")
    b.shows("Favorites", "the favorites open")
    b.keeps("Favorites", "a title in the favorites starts no script")
    b.is_value("document.querySelectorAll('img[src=x]').length", "0",
               "the favorites have no markup of a web page")


def test_favorites(t):
    """The file of the favorites holds raw text, also from old versions."""
    def prepare(browser):
        browser.write(FAVORITES, f"\nOld # title\n{t.url('/old')}#frag\n"
                      f"&lt;b>x\n{t.url('/old2')}")

    markup, own = t.url("/title-markup"), t.url("/title-hash") + "?a#b"
    b = t.browser(url=markup, prepare=prepare)
    b.shows(re.compile("<xi>"), "a page with markup in the title loads")
    b.command("favadd")
    t.check(wait_for(lambda: f"<xi>&amp;'\" #1 C\\\n{markup}"
                     in b.read(FAVORITES)),
            "the file holds the title as it is", b.read(FAVORITES))
    b.open(own, re.compile("Two"), "a page with # in the title loads")
    b.command("favadd <i>own</i> # name")
    t.check(wait_for(lambda: f"<i>own</i> # name\n{own}"
                     in b.read(FAVORITES)),
            "favadd accepts an own title", b.read(FAVORITES))
    b.open("/title-lines", "line two")
    b.command("favadd")
    t.check(wait_for(lambda: f"\nline two\n{t.url('/title-lines')}"
                     in b.read(FAVORITES)),
            "a title of two lines becomes one line", b.read(FAVORITES))

    b.open("about:favorites", "Favorites")
    is_escaped(b, "about:favorites")
    start = len(t.url())
    wanted = ("Old # title=/old#frag|&lt;b>x=/old2|"
              "<xi>&amp;'\" #1 C\\=/title-markup|"
              "<i>own</i> # name=/title-hash?a#b|line two=/title-lines")
    b.is_value("[...document.links].map(a=>a.textContent+'='+"
               f"a.href.slice({start})).join('|')", wanted,
               "the page lists the old and the new entries")
    b.command("favedit")
    b.shows("Favorites", "favedit opens the favorites")
    b.run_script("[...document.links].filter(a=>a.textContent=='X')[1]"
                 ".click()")
    t.check(wait_for(lambda: "old2" not in b.read(FAVORITES)),
            "a click on X removes the entry")
    t.check(b.read(FAVORITES) == (
        f"Old # title\n{t.url('/old')}#frag\n<xi>&amp;'\" #1 C\\\n{markup}\n"
        f"<i>own</i> # name\n{own}\nline two\n{t.url('/title-lines')}\n"),
            "the other entries do not change", b.read(FAVORITES))


def completed(b, text, tabs=1):
    """Complete the address of an open command.  Return the address."""
    def lines():
        return b.read(".xombrero/command_history").splitlines()

    count = len(lines())
    b.key("Escape")
    b.type(f":open {text}")
    b.key(*["Tab"] * tabs, "Return")
    wait_for(lambda: len(lines()) > count)
    return lines()[-1].partition("open ")[2]


def test_complete_command(t):
    """Tab completes the addresses of the history and of the favorites."""
    def prepare(browser):
        browser.write(FAVORITES, "\n".join((
            "", "No address", "none", "Blank", "about:blank",
            "Both", t.url("/plain", id="both"),
            "Two times", t.url("/plain", id="fav"),
            "Two times", t.url("/plain", id="fav"),
            "Login", t.url("/headers", host="me:pa55word@localhost"),
            "Long", t.url("/long", id="x" * 5000),
            "No second line")))

    b = t.browser("history_autosave=1\n", t.url("/plain", id="both"),
                  prepare=prepare)
    b.shows("Plain both", "a page that is also a favorite loads")
    both, fav = (t.url("/plain", id=i) for i in ("both", "fav"))
    text = t.url("/pl").partition("://")[2]
    for tabs, wanted, name in ((1, both, "the page of the history is first"),
                               (2, fav, "the favorite is next"),
                               (3, both, "the third Tab starts again"),
                               (4, fav, "no address is there two times")):
        found = completed(b, text, tabs)
        t.check(found == wanted, name, found)
        b.shows(re.compile("Plain"), "the address loads")
        # the history gets each page that loads: start with one page again
        b.quit()
        b.start(both)
        b.shows("Plain both", "the browser starts again")
    found = completed(b, "about:bl")
    t.check(found == "about:blank", "an address without :// works", found)
    text = t.url("/he").partition("://")[2]
    found = completed(b, text)
    t.check(found == t.url("/headers"),
            "the login of a favorite is not in the completion", found)
    long = t.url("/lo").partition("://")[2]
    found = completed(b, long)
    t.check(found == long, "an address that is too long is not there", found)


def windows(b):
    """Return the windows of the browser, also the list of the completion."""
    return b.xdotool("search", "--onlyvisible", "--class", "Xombrero").split()


def page_has(b, text):
    """Wait for a text in the page, also when the page loads again."""
    return wait_for(lambda: b.value(
        f"document.body.textContent.includes('{text}')") == "true")


def list_closes(b, start, rest):
    """Type two texts in the address entry: only the first one has a match."""
    count = len(windows(b))
    b.key("F6")
    b.type(start)
    if not wait_for(lambda: len(windows(b)) > count):
        return False
    b.type(rest)
    return wait_for(lambda: len(windows(b)) == count)


def test_complete_address(t):
    """The list below the address entry has the favorites."""
    b = t.browser(url=t.url("/form"), prepare=lambda browser: browser.write(
        FAVORITES, "".join(f"{i}\n{t.url('/plain', id=i)}\n"
                           for i in ("one", "one", "two"))))

    b.shows("Form", "a page loads")
    for downs, title in ((1, "one"), (2, "two")):
        count = len(windows(b))
        b.key("F6")
        b.type(t.url("/pl"))
        t.check(wait_for(lambda n=count: len(windows(b)) > n),
                "a list opens below the entry", windows(b))
        b.key(*["Down"] * downs, "Return")
        b.shows(f"Plain {title}", f"row {downs} is the favorite {title}")


def test_complete_change(t):
    """The completion follows the changes of the favorites."""
    b = t.browser("history_autosave=1\n", t.url("/plain"),
                  prepare=lambda browser: browser.write(
                      FAVORITES, f"One\n{t.url('/one')}\n"))
    b.shows("Plain", "a page loads")
    host = t.url("/").partition("://")[2]
    b.write(FAVORITES, f"One\n{t.url('/one')}\nTwo\n{t.url('/two')}\n"
            f"Page\n{t.url('/plain')}\n")     # as a different browser does
    b.command("favedit")
    b.shows("Favorites", "the favorites open")
    b.is_value("document.links.length", "6", "the page shows the new file")
    found = completed(b, host + "tw")
    t.check(found == t.url("/two"), "a new favorite is there", found)

    for left in (2, 1, 0):
        b.command("favedit")
        b.shows("Favorites", "the favorites open")
        b.run_script("[...document.links].find(a=>a.textContent=='X')"
                     ".click()")
        t.check(wait_for(lambda n=left: len(
            b.read(FAVORITES).splitlines()) == 2 * n),
                f"{left} favorites stay", b.read(FAVORITES))
    t.check(page_has(b, "No favorites"), "the page shows no favorites")
    t.check(list_closes(b, t.url("/"), "on"), "the address entry has the page "
            "of the history, but not the removed favorite", windows(b))

    found = completed(b, host + "on")
    t.check(found == host + "on", "a removed favorite is not there", found)
    found = completed(b, host + "pl")
    t.check(found == t.url("/plain"), "a page of the history stays", found)


def test_complete_forget(t):
    """A page that the user removes from the history is not completed."""
    def prepare(browser):
        browser.write(".xombrero/history", "".join(
            f"{t.url('/plain', id=i)}\n{i}\n{time.ctime()}\n"
            for i in ("one", "two", "zero")))
        browser.write(FAVORITES, f"Two\n{t.url('/plain', id='two')}\n")

    b = t.browser("save_global_history=1\n", "about:history",
                  prepare=prepare)
    b.shows("History", "the history opens")
    b.run_script("[...document.querySelectorAll('tr')].find("
                 "e=>e.textContent.includes('one'))"
                 ".querySelector('td:last-child a').click()")
    t.check(wait_for(lambda: b.value(
        "document.body.textContent.includes('one')") == "false"),
            "a click on X removes the page")
    start = t.url("/plain") + "?id="
    t.check(list_closes(b, start, "on"),
            "the address entry does not have the removed page", windows(b))
    b.key("Escape")
    b.is_value("document.body.textContent.includes('zero')", "true",
               "the other pages stay")
    b.run_script("[...document.links].find("
                 "a=>a.textContent.includes('Remove All')).click()")
    t.check(page_has(b, "No History"), "Remove All empties the history")
    t.check(list_closes(b, start, "ze"),
            "Remove All removes the other page, but the favorite stays",
            windows(b))


def test_complete_no_file(t):
    """Without the file of the favorites, the completion has no favorites."""
    b = t.browser("history_autosave=1\n", t.url("/plain"),
                  prepare=lambda browser: browser.write(
                      FAVORITES, f"One\n{t.url('/one')}\n"))
    b.shows("Plain", "a page loads")
    os.remove(b.path(FAVORITES))
    b.command("favorites")
    text = t.url("/on").partition("://")[2]
    found = completed(b, text)
    t.check(found == text, "the favorite is not there", found)


def row_click(name):
    """Return a script that uses the first link in the row of a cookie."""
    return ("[...document.querySelectorAll('tr')].find(r=>r.cells[1]&&"
            f"r.cells[1].textContent=={name}).querySelector('a').click()")


def test_cookie_jar(t):
    """The links in the cookie jar remove the correct cookies."""
    b = t.browser(url=t.url("/cookie-names"))
    b.shows("Cookie names", "a page sets cookies with special characters")
    b.open("about:cookiejar", "Cookie Jar")
    is_escaped(b, "about:cookiejar")
    b.open("about:cookiejar", "Cookie Jar")
    name = "\"z&'<xi>\""
    b.is_value("[...document.querySelectorAll('td')]"
               f".filter(x=>x.textContent=={name}).length", "1",
               "the cookie jar has the correct name")
    b.run_script(row_click(name))
    t.check(wait_for(lambda: "<xi>" not in b.read(".xombrero/cookies.txt")),
            "the link removes a cookie with special characters",
            b.read(".xombrero/cookies.txt"))
    b.open("/cookie-list", "Sent m=1", "the other cookie stays")

    # another tab changes the cookies after the page was made
    b.open("about:cookiejar", "Cookie Jar")
    b.command(f"tabnew {t.url('/cookie-a')}")
    b.shows("Cookie a", "another tab sets a cookie")
    b.key("ctrl+Left")
    b.shows("Cookie Jar", "the first tab is shown")
    b.run_script(row_click('"m"'))
    t.check(wait_for(lambda: "\tm\t" not in b.read(".xombrero/cookies.txt")),
            "the link removes the cookie of its row")
    b.command(f"tabnew {t.url('/cookie-list')}")
    b.shows("Sent a=1", "the cookie of the other tab stays")
    b.command("tabclose")

    b.command(f"tabnew {t.url('/cookie-a', host='127.0.0.1')}")
    b.shows("Cookie a", "another site sets a cookie")
    b.command("tabnew about:cookiejar")
    b.shows("Cookie Jar", "the cookie jar opens")
    # the link follows the heading with the name of the domain
    b.run_script("[...document.querySelectorAll('h2')].find("
                 "h=>h.textContent=='localhost').nextElementSibling"
                 ".querySelector('a').click()")
    t.check(wait_for(lambda: "localhost" not in
                     b.read(".xombrero/cookies.txt")),
            "a link removes all cookies of its domain",
            b.read(".xombrero/cookies.txt"))
    b.command(f"tabnew {t.url('/cookie-list', host='127.0.0.1')}")
    b.shows("Sent a=1", "the cookies of the other domain stay")


def test_session_key(t):
    """The key of one page does not permit the commands of another page."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    b.command("history")
    b.shows("History", "the history opens")
    b.run_script(KEY + "location='xxxt://8/'+key+'/1?external_editor=PWN'")
    t.check(stays(lambda: "PWN" not in b.read(".xombrero/runtime")),
            "the key of the history cannot change a setting",
            b.read(".xombrero/runtime"))
    b.open("about:runtime", "Runtime Settings")
    b.run_script(KEY + "location='xxxt://8/'+key+'/1?external_editor=GOOD'")
    t.check(wait_for(lambda: "GOOD" in b.read(".xombrero/runtime")),
            "the key of about:runtime can change a setting, "
            "also without the other settings", b.read(".xombrero/runtime"))
    b.open("about:search", "Choose a search engine")
    b.run_script(KEY + "location='xxxt://5/'+key+'/1/99999999'")
    b.open("/internal-frames", "Internal frames",
           "a number that is not in the list of search engines does no harm")
    b.open("/form", "Form end", "frames with an incomplete internal address "
           "do no harm", id="end")


def test_no_scripts(t):
    """An internal page never runs scripts of its content."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "scripts run in a web page")
    b.command("history")
    b.shows("History", "the history opens")
    b.run_script("document.body.insertAdjacentHTML('beforeend',"
                 "'<img src=x onerror=\"document.title=1111\">"
                 "<a id=q href=\"javascript:document.title=2222\">x</a>');"
                 "document.body.dataset.added=1;"
                 "document.getElementById('q').click()")
    b.keeps("History", "added markup in an internal page starts no script")
    b.is_value("document.body.dataset.added", "1",
               "the markup was added (control)")
    b.is_value("document.querySelector('table').offsetWidth>innerWidth*.95",
               "true", "the table has the full width")
    b.key("BackSpace")
    b.shows("Form", "scripts run in the web page after back")
    b.command("history")
    b.shows("History", "the history opens again")
    b.key("F5")
    b.keeps("History", "a reload shows the internal page again")
    b.open("/single", "Single",
           "scripts run in a web page after an internal page")


def test_certificate_pages(t):
    """The page about a changed certificate: its links and its text."""
    b = t.browser("warn_cert_changes=1\nssl_strict_certs=0\n",
                  t.url("/form", tls="markup"))
    b.shows("Form", "a page with a bad certificate loads")
    cache = ".xombrero/certs_cache/localhost"
    t.check(wait_for(lambda: b.read(cache)), "the browser keeps the "
            "certificate")
    b.command("cert show")
    b.shows("Certificate Chain", "cert show opens the certificate")
    is_escaped(b, "the page of the certificate")

    with open(t.certificate("signed"), encoding="utf-8") as file:
        b.write(cache, file.read())
    b.open("/plain", "Security Violation",
           "a changed certificate gives a warning", tls="markup")
    # the link to the kept certificate cannot work without the file
    os.unlink(b.path(cache))
    for attempt in ("first", "second"):
        b.run_script("document.title='wait';document.links[2].click()")
        b.shows("Security Violation",
                f"the warning comes back after the {attempt} failure")
    b.run_script("document.links[3].click()")
    b.shows("Certificate Chain", "the link shows the new certificate")
    is_escaped(b, "the page of the new certificate")


def test_opened_tab_style(t):
    """The user style belongs to one tab, also if a page opened the tab."""
    b = t.browser(url=t.url("/link", target="_blank", to="/plain"))
    white = ('getComputedStyle(document.body).backgroundColor=='
             '"rgb(255, 255, 255)"')

    def styled(on, message):
        t.check(wait_for(lambda: b.value(white) == ("true" if on else "false")),
                message, b.title())

    b.shows("Link", "the page loads")
    b.key("s")
    styled(True, "s gives the first tab the user style")
    b.click()
    b.shows("Plain", "a link opens a new tab")
    styled(False, "the new tab does not have the style of its opener")
    b.key("ctrl+Left")
    styled(True, "the first tab still has the style")
    b.key("s")
    styled(False, "s removes the style from the first tab")
    b.key("ctrl+Right")
    b.key("s")
    styled(True, "s gives the new tab the style")
    b.key("ctrl+Left")
    styled(False, "the first tab does not get the style of the new tab")
    b.key("ctrl+Right")
    styled(True, "the new tab still has the style")
    b.key("S")
    b.key("ctrl+Left")
    styled(True, "S gives all tabs the style")
    b.key("S")
    styled(False, "S removes the style from the first tab")
    b.key("ctrl+Right")
    styled(False, "S also removes it from the new tab")
    b.key("s")
    styled(True, "s gives the new tab the style again")
    b.command("tabclose")
    styled(False, "the first tab has no style after the new tab closed")
    b.key("s")
    styled(True, "s still works in the first tab")


def test_favicon(t):
    """The address entry shows the favicon of the page."""
    t.need_tool("import")

    def icon(red, message):
        def good():
            return ((255, 0, 0) in b.pixels(140, 60, 20, 30)) == red
        t.check(wait_for(good, 5) and stays(good, 0.5), message)

    b = t.browser("enable_favicon_entry=1\n", t.url("/red-icon"))
    b.shows("Icon", "the page loads")
    icon(True, "the entry shows the favicon")
    b.key("ctrl+r")
    t.check(wait_for(lambda: len(t.server.requests("/red-icon")) == 2),
            "the page loads again")
    b.shows("Icon", "the page is there after the reload")
    icon(True, "the favicon stays after a reload")
    count = len(t.server.requests("/slow"))
    b.command(f"open {t.url('/slow', seconds=300)}")
    t.check(wait_for(lambda: len(t.server.requests("/slow")) > count),
            "a slow page starts to load")
    icon(False, "the favicon is away while a page loads")
    b.command("stop")
    icon(True, "the favicon is there again after a stop")
    b.command(f"open http://localhost:{ClosedPort().port}/")
    t.check(wait_for(lambda: b.title() != "Icon"), "an error page opens")
    icon(False, "an error page does not show the favicon")
    b.open("/red-icon", "Icon again", id="again")
    icon(True, "the entry shows the favicon again")
    b.open("/single", "Single")
    icon(False, "a page without a favicon does not show the old one")
    b.open("about:stats", "Statistics")
    icon(False, "an internal page does not show the old one")


def test_popup_address(t):
    """An internal page in a popup window keeps its own address."""
    b = t.browser(url=t.url("/move-popup"))
    b.shows("Opener", "the page loads")
    b.click()
    b.shows("Form popup", "a click opens a window as a tab")
    b.command("stats")
    b.shows("Statistics", "an internal page opens in this tab")
    t.server.go.set()
    b.shows("Single moved", "the opener loads a web page in the tab")
    b.command("session save popup")
    saved = wait_for(lambda: b.read(".xombrero/sessions/popup"))
    t.check("/single" in saved and "about:" not in saved,
            "the tab has the address of the web page", saved)
