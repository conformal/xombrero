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

"""The ad blocker.  Each list comes from the test server."""

import os
import time

from server import BUTTON, OTHER, Reply, document, page
from timing import stays, wait_for

HEAD = "[Adblock Plus 2.0]\n"
RULES = HEAD + """! a comment
/banner.js
##.advert
"""
STORE = ".xombrero/adblock"
LIST = {"body": ""}     # what the server sends
RULES_PAGE = {"body": ""}


@page("/list")
def filter_list(request):
    return Reply(**LIST)


@page("/rules")
def second_list(request):
    return Reply(**RULES_PAGE)


@page("/ads-frame")
def frame_page(request):
    """A click loads an ad while the frame waits for the server."""
    return document(
        request, "Around", f"{BUTTON}<button id=b>ad</button><iframe "
        f"src='http://{OTHER}:{request.port}/go'></iframe>",
        "b.onclick=()=>{const s=document.createElement('script');"
        "s.src='/banner.js';s.onload=()=>show('Around loaded');"
        "s.onerror=()=>show('Around blocked');document.body.append(s)};"
        "show('Around')")


@page("/ads")
def ads_page(request):
    """A page with one ad of each type; the title tells which ones work."""
    return document(
        request, "Ads", '<p class=advert id=ad>ad</p><script src=/banner.js>'
        '</script>', 'T+=(window.banner?" loaded ":" blocked ")+'
        'getComputedStyle(ad).display;')


@page("/hide")
def hide_page(request):
    """An ad in the page or in a shadow root."""
    return document(
        request, "Hide", "<section id=s></section>",
        'let r=s;if(location.search.includes("shadow"))'
        'r=s.attachShadow({mode:"closed"});'
        'r.innerHTML="<div><p class=advert id=ad>ad</p></div>";'
        'T+=" "+location.search.match(/root=(\\w+)/)[1]+" "+'
        '(r.querySelector("p").offsetHeight?"shown":"hidden");')


@page("/banner.js")
def banner(request):
    return Reply("banner=1", "text/javascript")


def config(t, more=""):
    return (f"enable_adblock=1\nssl_ca_file={t.certificate('ca')}\n"
            f"adblock_url={t.url('/list', tls='signed')}{more}\n")


def start(t, rules=RULES):
    """Return a browser with a page that has no ads."""
    LIST.update(body=rules, status=200)
    b = t.browser(config(t), t.url("/form"))
    b.shows("Form", "a page loads")
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "the first start gets a list", b.read("output"))
    b.open("/ads", "Ads blocked none", "the filter blocks and hides ads")
    return b


def test_sites(t):
    """The exceptions for sites, and the switch."""
    b = start(t)
    b.command("adblock toggle")
    b.shows("Ads loaded block", "adblock toggle permits the ads of the site")
    b.open("/ads", "Ads blocked none", "a different site has no ads",
           host=OTHER)
    b.open("/ads", "Ads loaded block", "the exception stays")
    b.command("adblock toggle")
    b.shows("Ads blocked none", "adblock toggle blocks the ads again")
    b.command("set enable_adblock=0")
    b.open("/ads", "Ads off loaded block", "the switch permits all ads",
           id="off")
    b.command("set enable_adblock=1")
    b.open("/ads", "Ads blocked none", "the switch blocks ads again")

    b.command("adblock save")
    b.shows("Ads loaded block", "adblock save permits the ads of the site")
    b.command("adblock show")
    b.shows("Ad Whitelist", "adblock show opens the list")
    b.stop()
    b.start(t.url("/ads", host=OTHER))
    b.shows("Ads blocked none", "the first page of a new start has no ads")
    b.open("/ads", "Ads loaded block", "the saved exception stays")
    t.check(len(t.server.requests("/list")) == 1,
            "a list that is not old stays")


def test_frame(t):
    """A frame of a permitted site does not change the page around it."""
    LIST.update(body=HEAD + "/banner.js\n/form$document\n", status=200)
    b = t.browser(config(t) + f"adblock_wl={OTHER}\n", t.url("/single"))
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "the browser gets the list", b.read("output"))
    b.open("/ads-frame", "Around")
    t.check(wait_for(lambda: t.server.requests("/go")),
            "the frame waits for its answer")
    b.click()
    b.shows("Around blocked", "the page around the frame keeps its filter")
    t.server.go.set()
    b.open("/form", "Form", "a list does not block a permitted site",
           host=OTHER)
    b.open("/ads", "Ads loaded block", "the site can show ads", host=OTHER)
    b.open("/ads", "Ads blocked block", "a different site can not")


