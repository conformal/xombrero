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

"""The permission for scripts: white list, toggle, and loads that fail."""

import time

from server import OTHER
from timing import wait_for

# Only localhost may run scripts.  other.test may not.
WHITELIST = "browser_mode=whitelist\njs_wl=localhost\n"


def test_whitelist(t):
    """The white list permits scripts for each site alone."""
    b = t.browser("browser_mode=whitelist\n", t.url("/script"))
    b.shows("Script without scripts", "a page loads")
    b.keeps("Script without scripts", "its scripts do not run")
    b.key("period", "1")
    b.shows("Form without scripts", "hints work without page scripts")
    b.command("js toggle")
    b.shows("Form", "js toggle permits the site and loads the page again")
    b.open("/script", "Script without scripts",
           "another site has no permission", host="127.0.0.1")
    b.keeps("Script without scripts", "its scripts really do not run")
    b.open("/script", "Script", "the permitted site still runs scripts")
    b.command("js toggle")
    b.shows("Script without scripts", "js toggle removes the permission")


def test_save(t):
    """js save keeps the permission in a file."""
    b = t.browser("enable_js_whitelist=1\nenable_scripts=0\n",
                  t.url("/form"))
    b.shows("Form without scripts", "a page loads without scripts")
    b.command("js save fqdn")
    b.shows("Form", "js save permits the site")
    t.check("js_wl" in b.read(".xombrero.conf") + b.read(".xombrero/runtime"),
            "the entry is in a file")
    b.stop()
    b.start(t.url("/script"))
    b.shows("Script", "the site has the permission after a new start")


def test_toggle_domain(t):
    """js toggle domain also removes the entry of the complete host name."""
    b = t.browser("enable_scripts=0\nenable_js_whitelist=1\n"
                  "js_wl=www.localhost\njs_wl=localhost\n", t.url("/form"))
    b.shows("Form", "the site is in the white list")
    b.command("js toggle domain")
    b.shows("Form without scripts", "js toggle domain removes the permission")
    b.open("/script", "Script without scripts", "the next page has none")
    b.keeps("Script without scripts", "the permission does not come back")
    b.command("js toggle domain")
    b.shows("Script", "js toggle domain gives the permission again")


def test_local_file(t):
    """The list has one entry for all local files, and only the user adds it.
    """
    def prepare(browser):
        browser.write("local.html", "<title>off</title><script>"
                      "document.title='on '+!!window.localStorage</script>")

    b = t.browser("browser_mode=whitelist\njs_wl=re:.*\ncookie_wl=re:.*\n",
                  t.url("/form"), prepare=prepare)
    b.shows("Form", "a regular expression permits a web page")
    local = f"file://{b.home}/local.html"
    b.open(local, "off", "it does not permit a local file")
    b.keeps("off", "the script of the file does not run")
    b.command("js toggle")
    b.shows("on false", "js toggle permits the scripts of the file")
    b.command("cookie toggle")
    b.key("F5")
    b.shows("on true", "cookie toggle permits its storage")
    for name in ("js", "cookie"):
        b.command(f"{name} toggle domain")
    b.key("F5")
    b.shows("off", "a second toggle removes the permission")
    b.command("https save")
    b.command("js save")
    b.shows("on false", "js save permits the scripts")
    b.command("quit")
    b.ended()
    saved = b.read(".xombrero.conf") + b.read(".xombrero/runtime")
    t.check("js_wl=file/\n" in saved, "the entry is in a file", saved)
    t.check("force_https" not in saved, "TLS is not possible for a file",
            saved)

    # a plain entry can also have the characters of a regular expression
    b.write(".xombrero/runtime", "")
    b.configure("browser_mode=whitelist\njs_wl=[a-z/]+\njs_wl=[^.]+\n")
    b.start(local)
    b.shows("off", "a plain entry for hosts does not permit the file")
    b.keeps("off", "its script really does not run")
    b.command("quit")
    b.ended()
    b.write(".xombrero/runtime", "js_wl=file/\n")

    # the entry of js save alone
    b.configure("browser_mode=whitelist\n")
    b.start(local)
    b.shows("on false", "the entry permits the file after a new start")
    b.open("/form", "Form without scripts", "it permits no web page")


def test_patterns(t):
    """A list entry can be a regular expression, or can have a port."""
    b = t.browser("enable_scripts=0\nenable_js_whitelist=1\n"
                  "js_wl=re:^[[:alnum:]]+\\.test$\n"
                  f"js_wl=localhost:{t.server.port}\n",
                  t.url("/form", host=OTHER))
    b.shows("Form", "a character class works in a regular expression")
    b.open("/script", "Script", "an entry with a port works")
    b.open("/script", "Script without scripts",
           "an address that is not in the list has no permission",
           host="127.0.0.1")

    b = t.browser("enable_scripts=0\nenable_js_whitelist=1\njs_wl=re:^([\n"
                  "cookie_wl=re:*(\nforce_https=re:[\n", t.url("/form"))
    b.shows("Startup Exception", "a bad pattern is reported")
    b.open("/form", "Form without scripts", "a bad pattern permits nothing")


