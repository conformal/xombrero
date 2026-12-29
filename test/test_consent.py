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

"""The browser rejects cookies."""

from server import OTHER, SITE, Reply, document, page
from timing import wait_for

FIXED = "style='position:fixed;inset:20%;background:white'"
ANSWER = """onclick="show('Consent '+(event.isTrusted?'user':'%s'));\
this.parentNode.hidden=true" """
WINDOW = f"""<div id=onetrust-banner-sdk class=wall {FIXED}>
    We and our partners use cookies.
    <button {ANSWER % 'yes'}>Accept all</button>
    <button {ANSWER % 'no'} id=onetrust-reject-all-handler>Reject all</button>
    </div>"""


def button(text, more=""):
    """Return a button that tells its text in the title.

    Its window goes away, or the browser presses the button again.
    """
    return (f"<button {more} onclick=\"show('Pressed '+(this.innerText||"
            f"'nothing'));this.parentNode.hidden=true\">{text}</button>")


# Name, start of the window, attributes of the button, its text, and the host
# if the window is only there.  "|" is a second element around the button.
PROVIDERS = """
onetrust|<div id=onetrust-banner-sdk>|id=onetrust-reject-all-handler|Reject All
onetrust2|<div id=onetrust-pc-sdk>|class=ot-pc-refuse-all-handler|Alle ablehnen
cookiebot|<div id=CybotCookiebotDialog>|\
id=CybotCookiebotDialogBodyButtonDecline|Deny
didomi|<div id=didomi-notice>|id=didomi-notice-disagree-button|Tout refuser
didomi2|<div id=didomi-popup>|class=didomi-continue-without-agreeing|\
Continue without agreeing →
usercentrics|<div data-testid=uc-default-wall>|\
data-testid=uc-deny-all-button|Ablehnen
usercentrics2|<div id=uc-main-dialog>|data-action-type=deny|Deny
quantcast|<div id=qc-cmp2-ui>|id=disagree-btn|DISAGREE
trustarc|<div id=truste-consent-track>|id=truste-consent-required|Required only
trustarc2|<div class=trustarc-banner-container>|\
class=trustarc-declineall-btn|Decline All
sourcepoint|<div class=message><b class=sp_choice_type_11></b>|\
class=sp_choice_type_13|I do not agree
consentmanager|<div id=cmpbox>|class=cmpboxbtnno|I DO NOT ACCEPT
google|<div id=CXQnmb>|id=W0wltc|Rejeitar tudo
google2|<form>|type=button|\
Reject all|consent.google.com
google3|<ytd-consent-bump-v2-lightbox><tp-yt-paper-dialog>|\
aria-label="Reject the use"|Reject all|www.youtube.com
google4|<div class=fc-consent-root><div class=fc-dialog-container>|\
class=fc-cta-do-not-consent|Do not consent
google5|<div class=glue-cookie-notification-bar>|\
class=glue-cookie-notification-bar__reject|Reject all
osano|<div class=osano-cm-dialog>|class=osano-cm-denyAll|Reject All
cookieyes|<div class=cky-consent-container>|data-cky-tag=reject-button|\
Reject All
cookieyes2|<div id=cookie-law-info-bar>|\
id=cookie_action_close_header_reject|Reject
complianz|<div class=cmplz-cookiebanner>|class=cmplz-deny|\
Alleen noodzakelijke cookies
iubenda|<div id=iubenda-cs-banner>|class=iubenda-cs-reject-btn|Rifiuta
klaro|<div class=klaro><div class=cookie-notice>|class=cn-decline|I decline
borlabs|<div class=brlbs-cmpnt-dialog>|\
class=brlbs-btn-accept-only-essential|Nur essenzielle Cookies akzeptieren
information|<div id=coiOverlay>|class=coi-banner__decline|Kun nødvendige
cookiefirst|<div data-cookiefirst-widget=banner>|\
data-cookiefirst-action=reject|Reject all
script|<div id=cookiescript_injected>|id=cookiescript_reject|Odrzuć wszystko
termly|\
<div id=termly-code-snippet-support><div data-termly-part=consent-banner>|\
data-tid=banner-decline|Decline
tarteaucitron|<div id=tarteaucitronAlertBig>|id=tarteaucitronAllDenied2|\
✗ Interdire tous les cookies
cookieconsent|<div id=cc-main><div class=cm>|data-role=necessary|Reject all
cookieconsent2|<div class=cc-window>|class=cc-deny|Decline
hubspot|<div id=hs-eu-cookie-confirmation>|id=hs-eu-decline-button|Decline
shopify|<div id=shopify-pc__banner>|id=shopify-pc__banner__btn-decline|Rechazar
civic|<div id=ccc-notify>|class=ccc-reject-button|I Do Not Accept
cookiehub|<div class=ch2-dialog>|class=ch2-deny-all-btn|Hylkää
ketch|<div id=lanyard_root><div role=dialog>|type=button|Do Not Consent
wix|<div data-hook=ccsu-banner-wrapper>|data-hook=ccsu-banner-decline-all|\
Decline All
amazon|<div id=sp-cc>|id=sp-cc-rejectall-link|Decline
govuk|<div id=global-cookie-message>|data-reject-cookies=true|\
Reject additional cookies|www.gov.uk
""".strip().split("\n")
# sites use the same buttons with these texts
OTHERS = ("Zum Pur-Abo", "Go Premium", "Einwilligen", "Sounds good",
          "Accept all", "Settings", "", "Reject all and subscribe")