def test_list(t):
    """An old list is replaced, and an error keeps it."""
    b = start(t)
    wrong = {"wrong": {"body": "<html>\n##p"}, "short": {"body": HEAD},
             "empty": {"body": ""}, "large": {"body": HEAD + "a\n" * 160000},
             "missing": {"status": 404}}
    for name, reply in wrong.items():
        LIST.update({"status": 200}, **reply)
        count = len(t.server.requests("/list"))
        b.command("adblock update")
        t.check(wait_for(lambda: len(t.server.requests("/list")) > count),
                f"adblock update asks for the {name} list")
        t.check(stays(lambda: b.title() == "Ads blocked none"),
                f"the page stays with a {name} list")
        b.open("/form", "Form")
        b.open("/ads", "Ads blocked none", f"a {name} list keeps the old one")
    b.stop()

    os.utime(b.path(f"{STORE}/source"), (0, 0))
    b.start(t.url("/ads"))
    b.shows("Ads blocked none", "an old list works if there is no new one")
    b.stop()

    os.utime(b.path(f"{STORE}/tried"), (0, 0))
    LIST.update(body=HEAD + "/banner.js", status=200)
    b.start(t.url("/form"))
    t.check(wait_for(lambda: b.read(f"{STORE}/source").startswith("1 ")),
            "the start replaces an old list")
    b.open("/ads", "Ads blocked block", "the new list has other rules")


def test_errors(t):
    """A bad list next to a good one; the reason is in the output."""
    LIST.update(body=HEAD + "/banner.js", status=200)
    RULES_PAGE["body"] = HEAD + "##.advert"
    b = t.browser(config(t, " " + t.url("/rules", tls="signed")),
                  t.url("/form"))
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "the browser gets the lists", b.read("output"))
    for body, reason in (("", "this is not a filter list"),
                         (HEAD + "a\n" * 160000, "too many rules"),
                         (HEAD + ("b" + "^" * 1000 + "\n") * 9000,
                          "too many rules")):
        b.stop()
        RULES_PAGE["body"] = body
        b.write("output", "")
        for name in {"source", "tried"} & set(b.files(STORE)):
            os.utime(b.path(f"{STORE}/{name}"), (0, 0))
        b.start(t.url("/form"))
        t.check(wait_for(lambda: reason in b.read("output")),
                f"the browser says: {reason}", b.read("output")[-300:])
        b.open("/ads", "Ads blocked none", "the old lists stay")


def test_retry(t):
    """After an error, the next request comes one day later."""
    b = start(t)
    LIST["status"] = 500
    for days, count, text in ((0, 2, "an old list is replaced"),
                              (0, 2, "an error stops the next request"),
                              (2, 3, "the browser asks again after a day")):
        b.stop()
        if days:
            old = time.time() - days * 86400
            os.utime(b.path(f"{STORE}/tried"), (old, old))
        os.utime(b.path(f"{STORE}/source"), (0, 0))
        b.start(t.url("/ads"))
        b.shows("Ads blocked none", "the old list works")
        t.check(wait_for(lambda: len(t.server.requests("/list")) >= count) and
                stays(lambda: len(t.server.requests("/list")) == count),
                text, t.server.requests("/list"))
        t.check(wait_for(lambda: "tried" in b.files(STORE)),
                "the browser remembers the error")


def test_own_rules(t):
    """The file of the user adds rules to the lists."""
    b = start(t, HEAD + "/banner.js\n##.advert\n")
    own = b.path(".xombrero/adblock.txt")
    for text, title in (("localhost#@#.advert\n@@/banner.js", "loaded block"),
                        ("localhost##h1", "blocked none")):
        with open(own, "w") as f:
            f.write(text)
        os.utime(own, (len(text), len(text)))
        b.command("adblock update")
        t.check(wait_for(lambda: f" {len(text)} " in
                         b.read(f"{STORE}/source")), "the file is in use")
        b.open("/ads", f"Ads own {title}", f"own rules: {text!r}", id="own")
    os.unlink(own)
    b.stop()
    b.start(t.url("/form"))
    t.check(wait_for(lambda: " 0 " in b.read(f"{STORE}/source")),
            "the start sees that the file is gone")


