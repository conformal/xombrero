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

"""The proxy.  A mistake must never cause a request without the proxy."""

from server import ADDRESS, OTHER, ClosedPort, SocksProxy
from timing import stays


def direct(t, ident):
    """Return the requests that did not use the proxy."""
    return [request for request in t.server.requests("/headers", id=ident)
            if not request.proxied]


def no_request(t, ident):
    return stays(lambda: not t.server.requests("/headers", id=ident), t.quiet)


def test_bad_setting(t):
    """The browser does not start with a proxy setting that is not valid."""
    port = ClosedPort().port
    for i, setting in enumerate((
            f"socks5h://{ADDRESS}:{port}", f"sokcs5://{ADDRESS}:{port}",
            f"{ADDRESS}:{port}", f"http:{ADDRESS}:{port}", "http://")):
        b = t.browser(f"http_proxy={setting}\n",
                      t.url("/headers", host=OTHER, id=str(i)))
        t.check(b.ended() and b.process.poll() != 0
                and "proxy" in b.read("output"),
                f"http_proxy={setting} ends the browser with an error",
                b.read("output")[-300:])
        t.check(no_request(t, str(i)),
                f"http_proxy={setting} causes no request without the proxy",
                t.server.log[-1:])


def test_environment(t):
    """The variable http_proxy is a setting too."""
    port = ClosedPort().port
    b = t.browser("", t.url("/headers", host=OTHER, id="bad"),
                  env={"http_proxy": f"socks5h://{ADDRESS}:{port}"})
    t.check(b.ended(), "a bad variable ends the browser")
    t.check(no_request(t, "bad"),
            "a bad variable causes no request without the proxy")
    b = t.browser(f"http_proxy=http://localhost:{t.server.port}\n",
                  t.url("/headers", host=OTHER, id="empty"),
                  env={"http_proxy": ""})
    b.shows("Headers empty", "a page loads with an empty variable")
    t.check(not direct(t, "empty"),
            "an empty variable does not replace the setting")


def test_run_time(t):
    """Change the proxy while the browser runs."""
    b = t.browser(f"http_proxy=http://localhost:{t.server.port}\n",
                  t.url("/headers", host=OTHER, id="start"))
    b.shows("Headers start", "a page loads")
    t.check(not direct(t, "start"), "the page comes from the proxy")
    b.command(f"set http_proxy=sokcs5://{ADDRESS}:1")
    b.open("/headers", "Headers bad", id="bad", host=OTHER)
    t.check(not direct(t, "bad"), "a bad value keeps the proxy")
    b.key("F2")
    b.open("/headers", "Headers off", id="off", host=OTHER)
    t.check(direct(t, "off"), "F2 turns the proxy off")
    b.key("F2")
    b.open("/headers", "Headers on", id="on", host=OTHER)
    t.check(not direct(t, "on"), "F2 turns the proxy on again")
    b.command("set http_proxy=")
    b.open("/headers", "Headers clear", id="clear", host=OTHER)
    t.check(direct(t, "clear"), "an empty value removes the proxy")


def test_socks(t):
    """Each SOCKS type has its rule for the search of the host address."""
    for name, wanted in (("socks5", ("5", OTHER)), ("socks", ("5", OTHER)),
                         ("socks4a", ("4a", OTHER)),
                         ("socks4", ("4", ADDRESS))):
        proxy = SocksProxy()
        b = t.browser(f"http_proxy={name}://{ADDRESS}:{proxy.port}\n",
                      t.url("/headers", host=OTHER, id=name))
        b.shows(f"Headers {name}", f"a page loads with {name}")
        t.check(proxy.log and set(proxy.log) == {wanted},
                f"{name} connects with version {wanted[0]} to {wanted[1]}",
                proxy.log)


def test_dead_proxy(t):
    """A proxy that does not answer is not ignored."""
    for name in ("socks5", "http"):
        b = t.browser(f"http_proxy={name}://{ADDRESS}:{ClosedPort().port}\n",
                      t.url("/headers", host=OTHER, id=name))
        t.check(no_request(t, name),
                f"a dead {name} proxy causes no request without the proxy")
        b.key("F2")
        b.open("/headers", "Headers direct", "a page loads without the proxy",
               id="direct", host=OTHER)
        t.check(not t.server.requests("/headers", id=name),
                f"the page for the dead {name} proxy never loads")


def test_tls_proxy(t):
    """The connection to the proxy can use TLS."""
    port = t.server.tls_port("signed")
    b = t.browser(f"http_proxy=https://localhost:{port}\n",
                  t.url("/headers", host=OTHER, id="tls"))
    b.shows("Headers tls", "a page loads with a proxy with TLS")
    t.check([r for r in t.server.log if r.proxied and r.port == port],
            "the request goes to the proxy with TLS", t.server.log)
