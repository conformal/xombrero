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

"""The hosts that can supply scripts: enable_js_host_whitelist."""

from server import OTHER
from timing import stays, wait_for

ON = "enable_js_host_whitelist=1\n"
WWW = "www.example.com"
CDN = "cdn.example.com"
GOOD = "good.test"

# The ways to run a script of another host (the page /script-ways).
WAYS = ("frame-inline", "frame-source", "import", "module", "redirect",
        "source", "srcdoc", "written")

def start(t, config, url):
    """Start a browser with the test server as its proxy.

    With a proxy, a test can use real names: the domain of a host depends on
    the list of the public suffixes.
    """
    return t.browser(
        f"http_proxy=http://localhost:{t.server.port}\n{config}", url)


def ran(t, ident):
    """Return the sorted names of the scripts that ran."""
    return sorted({request.query["name"]
                   for request in t.server.requests("/ran", id=ident)})


def ways(t, browser, ident, other, wanted, message, **options):
    """Open a page that uses another host, and check what runs."""
    browser.open("/script-ways", f"Ways {ident}", id=ident, of=other,
                 **{"host": WWW, **options})
    check_ran(t, ident, wanted, message)


def check_ran(t, ident, wanted, message):
    """Check the scripts that ran.

    The browser must not request the file /ran.js of a blocked script.
    """
    if wanted:
        t.check(wait_for(lambda: ran(t, ident) == sorted(wanted)), message,
                ran(t, ident))
        return
    t.check(stays(lambda: not ran(t, ident) and
                  not t.server.requests("/ran.js", id=ident)),
            f"{message}, and there is no request for them",
            t.server.requests(id=ident))


def test_default(t):
    """Without the setting, js_host_wl has no effect on the hosts."""
    b = start(t, f"js_host_wl={GOOD}\n", t.url("/form"))
    b.shows("Form", "a page loads")
    ways(t, b, "off", OTHER, WAYS, "the scripts of all hosts run")


def test_ways(t):
    """A blocked host has no way to run a script, a permitted one has all."""
    b = start(t, f"{ON}js_host_wl={GOOD}\nssl_strict_certs=0\n",
              t.url("/form"))
    b.shows("Form", "a page runs its own scripts")
    ways(t, b, "bad", OTHER, (), "a blocked host runs no script")
    ways(t, b, "good", GOOD, WAYS, "a permitted host runs its scripts")
    ways(t, b, "same", CDN, WAYS, "the same domain does too")
    ways(t, b, "tls", GOOD, WAYS, "it is the same with TLS", tls="self")
    ways(t, b, "tls-bad", OTHER, (), "also for a blocked host", tls="self")
    ways(t, b, "local", "127.0.0.1", WAYS, "an address permits itself",
         host="127.0.0.1")
    b.key("BackSpace")
    b.shows("Ways tls-bad", "back shows the page before")
    b.command("tabnew "
              + t.url("/script-ways", host=OTHER, id="tab", of=OTHER))
    b.shows("Ways tab", "a page of the other host loads in a new tab")
    check_ran(t, "tab", WAYS, "there it runs its own scripts")
    b.command("tabclose")
    ways(t, b, "again", OTHER, (), "the first tab still blocks the host")


def test_names(t):
    """Only the exact name of a host permits it."""
    good = ("WWW.Example.COM", "cdn.example.com", "good.test", "a.wide.test",
            "wide.test")
    bad = ("other.test", "xexample.com", "www.example.com.other.test",
           "sub.good.test", "xgood.test", "good.test.other.test",
           "xwide.test", "wide.test.other.test", "127.0.0.1", "js.test")
    b = start(t, f"{ON}js_host_wl=good.test\n"
                  "js_host_wl=.wide.test\njs_wl=js.test\n",
                  t.url("/script-names", host=WWW, id="n",
                        of=",".join(good + bad)))
    b.shows("Names n", "a page uses scripts of many hosts")
    check_ran(t, "n", good, "only the permitted hosts run")
    t.check({request.query["name"]
             for request in t.server.requests("/ran.js", id="n")} == set(good),
            "there is no request to another host")


