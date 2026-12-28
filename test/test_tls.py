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

"""Certificates, the colour of the address entry, and transport security."""

import collections

from server import OTHER
from timing import stays, wait_for

GREEN = (153, 255, 102)     # a certificate that the browser trusts
YELLOW = (255, 255, 102)    # a certificate that the browser does not trust
BLUE = (173, 216, 230)      # a certificate that the user saved
RED = (204, 0, 0)           # a certificate that is not the saved one


def has_color(browser, color):
    """Wait until the address entry has the colour."""
    def found():
        count = collections.Counter(browser.pixels(height=120))
        return count[color] > 2000
    return wait_for(found)


def test_strict(t):
    """By default a bad certificate stops the load."""
    b = t.browser(url=t.url("/form", tls="self"))
    t.check(stays(lambda: b.title() != "Form", t.quiet),
            "a certificate without trust stops the load", b.title())
    b.open("/form", "Form plain", "a page without TLS loads", id="plain")
    t.check(not [r for r in t.server.log if r.tls],
            "the server gets no request with TLS", t.server.log)


def test_lenient(t):
    """ssl_strict_certs=0 shows the page with a warning colour."""
    b = t.browser("ssl_strict_certs=0\n", t.url("/form", tls="self"))
    b.shows("Form", "the page loads with a bad certificate")
    t.check(has_color(b, YELLOW), "the address entry is yellow")
    b.key("ctrl+s")
    b.shows("Source", "the source of the page is shown")
    t.check(has_color(b, YELLOW), "the source view keeps the colour")
    b.key("ctrl+s")
    b.shows("Form", "the page is shown again")
    b.command("cert show")
    b.shows("Certificate Chain", "cert show opens the certificate")
    b.open("/plain", "Plain", tls="self")
    b.command("cert save")
    t.check(wait_for(lambda: b.files(".xombrero/certs")),
            "cert save writes a file")
    b.open("/form", "Form saved", id="saved", tls="self")
    t.check(has_color(b, BLUE), "a saved certificate gives a blue entry")
    with open(t.certificate("signed"), encoding="utf-8") as file:
        b.write(".xombrero/certs/localhost", file.read())
    b.open("/form", "Form changed", id="changed", tls="self")
    t.check(has_color(b, RED), "a different certificate gives a red entry")
    b.open("/form", "Form plain", id="plain")
    t.check(wait_for(lambda: collections.Counter(
        b.pixels(height=120))[RED] < 2000), "a page without TLS is not red")
    b.open("/plain", "Plain", tls="self")
    b.command("cert save")
    b.open("/form", "Form again", id="again", tls="self")
    t.check(has_color(b, BLUE), "cert save accepts the new certificate")


def refused(t, browser, ident):
    """Return True if a page does not appear after its request.

    With ssl_ca_file, the browser checks the certificate when the data
    arrives, so the request shows that the load took place.
    """
    return wait_for(lambda: t.server.requests("/form", id=ident)) and \
        stays(lambda: browser.title() != f"Form {ident}")


def test_authority(t):
    """ssl_ca_file replaces the certificates of the system."""
    page = t.url("/form", tls="signed")
    b = t.browser(f"ssl_ca_file={t.certificate('ca')}\n", page,
                  env={"XT_TEST_CA": t.certificate("self")})
    b.shows("Form", "the browser trusts an authority in ssl_ca_file")
    t.check(has_color(b, GREEN), "the address entry is green")
    b.command(f"open {t.url('/form', id='self', tls='self')}")
    t.check(refused(t, b, "self"), "another certificate stops the load",
            b.title())

    b = t.browser("", page)
    if b.shows("Form", "the browser trusts an authority of the system"):
        b = t.browser(f"ssl_ca_file={t.certificate('self')}\n",
                      t.url("/form", id="system", tls="signed"))
        t.check(refused(t, b, "system"),
                "with ssl_ca_file the system certificates have no effect",
                b.title())


def test_authority_login(t):
    """A page that ssl_ca_file refuses keeps the login of its address."""
    b = t.browser(f"ssl_ca_file={t.certificate('self')}\n", t.url("/form"),
                  env={"XT_TEST_CA": t.certificate("ca")})
    b.shows("Form", "a page loads")
    address = t.url("/login", host="me:pa55word@localhost", tls="signed",
                    late=1)
    b.command(f"open {address}")
    t.check(wait_for(lambda: t.server.requests("/login"))
            and wait_for(lambda: b.title() == "xombrero"),
            "the certificate stops the load", b.title())
    t.check(stays(lambda: b.title() == "xombrero"), "the error page stays",
            b.title())
    b.key("Escape", "F5")
    t.check(wait_for(lambda: [
        request for request in t.server.requests("/login")
        if request.headers.get("Authorization")]),
            "a reload of the error page sends the login")


