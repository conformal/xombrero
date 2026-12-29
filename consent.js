/*
 * Answer the question of a page about cookies with "reject".  The script runs
 * in the isolated world of all frames.  It answers only the windows in KNOWN,
 * and presses only the button of the provider for this, with a text in REJECT.
 * A window that stays is better than a wrong click.  A page can't reach the
 * script, but it can see that no person made the click (isTrusted is false).
 *
 * The projects autoconsent and Consent-O-Matic show which providers exist and
 * what their windows need.
 *
 * The merge helper joins all lines and removes the spaces beside the
 * operators, also in a string.
 */
(function () {
    var STEP = 150;             /* ms between two looks */
    var RETRY = 2000;           /* the button had no effect */
    var PRESSES = 3;
    var END = 60000;            /* after this the user is alone */
    var SHADOW = '#usercentrics-root,#usercentrics-cmp-ui,#cmpwrapper';

    /* name|window|button|hosts, if the window is only there */
    var KNOWN = [
        'OneTrust|#onetrust-banner-sdk,#onetrust-pc-sdk|#onetrust-reject-all-handler,.ot-pc-refuse-all-handler',
        'Cookiebot|#CybotCookiebotDialog|#CybotCookiebotDialogBodyButtonDecline,#CybotCookiebotDialogBodyLevelButtonLevelOptinDeclineAll',
        'Didomi|#didomi-notice,#didomi-popup|#didomi-notice-disagree-button,.didomi-continue-without-agreeing',
        'Usercentrics|[data-testid=uc-default-wall],[data-testid=uc-default-banner],[data-testid=uc-container],#uc-main-dialog,#uc-banner-modal|[data-testid=uc-deny-all-button],[data-action-type=deny],.uc-btn-deny-banner,#uc-btn-deny-banner',
        'Quantcast|#qc-cmp2-ui|#disagree-btn',
        'TrustArc|#truste-consent-track,#trustarc-banner-overlay,.trustarc-banner-container|#truste-consent-required,.trustarc-declineall-btn,.rejectAll',
        'Sourcepoint|.message:has(.sp_choice_type_11,.sp_choice_type_12,.sp_choice_type_ACCEPT_ALL)|.sp_choice_type_13,.sp_choice_type_REJECT_ALL',
        'consentmanager|#cmpbox|.cmpboxbtnno',
        'Google|#CXQnmb,#xe7COe|#W0wltc',
        'Google|form:has([name=set_eom][value=true])|button,input[type=submit]|consent.google.com,consent.youtube.com',
        'Google|ytd-consent-bump-v2-lightbox tp-yt-paper-dialog|button|www.youtube.com',
        'Google|.fc-consent-root .fc-dialog-container|.fc-cta-do-not-consent',
        'Google|.glue-cookie-notification-bar|.glue-cookie-notification-bar__reject',
        'Osano|.osano-cm-dialog|.osano-cm-denyAll,.osano-cm-deny',
        'CookieYes|.cky-consent-container,.cky-modal,#cky-consent|[data-cky-tag=reject-button],#cky-btn-reject',
        'CookieYes|#cookie-law-info-bar|#cookie_action_close_header_reject',
        'Complianz|.cmplz-cookiebanner|.cmplz-deny',
        'Iubenda|#iubenda-cs-banner|.iubenda-cs-reject-btn',
        'Klaro|.klaro .cookie-notice,.klaro .cookie-modal|.cn-decline,.cm-btn-decline',
        'Borlabs|#BorlabsCookieBox,.brlbs-cmpnt-dialog|a[data-cookie-refuse],.brlbs-btn-accept-only-essential',
        'Cookie Information|#coiOverlay,#coiConsentBanner|#declineButton,.coi-banner__decline',
        'CookieFirst|[data-cookiefirst-widget]|[data-cookiefirst-action=reject]',
        'Cookie Script|#cookiescript_injected|#cookiescript_reject',
        'Termly|#termly-code-snippet-support [data-termly-part=consent-banner]|[data-tid=banner-decline]',
        'tarteaucitron|#tarteaucitronAlertBig|#tarteaucitronAllDenied2',
        'CookieConsent|#cc-main .cm,#cc-main .pm|[data-role=necessary]',
        'CookieConsent|.cc-window|.cc-deny',
        'HubSpot|#hs-eu-cookie-confirmation|#hs-eu-decline-button',
        'Shopify|#shopify-pc__banner|#shopify-pc__banner__btn-decline',
        'Civic|#ccc-notify,#ccc-module|.ccc-reject-button',
        'CookieHub|.ch2-dialog|.ch2-deny-all-btn',
        'Ketch|#lanyard_root [role=dialog],#ketch-banner|button',
        'Wix|[data-hook=ccsu-banner-wrapper],[data-hook=consent-banner-root]|[data-hook=ccsu-banner-decline-all],[data-hook=consent-banner-decline-all-button]',
        'Amazon|#sp-cc|#sp-cc-rejectall-link',
        'GOV.UK|#global-cookie-message|button[data-reject-cookies]|www.gov.uk'
    ].map(function (s) {
        return s.split('|');
    }).filter(function (k) {
        return !k[3] || k[3].split(',').indexOf(location.hostname) >= 0;
    });

    /*
     * The complete texts that reject.  Sites also use the button of a provider
     * for a subscription, and then it has a different text.
     */
    var REJECT = new Set([
        "reject|reject all|reject cookies|reject all cookies|i reject|i reject all|reject and close|reject all and close|reject optional|reject optional cookies|reject all optional cookies|reject additional cookies|reject non essential|reject non essential cookies|reject all non essential cookies|reject unnecessary cookies",
        "decline|decline all|decline cookies|decline all cookies|decline and close|i decline|decline optional cookies|refuse|refuse all|refuse cookies|refuse all cookies|deny|deny all|deny cookies|deny all cookies|disagree|i disagree|disagree and close|disagree to all",
        "do not accept|don't accept|i do not accept|i don't accept|do not agree|i do not agree|i don't agree|do not consent|don't consent|i do not consent|i don't consent|continue without accepting|continue without agreeing|continue without consent|continue without consenting",
        "only necessary|necessary only|only necessary cookies|necessary cookies only|use necessary cookies only|use only necessary cookies|accept only necessary|accept only necessary cookies|accept necessary cookies only|allow only necessary cookies|strictly necessary only|strictly necessary cookies only|only strictly necessary cookies",
        "only essential|essential only|only essential cookies|essential cookies only|use essential cookies only|use only essential cookies|accept only essential|accept only essential cookies|accept essential cookies only|only required|required only|only required cookies|required cookies only",
        "ablehnen|alle ablehnen|alles ablehnen|cookies ablehnen|alle cookies ablehnen|optionale ablehnen|optionale cookies ablehnen|ablehnen und schließen|alle ablehnen und schließen|ich lehne ab|nicht akzeptieren|nicht zustimmen|nicht einverstanden|verweigern|alle verweigern|weiter ohne einwilligung|ohne einwilligung fortfahren|weiter ohne zustimmung|ohne zustimmung fortfahren",
        "nur notwendige|nur notwendige cookies|nur notwendige akzeptieren|nur notwendige cookies akzeptieren|nur notwendige cookies verwenden|nur notwendige cookies zulassen|nur technisch notwendige|nur technisch notwendige cookies|nur erforderliche|nur erforderliche cookies|nur essenzielle|nur essenzielle cookies|nur essenzielle cookies akzeptieren",
        "refuser|tout refuser|refuser tout|je refuse|tout refuser et fermer|tout refuser et continuer|refuser les cookies|refuser tous les cookies|continuer sans accepter|je n'accepte pas|ne pas accepter|tout interdire|interdire tous les cookies|uniquement les cookies nécessaires|cookies nécessaires uniquement|accepter uniquement les cookies nécessaires",
        "rechazar|rechazar todo|rechazar todas|rechazarlas todas|rechazar cookies|rechazar las cookies|rechazar todas las cookies|rechazar y cerrar|denegar|denegar todo|denegar todas|no acepto|no aceptar|continuar sin aceptar|solo necesarias|solo las necesarias|solo cookies necesarias|solo las cookies necesarias|rebutjar|rebutja|rebutjar tot|rebutja-ho tot|rebutjar-ho tot|rebutjar totes",
        "rejeitar|rejeitar tudo|rejeitar todos|rejeitar todas|rejeitar cookies|rejeitar os cookies|rejeitar todos os cookies|rejeitar todas as cookies|rejeitar e fechar|recusar|recusar tudo|recusar todos|recusar todas|não aceito|não aceitar|continuar sem aceitar|apenas necessários|apenas cookies necessários|apenas os necessários|somente necessários|somente cookies necessários",
        "rifiuta|rifiuto|rifiutare|rifiuta tutto|rifiuta tutti|rifiuta i cookie|rifiuta tutti i cookie|rifiuta e chiudi|nega|nega tutti|non accetto|non accettare|continua senza accettare|solo necessari|solo i necessari|solo cookie necessari|solo i cookie necessari|usa solo i cookie necessari|solo cookie tecnici",
        "weigeren|alles weigeren|alle weigeren|weiger|weiger alles|cookies weigeren|alle cookies weigeren|afwijzen|alles afwijzen|alle afwijzen|alle cookies afwijzen|niet accepteren|niet akkoord|doorgaan zonder accepteren|doorgaan zonder te accepteren|alleen noodzakelijk|alleen noodzakelijke|alleen noodzakelijke cookies|enkel noodzakelijke cookies",
        "afvis|afvis alle|afvis alle cookies|kun nødvendige|kun nødvendige cookies|tillad kun nødvendige cookies|avvis|avvis alle|avslå|avslå alle|avvis alle informasjonskapsler|bare nødvendige|avvisa|avvisa alla|avvisa alla cookies|avvisa alla kakor|neka|neka alla|neka alla cookies|avböj|avböj alla|endast nödvändiga|endast nödvändiga cookies|endast nödvändiga kakor",
        "hylkää|hylkää kaikki|hylkää kaikki evästeet|kiellä|kiellä kaikki|vain välttämättömät|vain välttämättömät evästeet|keeldu|keeldu kõigist|noraidīt|noraidīt visu|noraidīt visas|noraidīt visus|atmesti|atmesti viską|atmesti visus",
        "odrzuć|odrzuć wszystko|odrzuć wszystkie|odrzuć wszystkie pliki cookie|odmów|odmawiam|nie zgadzam się|tylko niezbędne|tylko niezbędne pliki cookie|odmítnout|odmítnout vše|odmítnout všechny|odmítnout všechny cookies|pouze nezbytné|jen nezbytné|pouze nezbytné cookies|odmietnuť|odmietnuť všetko|odmietnuť všetky|zamietnuť všetko",
        "elutasítás|elutasítom|az összes elutasítása|összes elutasítása|az összes elvetése|respinge|respinge tot|respinge toate|respingeți tot|respingeți toate|refuz|odbij|odbij sve|odbaci|odbaci sve|zavrni|zavrni vse|reddet|tümünü reddet|hepsini reddet",
        "απόρριψη|απόρριψη όλων|отхвърляне|отхвърляне на всички|отхвърли всички|отклонить|отклонить все|отклонить все файлы cookie|відхилити|відхилити все|відхилити всі"
    ].join('|').split('|').map(plain));
    /* a window with a price or an offer is for the user */
    var SELLS = /[€£$¥₴₺₽₹]|\beuros?\b|\b(eur|usd|gbp|chf|sek|nok|dkk|pln|czk|huf|ron|bgn)\b|dollar|\d\s?(kr|kč|zł|ft\b|lei|лв)|subscri|suscri|subscre|abonn|abbon|\babos?\b|prenum|předpl|assinar|assinatura|assine|\bpay\b|bezahl|payer|payant|pagar|pagam|betal|zapłac|zapłać|platit|premium|\bpur\b|ad.free|werbefrei|sans pub|senza pubbl|sin publi|sem publi/;

    function getter(p, k) {
        var g = Object.getOwnPropertyDescriptor(p, k).get;
        return function (n) {
            return g.call(n);
        };
    }
    /* a page can replace the properties of a document or a form */
    var E = Element.prototype;
    var parent = getter(Node.prototype, 'parentNode');
    var base = getter(Node.prototype, 'baseURI');
    var words = getter(HTMLElement.prototype, 'innerText');
    var shadow = getter(E, 'shadowRoot');
    var slot = getter(E, 'assignedSlot');

    var stop = false;
    var timer = 0;
    var changed = true;         /* the page is different from the last look */
    var now = null;             /* the provider that we answered */
    var until = 0;              /* the next press is not before this */
    var presses = 0;
    var target = null;          /* the window that sight looks at */
    var watcher = new MutationObserver(function () {
        changed = true;
        later(0);
    });
    /* a frame can be out of the window of the browser; a button can be below
     * the edge of a long window */
    var sight = new IntersectionObserver(function (l) {
        var p = pick();
        if (!stop && p && p.w === target && l.pop().isIntersecting) {
            press(p);
        }
    });

    function all(n, s) {
        var p = n === document ? Document.prototype : n instanceof ShadowRoot ? ShadowRoot.prototype : E;
        return Array.from(p.querySelectorAll.call(n, s));
    }
    function plain(s) {
        return s.toLowerCase().normalize('NFC').replace(/[^\p{L}\p{N}]+/gu, ' ').trim();
    }
    /* the text that the user sees */
    function label(e) {
        return plain(e instanceof HTMLInputElement ? e.value : e instanceof HTMLElement ? words(e) : '');
    }
    function visible(e) {
        var r = E.getBoundingClientRect.call(e);
        return r.width > 0 && r.height > 0 && getComputedStyle(e).visibility == 'visible' && (!e.checkVisibility || E.checkVisibility.call(e, {opacityProperty: true, checkOpacity: true}));
    }

    function address(e, k) {
        try {
            return new URL(E.getAttribute.call(e, k) || '', base(e));
        } catch (x) {
            return null;
        }
    }
    /* does this element send a form to a different host? */
    function submits(e) {
        var f = e instanceof HTMLButtonElement || e instanceof HTMLInputElement ? e.form : null;
        var u;
        if (!f || !/^(submit|image)$/.test(e.type)) {
            return false;
        }
        u = E.hasAttribute.call(e, 'formaction') ? address(e, 'formaction') : E.hasAttribute.call(f, 'action') ? address(f, 'action') : location;
        return !u || u.origin !== location.origin;
    }
    /* does a link go to a different page? */
    function follows(e) {
        var u = E.matches.call(e, 'a[href],area[href]') ? address(e, 'href') : location;
        return !u || (u.protocol != 'javascript:' && u.href.split('#')[0] !== location.href.split('#')[0]);
    }
    /* does a click leave the page?  Look at its complete path */
    function leaves(e) {
        for (; e; e = slot(e) || parent(e)) {
            e = e instanceof ShadowRoot ? e.host : e;
            if (!(e instanceof Element)) {
                return false;
            }
            if (follows(e) || submits(e)) {
                return true;
            }
        }
        return false;
    }

    function roots() {
        return [document].concat(all(document, SHADOW).map(shadow).filter(Boolean));
    }
    /* the visible windows of a provider */
    function shown(k) {
        return roots().flatMap(function (r) {
            return all(r, k[1]).filter(visible);
        });
    }
    /* a button that rejects, its window and its provider */
    function pick() {
        var b, w;
        var k = KNOWN.find(function (k) {
            w = shown(k).find(function (w) {
                b = all(w, k[2]).find(function (e) {
                    return visible(e) && REJECT.has(label(e)) && !leaves(e);
                });
                return b && !SELLS.test(words(w).toLowerCase());
            });
            return w;
        });
        return k ? {k: k, b: b, w: w} : null;
    }

    function end() {
        stop = true;
        watcher.disconnect();
        sight.disconnect();
    }
    function press(p) {
        if (presses++ >= PRESSES || !window.xt_consent(location.hostname)) {
            return end();
        }
        sight.disconnect();
        target = null;
        now = p.k;
        until = performance.now() + RETRY;
        window.xt_report('c');
        HTMLElement.prototype.click.call(p.b);
    }
    function look() {
        var p;
        if (now && !shown(now).length) {
            return end();
        }
        if (performance.now() < until) {
            return;
        }
        p = pick();
        if (p && p.w !== target) {
            sight.disconnect();
            target = p.w;
            sight.observe(target);
        }
    }
    function tick() {
        var t = performance.now();
        timer = 0;
        if (stop) {
            return;
        }
        if (t > END) {
            return end();
        }
        /* one more look after the last change, for a window that fades in */
        if (changed || now || t < 10000) {
            changed = false;
            look();
        }
        /* use only a small part of the processor */
        later(10 * (performance.now() - t));
    }
    function later(least) {
        if (!timer && !stop) {
            timer = setTimeout(tick, Math.max(least, performance.now() < 15000 ? STEP : 1000));
        }
    }

    if (typeof window.xt_consent != 'function') {
        return;
    }
    /* a window that comes after this can be the wish of the user */
    ['mousedown', 'keydown', 'wheel', 'touchstart'].forEach(function (t) {
        window.addEventListener(t, function (e) {
            if (e.isTrusted) {
                window.xt_used();
            }
        }, {capture: true, passive: true});
    });
    if (!/^https?:$/.test(location.protocol) || !window.xt_consent('')) {
        return;
    }
    watcher.observe(document, {subtree: true, childList: true, attributes: true, attributeFilter: ['class', 'style', 'hidden', 'open']});
    later(0);
})();
