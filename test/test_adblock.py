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

import json
import os
import threading
import time
import urllib.parse

from server import BUTTON, OTHER, Reply, document, page
from test_programs import Programs, prepare
from timing import stays, wait_for

HEAD = "[Adblock Plus 2.0]\n"
RULES = HEAD + """! a comment
/banner.js
##.advert
"""
STORE = ".xombrero/adblock"
LIST = {"body": ""}     # what the server sends
RULES_PAGE = {"body": ""}
HOLD = threading.Event()
SEEN = set()    # the servers that sent the page /ads-next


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


@page("/held")
def held_list(request):
    """A filter list that waits for the test."""
    HOLD.wait(60)
    return Reply(HEAD + "/held\n")


@page("/ads-link")
def link_page(request):
    """A link that goes to=ADDRESS through a redirect."""
    to = urllib.parse.quote(request.query["to"], safe="")
    return document(request, "Link",
                    f"{BUTTON}<a href='/redirect?to={to}'>x</a>")


@page("/ads-next")
def next_page(request):
    """Go to=ADDRESS, or load again and get a file for a program."""
    if request.port in SEEN:
        return Reply("document", "application/x-doc")
    if "to" not in request.query:
        SEEN.add(request.port)
    return document(request, "Next", script="location.replace("
                    f"{json.dumps(request.query.get('to'))}||location.href)")


@page("/ads-form")
def form_page(request):
    return document(
        request, "Send", f"{BUTTON}<form method=post action='http://{OTHER}:"
        f"{request.port}/form?id=post'><button name=a value=b>x</button>"
        "</form>")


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


def start(t, rules=RULES, more=""):
    """Return a browser with a page that has no ads."""
    LIST.update(body=rules, status=200)
    b = t.browser(config(t) + more, t.url("/form"))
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
    b.stop()
    RULES_PAGE["body"] = ""
    os.utime(b.path(f"{STORE}/source"), (0, 0))
    b.start(t.url("/form"))
    t.check(wait_for(lambda: "this is not a filter list" in b.read("output")),
            "the browser says what is wrong", b.read("output")[-300:])
    b.open("/ads", "Ads blocked none", "the old lists stay")


def test_many_rules(t):
    """A list that is too much for WebKit stays out, not the next one."""
    LIST.update(body=RULES, status=200)
    large = t.url("/rules", tls="signed")
    for body in ("a\n" * 160000, ("b" + "^" * 1000 + "\n") * 9000):
        RULES_PAGE["body"] = HEAD + body
        b = t.browser(config(t) + f"adblock_url={large} "
                      f"{t.url('/list', tls='signed')}\n", t.url("/form"))
        t.check(wait_for(lambda: "source" in b.files(STORE)),
                "the browser uses the other list", b.read("output"))
        b.open("/ads", "Ads blocked none", "the other list has an effect")
        t.check(f"too many for {large}\n" in b.read("output"),
                "the browser names the large list", b.read("output")[-300:])


def test_retry(t):
    """After an error, each request comes later, also after a new start."""
    LIST.update(body=RULES, status=500)
    b = t.browser(config(t), t.url("/form"))
    count = 1
    # the time since the last error in hours, and if the browser asks again
    for hours, again in ((None, 0), (0, 0), (2, 1), (2, 0), (7, 1), (7, 0),
                         (25, 1), (25, 1)):
        if hours is not None:
            b.stop()
            old = time.time() - hours * 3600
            os.utime(b.path(f"{STORE}/tried"), (old, old))
            b.start(t.url("/form"))
        count += again
        b.shows("Form", "a page loads")
        t.check(wait_for(lambda: len(t.server.requests("/list")) >= count) and
                stays(lambda: len(t.server.requests("/list")) == count),
                f"{hours} hours after an error, again={again}",
                len(t.server.requests("/list")))
        t.check(wait_for(lambda: "tried" in b.files(STORE)),
                "the browser remembers the error")
    LIST["status"] = 200
    b.command("adblock update")
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "adblock update does not wait")
    b.open("/ads", "Ads blocked none", "the filter blocks and hides ads")

    LIST["status"] = 500
    for text in "an old list is replaced", "an error stops the next request":
        b.stop()
        os.utime(b.path(f"{STORE}/source"), (0, 0))
        b.start(t.url("/ads"))
        b.shows("Ads blocked none", "the old list works")
        t.check(wait_for(lambda: len(t.server.requests("/list")) >= count + 2)
                and stays(lambda: len(t.server.requests("/list")) ==
                          count + 2), text, len(t.server.requests("/list")))
        t.check(wait_for(lambda: "tried" in b.files(STORE)),
                "the browser remembers the error")