ASK = f"<div role=dialog {FIXED}>"
COOKIES = "<p>We and our partners use cookies.</p>"
YES = button("Accept all", "class=sp_choice_type_11")
REJECT = "id=onetrust-reject-all-handler"
KNOWN = f"<div id=onetrust-banner-sdk {FIXED}>"


def ask(text, no, yes="Accept"):
    return f"{ASK}<p>{text}</p>{button(no)}{button(yes)}</div>"


def sold(text):
    return (f"{KNOWN}{COOKIES}<p>{text}</p>"
            f"{button('Reject all', REJECT)}{YES}</div>")


def shadow(mode, inside, light):
    return (f"<div id=h {FIXED}></div><script>h.attachShadow("
            f"{{mode:'{mode}'}}).innerHTML=`{inside}`;h.innerHTML=`{light}`"
            "</script>")


def frame(more, path="/consent-inner"):
    return (f"<iframe src='{path}' {more}></iframe><script>onmessage=e=>"
            "show('Pressed '+e.data)</script>")


SIZE = "width:600px;height:400px"
# None of these gets a click.
STAYS = {
    "terms": ask("Please accept our Terms of Service, Privacy Policy and "
                 "Cookie Policy to continue to use your account.", "Decline"),
    "age": ask("This site uses cookies and is only for persons over 21. By "
               "entering you confirm that you are of legal drinking age and "
               "agree to our privacy policy.", "Decline", "I agree"),
    "session": ask("Your session cookie expires soon. Do you allow us to "
                   "keep you signed in?", "Decline", "Allow"),
    "request": ask("Bob requests the removal of his cookies and personal "
                   "data. We use this request to delete his account.",
                   "Reject", "Approve"),
    "gift": ask("Free cookies with your order! We use our partner bakery to "
                "deliver 12 chocolate cookies to you.", "No thanks", "Yes"),
    "survey": ask("Do you like our cookies? We use your answer to improve our "
                  "essential recipes.", "No thanks", "Continue"),
    "opposite": ask("Do you want us to stop using cookies for personalised "
                    "ads?", "No thanks", "Yes"),
    "opposite2": ask("Do you want to opt out of cookies that we use to sell "
                     "personal data?", "Decline"),
    "price": ask("We use cookies. You can reject all with a Pure plan for USD "
                 "4.99 each month.", "Reject all", "Accept all"),
    "price-ch": ask("Wir und unsere Partner verwenden Cookies. Ohne Werbung "
                    "lesen Sie mit dem Pur-Abo für CHF 3.90 pro Monat.",
                    "Ablehnen", "Akzeptieren"),
    "price-de": ask("Wir und unsere Partner verwenden Cookies. Wer ablehnt, "
                    "liest mit dem Pur-Abo ohne Werbung.", "Ablehnen",
                    "Akzeptieren"),
    "price-fr": ask("Nous utilisons des cookies. Le refus est possible avec "
                    "l'offre Premium pour quatre euros par mois.",
                    "Tout refuser", "Tout accepter"),
    "price-cz": ask("Používáme cookies. Odmítnout lze za "
                    "49 Kč měsíčně.",
                    "Odmítnout vše", "Přijmout vše"),
    "price-eu": ask("We use cookies. Reject all for 5 EUR each month.",
                    "Reject all", "Accept all"),
    "didomi-abo": f"<div id=didomi-notice {FIXED}>Wir verwenden Cookies."
                  + button("Zum Pur-Abo", "id=didomi-notice-disagree-button")
                  + "</div>",
    "quantcast-premium": f"<div id=qc-cmp2-ui {FIXED}>We use cookies."
                         + button("Go Premium", "id=disagree-btn") + "</div>",
    "quantcast-accepts": f"<div id=qc-cmp2-ui {FIXED}>Wir verwenden Cookies."
                         + button("Einwilligen", "id=disagree-btn") + "</div>",
    "cmp-accepts": f"<div id=cmpbox {FIXED}>We use cookies."
                   + button("Sounds good", "class=cmpboxbtnno") + "</div>",
    "name": ASK + COOKIES + button("Accept all", "aria-label='Reject all'")
            + YES + "</div>",
    "name2": ASK + COOKIES + button("Reject all", "aria-label='Accept all'")
             + YES + "</div>",
    "picture": ASK + COOKIES + button("<img alt='Accept all' src=/none.png>",
                                      "aria-label='Reject all'") + "</div>",
    "before": "<style>.b::before{content:'Accept all'}</style>" + ASK + COOKIES
              + button("", "class=b aria-label='Reject all'") + YES + "</div>",
    "small": "<style>.z{font-size:0}.z::after{content:'Accept all';font-size:"
             "16px}</style>" + ASK + COOKIES + button("Reject all", "class=z")
             + YES + "</div>",
    "google-form": ASK + COOKIES + "<form action='https://consent.google.evil."
                   "example/save'>" + button("Reject all", "type=submit")
                   + "</form></div>",
    "form": ASK + COOKIES + f"<form action='http://{OTHER}/save'>"
            + button("Reject all", "type=submit") + "</form></div>",
    "label": shadow("closed", "<a href=/form><slot></slot></a>",
                    COOKIES + "<label class=btn>Reject all</label>"),
    "frame-out": frame(f"style='position:fixed;left:-3000px;{SIZE}'"),
    "frame-clear": frame(f"style='opacity:0;{SIZE}'"),
    "frame-deep": frame("width=700 height=500", "/consent-middle"),
    "frame-box": frame("width=600 height=400 sandbox"),
    "change": ASK + COOKIES + button("Reject all") + YES + "</div>",
    "ru": ask("Мы использу"
              "ем куки.",
              "Отклонить в"
              "се"),
    "el": ask("Χρησιμοποι"
              "ούμε cookies.",
              "Απόρριψη όλ"
              "ων"),
    "tr": ask("Çerezleri kullanıyoruz.", "Reddet", "Kabul et"),
    "party": ask("<a href=#x>Bob invites you to his party</a></p><p>We use "
                 "cookies. See the privacy policy.", "Decline"),
    "delete": ask("<label>Delete all 312 files of this project?</label></p><p>"
                  "We use cookies, see the privacy policy.", "Refuse", "OK"),
    # the windows of a known provider
    "sold-usd": sold("Reject all with the plan for USD 4.99 each month."),
    "sold-chf": sold("Ohne Werbung für CHF 3.90 pro Monat."),
    "sold-czk": sold("Odmítnout lze za 49 Kč."),
    "sold-words": sold("Le refus est possible pour quatre euros par mois."),
    "sold-offer": sold("Or subscribe to read without them."),
    "known-name": KNOWN + COOKIES + button("OK", REJECT
                                           + " aria-label='Reject all'")
                  + "</div>",
    "known-link": KNOWN + COOKIES + "<a href=/form>"
                  + button("Reject all", REJECT) + "</a></div>",
    "known-form": KNOWN + COOKIES + f"<form action='http://{OTHER}/save'>"
                  + button("<span>Reject all</span>", REJECT)
                  + "</form></div>",
    "known-out": KNOWN + COOKIES + "</div>" + button("Reject all", REJECT),
    "known-shadow": f"<div class=osano-cm-dialog {FIXED}><a href=/form>"
                    "<x-b id=h></x-b></a></div><script>h.attachShadow("
                    "{mode:'open'}).innerHTML='<button class="
                    "osano-cm-deny>Deny</button>'"
                    "</script>",
    # the site hides its window, and one of them stops the page
    "hidden": "<style>body{overflow:hidden}.x{display:none!important}</style>"
              "<div id=onetrust-pc-sdk class=x>"
              + button("Reject all", "class=ot-pc-refuse-all-handler")
              + "</div>",
    "hidden-html": "<style>html{overflow:hidden}.x{display:none}</style><div "
                   "class='cky-consent-container x'>"
                   + button("Reject all", "data-cky-tag=reject-button")
                   + "</div>",
    "clear": f"<div style='opacity:0'>{KNOWN}"
             + button("Reject all", REJECT) + "</div></div>",
    "known-frame-out": frame(f"style='position:fixed;left:-3000px;{SIZE}'",
                             "/consent-provider"),
}
# After a click at the page, no window gets one.
OPENED = {
    "now": f"d.insertAdjacentHTML('beforeend',`{WINDOW}`)",
    "late": f"setTimeout(()=>d.insertAdjacentHTML('beforeend',`{WINDOW}`),"
            "2600)",
    "frame": "f=document.createElement('iframe');f.src='/consent-provider';"
             f"f.style='position:fixed;top:0;left:0;{SIZE}';onmessage=e=>"
             "show('Pressed '+e.data);d.append(f)",
}