HIDE_TESTS = (
    # the rule, the address of the page, and what it does to the element
    ("###ad", OTHER), ("##p.advert", OTHER), ('##p[class^="adv"]', OTHER),
    ("##div > #ad, #x", OTHER), ("##div:has(> #ad)", OTHER),
    ("other.test###ad", OTHER), ("other.test###ad", "www." + OTHER),
    ("a.test,other.test##.advert", OTHER),
    ("~a.test##.advert", OTHER), ("other.test#?#.advert", OTHER),
    ("www.other.test##.advert", OTHER, "shown"),
    ("~other.test##.advert", OTHER, "shown"),
)


def test_hide(t):
    """Each kind of rule for elements, also in a shadow root."""
    b = start(t)
    for i, (rule, host, *shown) in enumerate(HIDE_TESTS):
        LIST["body"] = HEAD + rule
        os.unlink(b.path(f"{STORE}/source"))
        b.command("adblock update")
        t.check(wait_for(lambda: "source" in b.files(STORE)),
                f"the rule {i} is active", b.read("output"))
        for root in "page", "shadow":
            b.open("/hide", f"Hide {i} {root} {(shown or ['hidden'])[0]}",
                   f"{rule} in a {root}", id=i, root=root, host=host)


def test_first_start(t):
    """At the first start one bad list does not stop the others."""
    LIST.update(body=RULES, status=200)
    RULES_PAGE["body"] = "<html>\n/form"
    b = t.browser(config(t, " " + t.url("/rules", tls="signed")),
                  t.url("/form"))
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "the first start uses the good list", b.read("output"))
    b.open("/ads", "Ads blocked none", "the good list has an effect")
    b.stop()
    RULES_PAGE["body"] = "! Title: x\n/other"
    os.utime(b.path(f"{STORE}/tried"), (0, 0))
    b.start(t.url("/form"))
    t.check(wait_for(lambda: "/rules" in b.read(f"{STORE}/source")),
            "a later start gets all lists")


def test_small_list(t):
    """A list that lost most of its rules needs the word of the user."""
    b = start(t, RULES + "/one\n/two\n/three\n")
    b.stop()
    LIST.update(body=HEAD + "/banner.js")
    os.utime(b.path(f"{STORE}/source"), (0, 0))
    b.start(t.url("/form"))
    t.check(wait_for(lambda: "less than half" in b.read("output")),
            "a small list is an error")
    b.open("/ads", "Ads blocked none", "the old list stays")
    b.command("adblock update")
    t.check(wait_for(lambda: b.read(f"{STORE}/source").startswith("1 ")),
            "adblock update accepts the small list")
    b.open("/ads", "Ads blocked block", "the small list has an effect")