def test_user_name(t):
    """A user name in the address is not the host."""
    b = t.browser(WHITELIST, t.url("/script"))
    b.shows("Script", "the listed site runs scripts")
    address = t.url("/form", host=OTHER).replace("//", "//localhost@")
    b.open(address, "Form without scripts",
           "localhost as a user name does not permit another host")
    b.keeps("Form without scripts", "its scripts really do not run")
    address = t.url("/form", host=OTHER).replace(
        "//", f"//localhost:{t.server.port}@")
    b.open(address, "Form without scripts",
           "localhost and a port as a login do not permit another host")


def test_setting(t):
    """enable_scripts changes the permission at run time."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "scripts run")
    b.command("set enable_scripts=0")
    b.open("/script", "Script without scripts",
           "enable_scripts=0 stops the scripts of the next page")
    b.keeps("Script without scripts", "the scripts really do not run")
    b.command("set enable_scripts=1")
    b.open("/script", "Script", "enable_scripts=1 permits them again")

    b = t.browser(WHITELIST, t.url("/form"))
    b.shows("Form", "the listed site runs scripts")
    b.command("set enable_scripts=1")
    b.open("/script", "Script without scripts",
           "enable_scripts=1 does not overrule the white list", host=OTHER)


def loads_without_page(t, host):
    """Return the loads that do not replace the shown page."""
    return {
        "an answer 204": t.url("/no-content", host=host),
        "a download": t.url("/file.bin", host=host),
        "an attachment": t.url("/attachment", host=host),
        "a file for a program": t.url("/document", host=host),
        "a slow answer": t.url("/slow", host=host, seconds=30),
    }


PROGRAM = "mime_type=application/x-doc,donothing\ndownload_mode=add\n"


def watch(t, browser, name, host, to, permitted):
    """Show a page while it loads another address.

    The page has a frame that loads again and again and that runs a script
    each time.  The permission must not change before the new page is shown.
    """
    ident = f"{len(t.server.log)}"
    title = f"Watch {ident}" + ("" if permitted else " without scripts")
    browser.open("/watch", title, f"{name}: the page loads", host=host,
                 id=ident, to=to)
    path = to.split("?")[0].rpartition("/")[2]
    begun = wait_for(lambda: [r for r in t.server.requests("/" + path)
                              if r.time > start_of(t, ident)])
    t.check(begun, f"{name}: the page starts the other load")
    # several frame loads after the answer, or during the slow answer
    since = time.time() + 0.5
    frames = wait_for(lambda: len(
        [r for r in t.server.requests("/watch-frame", id=ident)
         if r.time > since]) >= 4)
    t.check(frames, f"{name}: the frame still loads (control)")
    runs = [r for r in t.server.requests("/ran", id=ident)
            if not permitted or r.time > since]
    if permitted:
        t.check(len(runs) >= 2, f"{name}: the scripts of the page still run",
                f"{len(runs)} runs")
    else:
        t.check(not runs, f"{name}: no script of the page runs",
                f"{len(runs)} runs")


def start_of(t, ident):
    return t.server.requests("/watch", id=ident)[0].time


def test_blocked_page_keeps_state(t):
    """A blocked page gets no permission from a load of a listed site."""
    b = t.browser(WHITELIST + PROGRAM, t.url("/form"))
    b.shows("Form", "the listed site runs scripts")
    for name, to in loads_without_page(t, "localhost").items():
        watch(t, b, name, OTHER, to, permitted=False)
    watch(t, b, "a slow redirect to a blocked site", OTHER,
          t.url("/redirect", to=t.url("/slow", host=OTHER, seconds=30)),
          permitted=False)
    slow = t.url("/slow", host=OTHER, seconds=30)
    watch(t, b, "an address with a user name", OTHER,
          slow.replace("//", f"//localhost:{t.server.port}@"),
          permitted=False)


def test_permitted_page_keeps_state(t):
    """A permitted page keeps its permission while a blocked site loads."""
    b = t.browser(WHITELIST + PROGRAM, t.url("/form"))
    b.shows("Form", "the listed site runs scripts")
    for name, to in loads_without_page(t, OTHER).items():
        watch(t, b, name, "localhost", to, permitted=True)


def quiet_frames(t, ident):
    """Wait for some loads of the frame and return the script runs."""
    count = len(t.server.requests("/watch-frame", id=ident))
    wait_for(lambda: len(t.server.requests("/watch-frame", id=ident))
             >= count + 4)
    return t.server.requests("/ran", id=ident)


def test_stopped_load(t):
    """The stop command does not change the permission of the page."""
    b = t.browser(WHITELIST, t.url("/form"))
    b.shows("Form", "the listed site runs scripts")
    b.open("/watch", "Watch blocked without scripts", id="blocked", host=OTHER)
    b.command(f"open {t.url('/slow', seconds=30, id='a')}")
    t.check(wait_for(lambda: t.server.requests("/slow", id="a")),
            "a listed site starts to load")
    t.check(not quiet_frames(t, "blocked"),
            "the blocked page runs no script while the listed site loads")
    b.command("stop")
    b.shows("Watch blocked without scripts", "stop keeps the page")
    b.key("F5")
    b.shows("Watch blocked without scripts", "the page loads again")
    t.check(not quiet_frames(t, "blocked"),
            "the blocked page runs no script after the stop")

    b.open("/watch", "Watch listed", id="listed")
    b.command(f"open {t.url('/slow', host=OTHER, seconds=30, id='b')}")
    t.check(wait_for(lambda: t.server.requests("/slow", id="b")),
            "a blocked site starts to load")
    b.command("stop")
    b.key("F5")
    b.shows("Watch listed", "the listed page runs scripts after the stop")
    before = len(t.server.requests("/ran", id="listed"))
    t.check(len(quiet_frames(t, "listed")) > before,
            "the scripts in the frame run after the stop")


def test_slow_body(t):
    """The permission changes when the new page is shown."""
    b = t.browser(WHITELIST, t.url("/form"))
    b.shows("Form", "the listed site runs scripts")
    b.open("/watch", "Watch body without scripts", id="body", host=OTHER)
    b.command(f"open {t.url('/slow-body', seconds=2)}")
    b.shows("Slow body", "the page of the listed site loads")
    t.check(not t.server.requests("/ran", id="body"),
            "the blocked page ran no script before")
    b.open("/watch", "Watch slow without scripts", id="slow", host=OTHER)
    b.command(f"open {t.url('/slow', seconds=2)}")
    b.shows("Slow", "the next page of the listed site runs its scripts")
    t.check(not t.server.requests("/ran", id="slow"),
            "the blocked page ran no script before")


def test_history_and_tabs(t):
    """Back, forward, internal pages and new tabs use the correct state."""
    b = t.browser(WHITELIST, t.url("/form"))
    b.shows("Form", "the listed site runs scripts")
    b.open("/watch", "Watch a without scripts", id="a", host=OTHER)
    b.open("/watch", "Watch b", id="b")
    b.key("BackSpace")
    b.shows("Watch a without scripts", "back shows the blocked page")
    t.check(not quiet_frames(t, "a"), "the blocked page runs no script")
    before = len(t.server.requests("/ran", id="b"))
    b.key("shift+BackSpace")
    b.shows("Watch b", "forward shows the permitted page")
    t.check(len(quiet_frames(t, "b")) > before, "its scripts run")

    b.command("stats")
    b.shows("Statistics", "an internal page opens")
    b.open("/script", "Script without scripts",
           "a blocked page after an internal page has no permission",
           host=OTHER)
    b.keeps("Script without scripts", "its scripts really do not run")
    b.command("stats")
    b.shows("Statistics", "an internal page opens")
    b.open("/script", "Script",
           "a permitted page after an internal page runs scripts")

    b.open("/link", "Link without scripts", "a blocked page has a link",
           host=OTHER, target="_blank", to=t.url("/script", id="tab"))
    b.click()
    b.shows("Script tab", "the link opens a permitted page in a new tab")
    b.command("tabclose")
    b.shows("Link without scripts", "the first tab is shown")
    b.open("/link", "Link", "a permitted page has a link", target="_blank",
           to=t.url("/script", host=OTHER, id="tab"))
    b.click()
    b.shows("Script tab without scripts",
            "the link opens a blocked page in a new tab")
    b.keeps("Script tab without scripts", "its scripts really do not run")
    b.command(f"tabnew {t.url('/form', host=OTHER, id='new')}")
    b.shows("Form new without scripts", "tabnew opens a blocked page")
    b.command(f"tabnew {t.url('/form', id='new')}")
    b.shows("Form new", "tabnew opens a permitted page")


def test_popup(t):
    """A window without an address belongs to the page that opened it."""
    b = t.browser(WHITELIST, t.url("/write-popup"))
    b.shows("Opener", "a permitted page loads")
    b.click()
    b.shows("Written script", "the scripts of its window run")