def tell(request, title, body):
    """Return a page with the title "title stays" if nothing gets a click."""
    return document(request, title, body, "T+=' wait';setTimeout(()=>{if("
                    f"!shown)show('{title} stays')}},1200);")


@page("/consent-stays")
def stays_page(request):
    name = request.query["name"]
    return tell(request, name, STAYS[name])


@page("/consent-known")
def known_page(request):
    """The window of a provider, with its text or with a different one."""
    index = int(request.query["index"])
    name, start, more, text = PROVIDERS[index].split("|")[:4]
    other = request.query.get("other")
    if other:
        text = OTHERS[index % len(OTHERS)]
    # the outer element of some windows has no size
    outer, _, inner = start.rpartition("><")
    outer += "><" if outer else ""
    body = (f"{outer}{inner[:-1]} {FIXED}>We use cookies. "
            "<input type=hidden name=set_eom value=true>"
            f"{YES}{button(text, more)}</div>")
    # a click can come late on a slow computer
    return (tell if other else document)(request, name, body)


@page("/consent-opened")
def opened_page(request):
    name = request.query["name"]
    return document(request, name, "<div id=d style='height:90vh'>open</div>",
                    "d.onclick=()=>{d.onclick=null;"
                    f"{OPENED[name]};setTimeout(()=>{{if(!shown)"
                    f"show('{name} stays')}},5000)}}")