def test_parts(t):
    """ssl_ca_file is also used for the parts of a page."""
    b = t.browser(f"ssl_ca_file={t.certificate('ca')}\n", t.url(
        "/image-of", tls="signed",
        to=t.url("/image", host=OTHER, tls="signed")),
        env={"XT_TEST_CA": t.certificate("self")})
    t.check(wait_for(lambda: b.title() in ("Image ok", "Image bad")),
            "a page with an image of another host loads", b.title())
    b.key("Escape", "F5")
    b.shows("Image ok", "after a reload the image is there")


def test_home_folder(t):
    """The character ~ is the home folder in ssl_ca_file and in script."""
    def copy(browser):
        with open(t.certificate("self"), encoding="utf-8") as file:
            browser.write("self.crt", file.read())
        browser.write("title.js", "document.title='Script'")

    page = t.url("/form", tls="self")
    b = t.browser("ssl_ca_file=~/self.crt\n", page, prepare=copy)
    b.shows("Form", "the configuration file can use ~")
    b = t.browser(url=t.url("/plain"), prepare=copy)
    b.shows("Plain", "a page loads")
    b.command("script ~/title.js")
    b.shows("Script", "the command script can use ~")
    b.command("set ssl_ca_file=~/self.crt")
    b.open(page, "Form", "the command set can use ~")


def test_changed_certificate(t):
    """warn_cert_changes compares the certificate with the one before."""
    b = t.browser("ssl_strict_certs=0\nwarn_cert_changes=1\n",
                  t.url("/form", tls="self"))
    b.shows("Form", "a page loads")
    cache = ".xombrero/certs_cache/localhost"
    t.check(wait_for(lambda: b.read(cache)),
            "the browser keeps the certificate")
    b.open("/plain", "Plain", "the same certificate gives no warning",
           tls="self")
    with open(t.certificate("signed"), encoding="utf-8") as file:
        b.write(cache, file.read())
    b.open("/form", "Security Violation",
           "a changed certificate gives a warning", id="two", tls="self")

    b = t.browser("ssl_strict_certs=0\nwarn_cert_changes=1\n",
                  t.url("/form", tls="large"))
    b.shows("Form", "a page with a certificate of more than 64 KB loads")
    b.open("/plain", "Plain", "the browser compares a large certificate",
           tls="large")
    b.command("cert save")
    t.check(wait_for(lambda: b.files(".xombrero/certs")),
            "cert save writes a large certificate")
    b.open("/form", "Form saved", id="saved", tls="large")
    t.check(has_color(b, BLUE), "a large saved certificate gives a blue entry")


def test_priority_string(t):
    """gnutls_priority_string selects the versions of TLS."""
    for setting, version in (("", "TLSv1.3"),
                             ("gnutls_priority_string="
                              "NORMAL:-VERS-TLS1.3\n", "TLSv1.2")):
        b = t.browser("ssl_strict_certs=0\n" + setting,
                      t.url("/form", tls="self", id=version))
        b.shows(f"Form {version}", "a page loads")
        used = [r.tls for r in t.server.requests("/form", id=version)]
        t.check(used == [version],
                f"{setting.strip() or 'the default'} gives {version}", used)
    t.check("gnutls.conf" not in b.files(".xombrero"),
            "the browser writes no file gnutls.conf")

    b = t.browser("gnutls_priority_string=NONSENSE\n", t.url("/form"))
    b.shows("Startup Exception", "a bad priority string is reported")


def test_strict_transport(t):
    """The browser obeys the header Strict-Transport-Security."""
    authority = f"ssl_ca_file={t.certificate('ca')}\n"
    b = t.browser(authority, t.url("/hsts", tls="signed"))
    b.shows("Transport", "a site asks for TLS only")
    b.command(f"open {t.url('/headers', id='on')}")
    t.check(stays(lambda: not t.server.requests("/headers", id="on")),
            "the next request to this site is not without TLS")
    b = t.browser(authority + "enable_strict_transport=0\n",
                  t.url("/hsts", tls="signed"))
    b.shows("Transport", "a site asks for TLS only")
    b.open("/headers", "Headers off",
           "enable_strict_transport=0 ignores the request", id="off")


def test_insecure_parts(t):
    """A page with TLS loads no part without TLS."""
    plain = t.url(host=OTHER)
    page = t.url("/insecure-parts", tls="self", **{"from": plain})

    def loaded():
        return t.server.requests("/image", id="insecure") + \
            t.server.requests("/insecure.js")

    b = t.browser("ssl_strict_certs=0\n", page)
    b.shows("Parts", "the script without TLS does not run")
    t.check(not loaded(), "by default the browser does not load the parts",
            loaded())

    on = "allow_insecure_scripts=1 permits a script without TLS"
    if t.webkit >= (2, 54):
        t.skip(on, "WebKitGTK 2.54 removed this control")
        return
    b = t.browser("ssl_strict_certs=0\nallow_insecure_scripts=1\n"
                  "allow_insecure_content=1\n", page)
    b.shows("Parts insecure", on)
    t.check(t.server.requests("/image", id="insecure"),
            "allow_insecure_content=1 permits an image without TLS")
