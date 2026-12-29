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

"""The browser rejects cookies.  test/mcp.c tests more types of windows."""

from server import Reply, document, page
from timing import wait_for

ANSWER = """onclick="show('Consent '+(event.isTrusted?'user':'%s'))" """
WINDOW = f"""<div id=onetrust-banner-sdk class=wall
    style='position:fixed;inset:20%;background:white'>
    We and our partners use cookies.
    <button {ANSWER % 'yes'}>Accept all</button>
    <button {ANSWER % 'no'} id=onetrust-reject-all-handler>Reject all</button>
    </div>"""


@page("/consent")
def consent_page(request):
    """A window about cookies; the title tells the answer."""
    return document(request, "Consent", WINDOW)


@page("/consent-locked")
def locked_page(request):
    """The same in a page that does not scroll before the answer."""
    return document(request, "Consent", "<style>body{overflow:hidden}</style>"
                    + WINDOW)


@page("/consent-asked")
def asked_page(request):
    """The window opens after a click of the user."""
    return document(request, "Consent", "<div id=d style='height:90vh'>open"
                    f"</div><template id=c>{WINDOW}</template>",
                    "d.onclick=()=>{d.innerHTML=c.innerHTML;show('Asked')}")


@page("/consent-list")
def hide_list(request):
    return Reply("[Adblock Plus 2.0]\n##.wall\n")


def test_setting(t):
    """The browser rejects by default, and a command switches this off."""
    b = t.browser(url=t.url("/consent"))
    b.shows("Consent no", "the browser rejects the cookies")
    b.is_value("navigator.globalPrivacyControl", "true",
               "a script can read the wish of the user")
    b.is_value("/native code/.test(Object.getOwnPropertyDescriptor(Navigator."
               "prototype,'globalPrivacyControl').get)", "true",
               "the property does not show its source")
    b.open("/consent-asked", "Consent")
    b.click()
    b.shows("Asked", "a click opens the window")
    b.keeps("Asked", "a window that the user opens stays")

    headers = t.server.requests("/consent-asked")[0].headers
    t.check(headers.get("Sec-GPC") == "1", "the header Sec-GPC is there",
            headers)
    b.command("set reject_cookie_banners=0")
    b.open("/consent", "Consent off", "a page opens", id="off")
    b.keeps("Consent off", "the command switches the answer off")
    # a new WebKit also has this property, with the value false
    b.is_value("!navigator.globalPrivacyControl", "true",
               "the script then finds no wish")
    headers = t.server.requests("/consent", id="off")[0].headers
    t.check("Sec-GPC" not in headers, "there is no header Sec-GPC", headers)


def test_hidden(t):
    """A filter list hides the window before the browser sees it."""
    b = t.browser(f"enable_adblock=1\nssl_ca_file={t.certificate('ca')}\n"
                  f"adblock_url={t.url('/consent-list', tls='signed')}\n",
                  t.url("/form"))
    b.shows("Form", "a page loads")
    t.check(wait_for(lambda: "source" in b.files(".xombrero/adblock")),
            "the browser gets the list", b.read("output"))
    b.open("/consent-locked", "Consent no",
           "a page that does not scroll gets its answer")
    b.open("/consent", "Consent")
    b.keeps("Consent", "a hidden window stays without an answer")
