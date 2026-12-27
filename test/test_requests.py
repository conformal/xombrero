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

"""What the browser tells a server: referer, identity, DNT; and force_https."""

from server import OTHER
from timing import stays, wait_for


def follow(t, browser, ident):
    """Follow a link to another site and return the headers of the request."""
    browser.open("/link", f"Link {ident}", id=ident,
                 to=t.url("/headers", host=OTHER, id=ident))
    return go(t, browser, ident)


def go(t, browser, ident):
    """Follow the link on the shown page."""
    before = len(t.server.requests("/headers", id=ident))
    browser.key("period")
    found = wait_for(
        lambda: t.server.requests("/headers", id=ident)[before:])
    t.check(found, f"the link {ident} loads")
    return found[-1].headers if found else {}


def test_run_time_settings(t):
    """referer and do_not_track change open tabs, without a new start."""
    link = t.url("/headers", host=OTHER, id="tab")
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    headers = follow(t, b, "default")
    t.check("Referer" in headers and "DNT" not in headers,
            "by default there is a referer and no DNT", headers)

    b.open("/link", "Link one", id="one", to=link)
    b.command(f"tabnew {t.url('/link', id='two', to=link)}")
    b.shows("Link two", "a second tab opens")
    b.command("set referer=never")
    b.command("set do_not_track=1")
    for name in ("the shown tab", "the other tab"):
        headers = go(t, b, "tab")
        t.check("Referer" not in headers,
                f"referer=never removes the referer in {name}", headers)
        t.check(headers.get("DNT") == "1",
                f"do_not_track=1 sends DNT in {name}", headers)
        b.shows("Headers tab", f"the link opens its page in {name}")
        b.command("tabprevious")

    b.command("set referer=http://custom.test/")
    b.command("set do_not_track=0")
    headers = follow(t, b, "custom")
    t.check(headers.get("Referer") == "http://custom.test/",
            "referer can be a fixed address", headers)
    t.check("DNT" not in headers, "do_not_track=0 sends no DNT", headers)


def test_start_settings(t):
    """The settings of the configuration file change the first request."""
    b = t.browser("referer=never\nuser_agent=TestAgent\ndo_not_track=1\n",
                  t.url("/headers", id="first"))
    b.shows("Headers first", "a page loads")
    headers = t.server.requests("/headers", id="first")[0].headers
    t.check(headers.get("User-Agent") == "TestAgent",
            "user_agent sets the name of the browser", headers)
    t.check(headers.get("DNT") == "1", "do_not_track=1 sends DNT", headers)
    headers = follow(t, b, "link")
    t.check("Referer" not in headers, "referer=never sends no referer",
            headers)


def test_identity(t):
    """anonymize_headers takes the identity from the lists."""
    names = ("AgentOne", "AgentTwo")
    b = t.browser("anonymize_headers=1\nhttp_accept=text/html;q=0.1\n"
                  + "".join(f"user_agent={name}\n" for name in names),
                  t.url("/headers", id="a"))
    b.shows("Headers a", "a page loads")
    b.open("/headers", "Headers b", id="b")
    agents = [t.server.requests("/headers", id=ident)[0]
              .headers["User-Agent"] for ident in "ab"]
    t.check("Version/60" not in agents[0], "the default identity is not used",
            agents)
    t.check(agents[0] == agents[1],
            "a site gets the same identity for each page", agents)


def test_force_https(t):
    """force_https never loads a listed site without TLS."""
    b = t.browser("force_https=localhost\n",
                  t.url("/form", host=OTHER))
    b.shows("Form", "a site that is not in the list loads")
    b.command(f"open {t.url('/headers', id='listed')}")
    t.check(stays(lambda: not t.server.requests("/headers", id="listed")),
            "a listed site gets no request without TLS")
    b.open("/form", "Form end", "the other site still loads", id="end",
           host=OTHER)


def test_force_https_toggle(t):
    """https toggle has an effect in tabs that are already open."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    b.command(f"tabnew {t.url('/form', host=OTHER, id='tab')}")
    b.shows("Form tab", "a second tab shows another site")
    b.command("tabprevious")
    b.shows("Form", "the first tab is shown")
    b.command("https toggle fqdn")
    b.command("tabnext")
    b.shows("Form tab", "the second tab is shown")
    b.command(f"open {t.url('/headers', id='listed')}")
    t.check(stays(lambda: not t.server.requests("/headers", id="listed")),
            "the second tab sends no request without TLS to the listed site")
    b.open("/headers", "Headers end", "the other site still loads",
           host=OTHER, id="end")