INNER = ("<p>We and our partners use cookies.</p><div {0}><button {1} onclick="
         "top.postMessage('no','*')>Reject all</button></div>")


@page("/consent-inner")
def inner_page(request):
    return Reply(INNER.format("", ""))


@page("/consent-middle")
def middle_page(request):
    return Reply("<iframe src=/consent-inner width=600 height=400></iframe>")


@page("/consent-provider")
def provider_page(request):
    return Reply(INNER.format("id=onetrust-banner-sdk", REJECT))


@page("/consent-frame")
def consent_frame(request):
    return document(request, "frame",
                    frame(f"style='{SIZE}'",
                          f"http://{OTHER}:{request.port}/consent-provider"))


@page("/consent-wrapper")
def wrapper_page(request):
    """The window in the shadow root of a provider."""
    body = "<div id=cmpwrapper></div><script>document.getElementById(" \
        "'cmpwrapper').attachShadow({mode:'open'}).innerHTML=`<div id=cmpbox" \
        f" {FIXED}>We use cookies.{button('Decline', 'class=cmpboxbtnno')}" \
        "</div>`</script>"
    return document(request, "wrapper", body)


@page("/consent-stuck")
def stuck_page(request):
    """The button has no effect; the title tells the clicks in 10 seconds."""
    return document(request, "Stuck", f"{KNOWN}We use cookies.<button {REJECT}"
                    " onclick=n++>Reject all</button></div>", "let n=0;"
                    "T+=' wait';setTimeout(()=>show('Stuck '+n),10000);")


@page("/consent-long")
def long_page(request):
    """The user must scroll the window to see the button."""
    return document(request, "Long", "<div id=onetrust-banner-sdk style='"
                    "position:fixed;inset:0;overflow:auto'>We use cookies.<div"
                    " style='height:300vh'></div>"
                    f"{button('Reject all', REJECT)}</div>")