def test_domain(t):
    """The public suffixes tell which hosts have the same domain."""
    b = start(t, ON, t.url("/form"))
    b.shows("Form", "a page loads")
    for host, same, other in (
            ("www.site.co.uk", "cdn.site.co.uk", "other.co.uk"),
            ("a.github.io", "x.a.github.io", "b.github.io"),
            ("github.io", "github.io", "b.github.io"),
            ("www.site.com.", "www.site.com.", "cdn.site.com."),
            ("www.site.test", "www.site.test", "cdn.site.test"),
            ("10.1.2.3", "10.1.2.3", "10.1.2.4"),
            ("intranet", "intranet", "x.intranet")):
        b.open("/script-names", f"Names {host}", host=host, id=host,
               of=f"{same},{other}")
        check_ran(t, host, [same], f"{host} runs {same}, not {other}")


def test_bad_entries(t):
    """An entry must be a name."""
    for entry in ("re:.*", "a;script-src *", "*", "other.test:80", "::1"):
        b = start(t, f"{ON}js_host_wl={entry}\n", t.url("/form"))
        b.shows("Startup Exception", f"the entry {entry} is reported")
        ways(t, b, entry, OTHER, (), "it permits nothing")


def test_whitelist_mode(t):
    """A page that has no permission for scripts gets none from the hosts."""
    b = start(t, f"browser_mode=whitelist\n{ON}js_host_wl={GOOD}\n",
                  t.url("/script-names", host=WWW, id="off", of=GOOD))
    b.shows("Names off without scripts", "the page runs no script")
    b.command("js toggle domain")
    b.shows("Names off", "js toggle permits the page")
    check_ran(t, "off", [GOOD], "it uses the permitted host")
    ways(t, b, "bad", OTHER, (), "it does not use a blocked host")
    b.open("/script-names", "Names cdn without scripts",
           "js_host_wl does not permit scripts on the pages of the host",
           host=GOOD, id="cdn", of=GOOD)


def test_run_time(t):
    """The setting changes the next page in each tab."""
    b = start(t, "", t.url("/form"))
    b.shows("Form", "a page loads")
    b.command(f"tabnew {t.url('/form', id='tab')}")
    b.shows("Form tab", "a second tab opens")
    b.command("set enable_js_host_whitelist=1")
    ways(t, b, "on", OTHER, (), "the setting has an effect in this tab")
    b.command("tabprevious")
    b.shows("Form", "the first tab is shown")
    ways(t, b, "first", OTHER, (), "and in the other tab")
    b.command(f"tabnew {t.url('/script-ways', host=WWW, id='new', of=OTHER)}")
    b.shows("Ways new", "a new tab opens")
    check_ran(t, "new", (), "and in a new tab")
    b.command("set enable_js_host_whitelist=2")
    ways(t, b, "bad", OTHER, (), "a bad value does not change it")
    b.command("set enable_js_host_whitelist=0")
    ways(t, b, "off", OTHER, WAYS, "0 permits all hosts again")


def test_popup(t):
    """The window that a page opens and writes has the same hosts."""
    b = start(t, ON, t.url("/script-popup", host=WWW, id="w", of=OTHER))
    b.shows("Opener w", "a page loads")
    b.click()
    b.shows("Written", "its window opens and runs a script of the page")
    check_ran(t, "w", ["inline"], "a blocked host runs no script in it")
    t.check(not t.server.requests("/ran.js", id="w"),
            "there is no request for it")


def test_popup_site(t):
    """A window for another site has the hosts of that site."""
    b = start(t, ON, t.url("/form"))
    b.shows("Form", "a page loads")
    for how in ("open", "link", "noopener", "later"):
        # the window uses scripts of its own site and of the opener
        to = t.url("/script-names", host=OTHER, id=how, of=f"{OTHER},{WWW}")
        b.open("/open-window", f"Opener {how}", host=WWW, id=how, how=how,
               to=to)
        b.click()
        b.shows(f"Names {how}", f"{how}: the window opens")
        check_ran(t, how, [OTHER], f"{how}: it runs the scripts of its site")
        t.check(len(t.server.requests("/ran.js", id=how)) == 1,
                f"{how}: there is no request to the site of the opener")
        ways(t, b, how + "2", WWW, WAYS, f"{how}: the next page in the tab "
             "has its own hosts")
        b.command("tabclose")
        b.shows(f"Opener {how}", "the tab of the opener is shown")