def test_switch_off(t):
    """The switch stops a download: no more requests and no filter."""
    HOLD.clear()
    LIST.update(body=RULES, status=200)
    b = t.browser(config(t) + f"adblock_url={t.url('/held', tls='signed')} "
                  f"{t.url('/list', tls='signed')}\n", t.url("/form"))
    t.check(wait_for(lambda: t.server.requests("/held")),
            "the browser asks for the first list")
    b.command("set enable_adblock=0")
    b.open("/form", "Form off", "the switch is off", id="off")
    HOLD.set()
    t.check(stays(lambda: not t.server.requests("/list") and
                  not {"source", "tried"} & set(b.files(STORE))),
            "the download stops", b.files(STORE))
    b.command("set enable_adblock=1")
    t.check(wait_for(lambda: "source" in b.files(STORE)),
            "the switch gets the lists again", b.read("output"))
    b.open("/ads", "Ads blocked none", "the filter blocks and hides ads")


def test_redirect(t):
    """A permitted site shows its ads after a redirect, too."""
    b = start(t, more=f"adblock_wl={OTHER}\n")
    for name, path in ("user", "/redirect"), ("click", "/ads-link"):
        b.open("/ads", "Ads blocked none", "a different site has no ads")
        to = t.url("/ads", host=OTHER, id=name)
        if name == "user":
            b.command(f"open {t.url(path, to=to)}")
        else:
            b.open(path, "Link", to=to)
            b.click()
        b.shows(f"Ads {name} loaded block", f"{name}: the site shows its ads")
        t.check(len(t.server.requests("/ads", id=name)) == 1,
                f"{name}: the site gets one request")


def test_redirect_program(t):
    """The load after a redirect has the rights of the click, one time."""
    b = start(t, more=f"adblock_wl={OTHER}\n"
              "mime_type=application/x-doc,{home}/run.sh\n")
    prepare(b)
    programs = Programs(t, b)
    file = t.url("/document", host=OTHER)

    def click(to):
        b.open("/ads-link", "Link", to=to)
        b.click()

    click(file)
    programs.one("a click starts a program through a redirect")
    b.command(f"open {t.url('/redirect', to=file)}")
    programs.one("an address of the user starts a program, too")

    click(t.url("/ads-next", host=OTHER, to=file + "?id=page"))
    t.check(wait_for(lambda: t.server.requests("/document", id="page")),
            "the page goes to a file")
    programs.none("the page can not use the click for a different address")
    click(t.url("/ads-next", host=OTHER))
    t.check(wait_for(lambda: len(t.server.requests("/ads-next")) == 3),
            "the page loads its own address again")
    programs.none("the page can not use the click a second time")


def test_post(t):
    """A form never goes out again without its data."""
    b = start(t, RULES + "/form?id=post$document\n",
              f"adblock_wl={OTHER}\n")
    b.open("/ads-form", "Send")
    b.click()
    t.check(wait_for(lambda: b.title() not in ("Send", None)) and
            stays(lambda: not t.server.requests("/form", id="post")),
            "a page says what happened, and the site gets no request")
    # what the page says
    b.command("set enable_adblock=0")
    b.key("BackSpace")
    b.shows("Send", "the user goes back")
    b.click()
    b.shows("Form post", "the form goes out")
    t.check([r.data for r in t.server.requests("/form", id="post")] ==
            [b"a=b"], "the site gets the data one time")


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
    # an exception for a rule that names its sites
    ("a.test,other.test##.advert\na.test#@#.advert", OTHER),
    ("a.test,other.test##.advert\nother.test#@#.advert", OTHER, "shown"),
    ("other.test##.advert\nwww.other.test#@#.advert", "www." + OTHER, "shown"),
    ("www.other.test##.advert\nother.test#@#.advert", "www." + OTHER, "shown"),
    ("~a.test##.advert\nother.test#@#.advert", OTHER, "shown"),
    # a rule for all sites but one is generic
    ("~a.test##.advert\n@@||other.test^$generichide", OTHER, "shown"),
)


def test_hide(t):
    """Each kind of rule for elements, also in a shadow root."""
    b = start(t)
    for i, (rule, host, *shown) in enumerate(HIDE_TESTS):
        LIST["body"] = HEAD + rule + "\n##.other"
        os.unlink(b.path(f"{STORE}/source"))
        b.command("adblock update")
        t.check(wait_for(lambda: "source" in b.files(STORE)),
                f"the rule {i} is active", b.read("output"))
        for root in "page", "shadow":
            b.open("/hide", f"Hide {i} {root} {(shown or ['hidden'])[0]}",
                   f"{rule!r} in a {root}", id=i, root=root, host=host)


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
    # an exception for a type is stronger than a rule for all types
    ("/banner.js$all\n@@/banner.js$script,domain=other.test",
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