@page("/consent-loop")
def loop_page(request):
    """A page that goes to the next host after each answer."""
    host = f"h{int(request.query['at']) + 1}.test"
    if request.query["hosts"] == "2":
        host = SITE if host == "h2.test" else "h2.test"
    at = int(request.query["at"]) + 1
    return document(request, "Loop", KNOWN + f"<button {REJECT} onclick="
                    f"\"location='http://{host}:{request.port}/consent-loop?"
                    f"hosts={request.query['hosts']}&at={at}'\">Reject all"
                    "</button></div>", "T+=' ends';")


@page("/consent")
def consent_page(request):
    """A window about cookies; the title tells the answer."""
    return document(request, "Consent", WINDOW)


@page("/consent-asked")
def asked_page(request):
    """The window opens after a click of the user."""
    return document(request, "Consent", "<div id=d style='height:90vh'>open"
                    f"</div><template id=c>{WINDOW}</template>",
                    "d.onclick=()=>{d.innerHTML=c.innerHTML;show('Asked')}")


@page("/consent-locked")
def locked_page(request):
    """The same in a page that does not scroll before the answer."""
    return document(request, "Consent", "<style>body{overflow:hidden}</style>"
                    + WINDOW)


@page("/consent-list")
def hide_list(request):
    return Reply("[Adblock Plus 2.0]\n##.wall\n")


def providers(t, first, last):
    """Each provider gets a click, but not with a different text."""
    # the hosts of some windows are not in this computer
    b = t.browser(f"http_proxy=http://localhost:{t.server.port}\n"
                  "preload_strict_transport=0\n", t.url("/form"))
    b.shows("Form", "a page loads")
    for i, line in list(enumerate(PROVIDERS))[first:last]:
        name, _, _, text, host = (line + "|").split("|")[:5]
        url = f"http://{host or f'p{i}.test'}/consent-known?index={i}"
        b.open(url, f"Pressed {text}", f"{name} gets a no")
        b.open(url + "&other=1", f"{name} stays",
               f"{name} gets no click with a different text")


# the browser gives not more than 20 answers in one minute
def test_providers_1(t):
    providers(t, 0, 14)


def test_providers_2(t):
    providers(t, 14, 28)


def test_providers_3(t):
    providers(t, 28, None)


def test_stays(t):
    """The browser leaves these windows for the user."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    for name in STAYS:
        b.open("/consent-stays", f"{name} stays", f"{name} gets no click",
               name=name)
    b.open("/consent-frame", "Pressed no", "a frame of a different site gets "
           "a no")
    b.open("/consent-wrapper", "Pressed Decline", "a shadow root gets a no")
    b.open("/consent-long", "Pressed Reject all", "a button below the edge "
           "of its window gets a click")


def test_opened(t):
    """After an input of the user, the script presses nothing."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    for name in OPENED:
        b.open("/consent-opened", name, name=name)
        b.click()
        b.shows(f"{name} stays", f"{name}: the window of the user stays")
    b.open("/consent", "Consent no", "the next page gets its answer")


def test_stuck(t):
    """The browser tries it three times."""
    b = t.browser(url=t.url("/consent-stuck"))
    b.shows("Stuck 3", "a window that stays gets three clicks, and no more")


def test_loop(t):
    """Pages that load each other after each answer end."""
    for hosts, most in ("2", 12), ("many", 22):
        b = t.browser(url=t.url("/consent-loop", hosts=hosts, at="0"))
        b.shows("Loop ends", f"the pages of {hosts} hosts load")
        t.check(wait_for(lambda: len(loads(t, hosts)) > 5),
                f"{hosts} hosts: some pages get an answer")
        count = []

        def same():
            count.append(len(loads(t, hosts)))
            return len(count) > 8 and count[-1] == count[-8]
        t.check(wait_for(same) and count[-1] <= most,
                f"{hosts} hosts: the answers end", count)


def loads(t, hosts):
    return t.server.requests("/consent-loop", hosts=hosts)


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
    """A window that a filter list hides gets no answer."""
    b = t.browser(f"enable_adblock=1\nssl_ca_file={t.certificate('ca')}\n"
                  f"adblock_url={t.url('/consent-list', tls='signed')}\n",
                  t.url("/form"))
    b.shows("Form", "a page loads")
    t.check(wait_for(lambda: "source" in b.files(".xombrero/adblock")),
            "the browser gets the list", b.read("output"))
    for path in "/consent", "/consent-locked":
        b.open(path, "Consent")
        b.keeps("Consent", "a hidden window stays without an answer")