RULE_TESTS = (
    # the rules, the result on SITE, the result on OTHER
    ("||localhost^$script", "blocked block", "loaded block"),
    ("||other.test^\n@@/banner.js$script,domain=other.test",
     "loaded block", "loaded block"),
    ("/banner.js$domain=localhost\n##.advert\nlocalhost#@#.advert",
     "blocked block", "loaded none"),
    ("/banner.js$image\nother.test##.advert", "loaded block", "loaded none"),
    ("/banner.js$~script\n~other.test##p", "loaded none", "loaded block"),
    ("/banner.js$third-party\n##.advert\n@@||localhost^$generichide",
     "loaded block", "loaded none"),
    ("*banner^js|\n|http*/ban*.js|\n@@||other.test^$document",
     "blocked block", "loaded block"),
    # the options of uBlock Origin
    ("/banner.js$js,3p\n/banner.js$script,1p,from=localhost",
     "blocked block", "loaded block"),
    ("*$script,domain=localhost\n@@*$ehide,domain=localhost\n##.advert",
     "blocked block", "loaded none"),
    ("/banner.js$important\n@@/banner.js\n@@/banner.js$important,"
     "domain=other.test", "blocked block", "loaded block"),
    ("/banner.js\n/banner.js$badfilter\n/ban*.js$script,badfilter\n"
     "/ban*.js$script\n##.advert", "loaded none", "loaded none"),
    ("/banner.js$redirect=nooptext\n##.advert\n!#if env_firefox\n"
     "localhost#@#.advert\n!#else\nother.test#@#.advert\n!#endif",
     "blocked none", "blocked block"),
    ("!#if env_safari\n!#if env_mobile\n/banner.js\n!#endif\n"
     "##.advert\n!#endif\n!#if a && b\n/banner.js\n!#else\n/banner.js",
     "loaded none", "loaded none"),
    # we do not know a part of each rule, so it must not block more
    ("/banner.js$denyallow=x.test\n/banner.js$script,to=x.test\n"
     "/banner.js$redirect=noop.js\n/banner.js$new\n/banner.js$strict1p\n"
     "/banner.js$domain=~localhost|~other.*\n/banner.js$popunder\n"
     "*$script\n/banner.js$removeparam=/a$/\n##+js(x)\n##^p\n"
     "~other.*##.advert\n##.advert:has-text(x)\n##.advert:style(top:0)\n"
     "/banner.js$object,ghide\n/banner.js$important,object,ehide\n"
     "/banner.js$domain=\n/banner.js$popunder,ghide,3p",
     "loaded block", "loaded block"),
    # rules without an effect; they must not break the others
    ("/banner.js$redirect=x\n/ban{2}er/\nlocalhost##+js(x)\n"
     "/b\u00e4nner\"\\js\n##p[\n||localhost^$popup\n/ads\n##.advert",
     "loaded none", "loaded none"),
)


def test_rules(t):
    """Each type of rule, in a second list."""
    LIST.update(body=HEAD, status=200)
    b = t.browser(config(t, " " + t.url("/rules", tls="signed")),
                  t.url("/form"))
    for i, (rules, site, other) in enumerate(RULE_TESTS):
        RULES_PAGE["body"] = HEAD + rules
        os.path.exists(b.path(f"{STORE}/source")) and \
            os.unlink(b.path(f"{STORE}/source"))
        b.command("adblock update")
        t.check(wait_for(lambda: "source" in b.files(STORE)),
                f"the rules {i} are active", b.read("output"))
        b.open("/ads", f"Ads {i} {site}", f"rules {i}: {rules!r}", id=i)
        b.open("/ads", f"Ads {i} {other}", f"rules {i} on a different site",
               id=i, host=OTHER)


def test_conditions(t):
    """A line with a condition is not a rule."""
    LIST.update(body=HEAD + "!#if env_safari\n/banner.js\n!#else\n/x\n"
                "!#endif\n!#if !env_safari\n/y\n!#endif\n", status=200)
    b = t.browser(config(t), t.url("/form"))
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "the browser gets the list", b.read("output"))
    t.check(b.read(f"{STORE}/source").startswith("1 "),
            "the list has one rule", b.read(f"{STORE}/source"))


def test_no_folder(t):
    """Without a folder for the filter the browser works."""
    LIST.update(body=RULES, status=200)
    b = t.browser(config(t), t.url("/ads"),
                  prepare=lambda b: b.write(STORE, "a file"))
    b.shows("Ads loaded block", "the browser starts and a page loads")
    t.check("no ad filter: " in b.read("output"), "the reason is known",
            b.read("output"))
    b.command("adblock update")
    b.open("/form", "Form", "the command does not stop the browser")


def test_no_list(t):
    """Without a list the pages load, but with their ads."""
    LIST.update(body=RULES, status=200)
    for name, address in (
            ("a server that nobody trusts", t.url("/list", tls="self")),
            ("an address without TLS", t.url("/list")),
            ("a redirection", t.url("/redirect", tls="signed",
                                    to=t.url("/list"))),
            ("no server", "https://127.0.0.1:1/list")):
        b = t.browser(config(t) + f"adblock_url={address}\n", t.url("/ads"))
        b.shows("Ads loaded block", f"a page loads with {name}")
    t.check(not t.server.requests("/list"), "only TLS gets a list",
            t.server.log)
