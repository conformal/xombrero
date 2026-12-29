/*
 * Answer the question of a page about cookies with "reject".  The script runs
 * in the isolated world of all frames.  It presses a button only inside of a
 * window about cookies, and a few times for each page.  A page can't reach the
 * script, but it can see that no person made the click (isTrusted is false).
 *
 * KNOWN has the windows of the common providers.  In all others, the complete
 * text of the button must be in REJECT, and the window must ask about cookies.
 * A window that stays is better than a wrong click.  The projects autoconsent
 * and Consent-O-Matic show which providers exist and what their windows need.
 *
 * The merge helper joins all lines and removes the spaces beside the
 * operators, also in a string.
 */
(function () {
    var STEP = 150;             /* ms between two looks */
    var RETRY = 2000;           /* the button had no effect */
    var PRESSES = 3;
    var END = 60000;            /* after this the user is alone */
    var BUTTON = 'button,a,input[type=button],input[type=submit],[role=button],[class*=btn],[class*=button],[class*=Button]';

    /*
     * name|window|reject.  If there is no such button, also settings|switches|
     * save: open the settings, switch all off and save them.
     */
    var KNOWN = [
        'OneTrust|#onetrust-banner-sdk,#onetrust-pc-sdk|#onetrust-reject-all-handler,.ot-pc-refuse-all-handler||#onetrust-pc-sdk input.category-switch-handler|#onetrust-pc-sdk .save-preference-btn-handler',
        'Cookiebot|#CybotCookiebotDialog|#CybotCookiebotDialogBodyButtonDecline,#CybotCookiebotDialogBodyLevelButtonLevelOptinDeclineAll||#CybotCookiebotDialog input[type=checkbox]|#CybotCookiebotDialogBodyLevelButtonLevelOptinAllowallSelection',
        'Didomi|#didomi-notice,#didomi-popup|#didomi-notice-disagree-button,.didomi-continue-without-agreeing',
        'Usercentrics|[data-testid=uc-default-wall],[data-testid=uc-default-banner],[data-testid=uc-container],#uc-main-dialog,#uc-banner-modal|[data-testid=uc-deny-all-button],[data-action-type=deny],.uc-btn-deny-banner,#uc-btn-deny-banner',
        'Quantcast|#qc-cmp2-ui|#disagree-btn',
        'TrustArc|#truste-consent-track,#trustarc-banner-overlay,.trustarc-banner-container|#truste-consent-required,.trustarc-declineall-btn,.rejectAll',
        'Sourcepoint|.message:has(.sp_choice_type_11,.sp_choice_type_12,.sp_choice_type_ACCEPT_ALL)|.sp_choice_type_13,.sp_choice_type_REJECT_ALL',
        'consentmanager|#cmpbox|.cmpboxbtnno',
        'Google|#CXQnmb,#xe7COe|#W0wltc',
        'Google|form[action*="//consent."]:has([name=set_eom][value=true])|button,input[type=submit]',
        'Google|ytd-consent-bump-v2-lightbox tp-yt-paper-dialog',
        'Google|.fc-consent-root .fc-dialog-container|.fc-cta-do-not-consent|.fc-cta-manage-options|.fc-preference-consent,.fc-preference-legitimate-interest|.fc-confirm-choices',
        'Google|.glue-cookie-notification-bar|.glue-cookie-notification-bar__reject',
        'Osano|.osano-cm-dialog|.osano-cm-denyAll,.osano-cm-deny',
        'CookieYes|.cky-consent-container,.cky-modal,#cky-consent|[data-cky-tag=reject-button],#cky-btn-reject',
        'CookieYes|#cookie-law-info-bar|#cookie_action_close_header_reject',
        'Complianz|.cmplz-cookiebanner|.cmplz-deny',
        'Iubenda|#iubenda-cs-banner|.iubenda-cs-reject-btn',
        'Klaro|.klaro .cookie-notice,.klaro .cookie-modal|.cn-decline,.cm-btn-decline',
        'Borlabs|#BorlabsCookieBox,.brlbs-cmpnt-dialog|a[data-cookie-refuse],.brlbs-btn-accept-only-essential',
        'Axeptio|.axeptio_widget|#axeptio_btn_dismiss,.ax-discardButton',
        'Cookie Information|#coiOverlay,#coiConsentBanner|#declineButton,.coi-banner__decline',
        'CookieFirst|[data-cookiefirst-widget]|[data-cookiefirst-action=reject]',
        'Cookie Script|#cookiescript_injected|#cookiescript_reject||#cookiescript_injected input[type=checkbox]|#cookiescript_save',
        'Termly|#termly-code-snippet-support [data-termly-part=consent-banner]|[data-tid=banner-decline]',
        'tarteaucitron|#tarteaucitronAlertBig|#tarteaucitronAllDenied2',
        'CookieConsent|#cc-main .cm,#cc-main .pm|[data-role=necessary]',
        'CookieConsent|.cc-window|.cc-deny',
        'HubSpot|#hs-eu-cookie-confirmation|#hs-eu-decline-button',
        'Shopify|#shopify-pc__banner|#shopify-pc__banner__btn-decline',
        'Civic|#ccc-notify,#ccc-module|.ccc-reject-button',
        'CookieHub|.ch2-dialog|.ch2-deny-all-btn',
        'Ketch|#lanyard_root [role=dialog],#ketch-banner',
        'Commanders Act|#tc-privacy-wrapper>[id$=_tc_privacy]',
        'AppConsent|#appconsent',
        'Wix|[data-hook=ccsu-banner-wrapper],[data-hook=consent-banner-root]|[data-hook=ccsu-banner-decline-all],[data-hook=consent-banner-decline-all-button]',
        'Amazon|#sp-cc|#sp-cc-rejectall-link'
    ].map(function (s) {
        return s.split('|');
    });

    /* the words of a button without accents, spaces and signs */
    var REJECT = new RegExp('^(?:' + [
        '(i)?(reject|decline|refuse|deny|disallow|disagree|donotaccept|dontaccept|donotconsent|dontconsent|donotagree|dontagree|donotallow|dontallow)(to)?(all|them|optional|additional|other|unnecessary|nonessential|nonnecessary|cookies|tracking)*(and)?(close|continue)?',
        'nothanks|(continue|proceed)without(accepting|agreeing|consent|consenting)',
        '((use|accept|allow|keep)?only(strictly)?(necessary|essential|required)|onlyallow(strictly)?(necessary|essential|required)|(use|accept|allow|keep)?(strictly)?(necessary|essential|required)(cookies)?only)(cookies)?',
        '(ich)?(alle|alles|optionale|optionalen|nichtnotwendige|cookies)*(ablehnen|verweigern|lehneab|lehnealleab)(und)?(schließen|schliessen|weiter|fortfahren)?|nicht(akzeptieren|zustimmen|einverstanden)|neindanke',
        '(nur|ausschließlich)(technisch|unbedingt)?(notwendige|erforderliche|essenzielle|essentielle|funktionale)(cookies)?(akzeptieren|zulassen|erlauben|verwenden|annehmen)?|(weiter|fortfahren)?ohne(einwilligung|zustimmung|zustimmen|akzeptieren|zuakzeptieren)(weiter|fortfahren|weitersurfen)?',
        '(je)?(tout|toutes)?refuser?(tout|toutes|tous|les|cookies|optionnels)*(et)?(fermer|continuer)?|(continuer|poursuivre)sans(accepter|consentir)|(je)?(naccepte|nacceptez)pas|nonmerci',
        '(accepter|autoriser)?(uniquement|seulement)(les)?(cookies)?(strictement)?(necessaires|essentiels)|(les)?(cookies)?(strictement)?(necessaires|essentiels)(uniquement|seulement)',
        '(rechaz|rejeit|recus|rebutj|deneg|neg)(ar|o|a)(l|las|los|les|os|as|todo|todos|todas|tudo|totes|tot|opcionales|opcionais|cookies|galetes)*(y|e)?(cerrar|fechar|continuar)?|(no|nao)(acept|aceit)(ar|o)(cookies)?|(continuar|seguir)(sin|sem|sense)(aceptar|aceitar|consentir|concordar|acceptar)|nogracias',
        '((acept|aceit|permit|utiliz|us)(ar|ir))?(solo|unicamente|solamente|apenas|so|somente|nomes)(las|los|os|as|les)?(cookies)?(estritamente|estrictamente)?(necesarias|necessarios|necessarias|necessaries|esenciales|essenciais|tecnicas|obligatorias|obrigatorios)(cookies)?',
        '(rifiut|neg)(a|o|are)(tutti|tutto|i|cookie|opzionali)*(e)?(chiudi|continua)?|continu(a|are)senza(accettare|consenso)|nonaccett(o|are)|nograzie',
        '(usa|accetta|consenti|accettare)?(solo|soltanto)(i)?(cookie)?(strettamente)?(necessari|tecnici|essenziali)',
        '(ik)?(alles|alle|optionele|cookies)*(weigeren|weiger|afwijzen|nietaccepteren|nietakkoord)(alles|alle|cookies)*|(doorgaan|verdergaan|verder|gaverder)zonder(te)?(accepteren|toestemming)|neebedankt',
        '(accepteer)?(alleen|enkel)(de)?(strikt)?(noodzakelijke|functionele|essentiele)(cookies)?(accepteren|toestaan)?',
        '(jag|jeg)?(afvis|avvis|avsla|avvisa|avbojer|neka)(alle|alla|alt|allt|valgfrie|valfria|ikkenødvendige|cookies|kakor|informasjonskapsler)*|nejtak|neitakk|nejtack',
        '(tillad|tillat|accepter|aksepter|godta|godkann|acceptera|brug|bruk|anvand)?(kun|bare|bara|endast)(de|strengt|strikt)*(nødvendige|nodvandiga)(cookies|kakor|informasjonskapsler)?',
        '(hylkaa|kiella|enhyvaksy)(kaikki|valinnaiset|muut|evasteet)*|(salli|hyvaksy|kayta)?vain(valttamattomat|pakolliset)(evasteet)?',
        '(odrzuc|odrzucam|odmow|odmawiam|nieakceptuje|niezgadzamsie)(wszystkie|wszystko|opcjonalne|pliki|cookies|cookie)*|(akceptuj|akceptuje|zaakceptuj)?tylko(niezbedne|wymagane|konieczne)(pliki|cookies|cookie)*|kontynuujbez(akceptacji|zgody)',
        '(odmitnout|odmitam|odmitnoutvse|odmietnut|zamietnut|nesouhlasim|nesuhlasim)(vse|vsechny|vsechno|vsetko|vsetky|volitelne|cookies)*|(povolit|prijmout|prijat)?(pouze|jen|iba|len)(nezbytne|nutne|nevyhnutne|potrebne|technicke)(nutne)?(cookies)?|pokracovatbez(souhlasu|prijeti|suhlasu)',
        '(az)?(osszes|mindet|mindent|mind|cookie|cookiek|suti|sutik)*(elutasitasa|elutasitas|elutasitom|elutasit)|csaka?(feltetlenul)?(szukseges|szuksegesek|szuksegeseket)(sutik|cookiek|sutiket)?(elfogadasa|engedelyezese)?',
        '(respinge|respingeti|resping|refuz|refuza)(toate|tot|cookieurile|modulelecookie|cookies)*|(accept|accepta)?(doar|numai)(cele)?(cookieurile)?(strict)?(necesare|esentiale)',
        '(odbij|odbaci|odbijam|zavrni|zavrnem)(sve|vse|kolacice|piskotke|cookies)*|(prihvati|sprejmi|dopusti)?samo(nuzne|nuzni|neophodne|nujne|nujni|obavezne)(kolacice|piskotke)?',
        '(noraidit|atmesti|keeldu|keeldun)(visas|visus|koigist)?|(tumunu|hepsini|tumcerezleri)?reddet',
        '(απορριψη|απορριπτω|αρνηση)(ολων|των|cookies)*|(αποδοχη)?μονο(των|τα)?(απολυτως)?(απαραιτητα|απαραιτητων|αναγκαια)(cookies)?|(δεναποδεχομαι|δενσυμφωνω)|συνεχειαχωριςαποδοχη',
        '(отказ|отказвам|отхвърли|отхвърляне|отхвърлям|отклони|отклонить|отказаться|відхилити|відмовитися)(на|от|від|всички|все|всіх|всех|cookies|бисквитки)*|(само|только|лише|тільки)(необходимите|необходими|необходимые|необхідні)(cookies|бисквитки)?'
    ].join('|') + ')$');

    /* a window about cookies has a word from each of these */
    var COOKIE = /cookie|kakor|galetes|informasjonskapsler|evaste|kolacic|piskot|\bsuti|slapuk|sikdat|kupsis|ciastecz|бисквит|куки|cerez/;
    var ABOUT = /priva|consen|person|partner|parceir|socios|track|trace|analy|analis|polic|politi|polit|richtlin|datenschutz|einwillig|necess|neces|essen|notwend|nodvand|nødvend|noodzak|toestem|tietosuoj|απορρητ|поверит|konfiden/;
    /* and none about money or the age of the user */
    var PRICE = /[€£$]\s?\d|\d\s?(€|£|\$|zł|(eur|euros?|kr|chf)\b)|\b18\s?(\+|years|jahre|ans\b|anni|anos|lat\b)/;
    var MONEY = /subscri|suscri|subscre|abonn|abbon|prenum|assinar|assinatura|assine|\bpay|bezahl|payer|payant|pagar|pagam|betal|zaplac/;
    var ADULT = /adult|volljahrig|minderjahrig|erwachsen|majeur|mineur|mayor(es)? de edad|maior(es)? de idade|maggiorenn|minorenn|volwassen|legal age|your age|newsletter/;
    /* an acceptance, anywhere in the words of a button that is not in REJECT */
    var ACCEPT = new RegExp([
        '^(ok|okay|yes|si|sim|oui|ja|da|tak|ano|igen|nai|evet|continue|continuer|continuar|continua|weiter|gotit|understood|verstanden|compris|entendido|hocapito|begrepen)$|(^|yes)ok',
        'accept|(?<!dis)agree|(?<!dis)allow|consent|permit|enable|approve',
        'akzept|zustimm|stimme|einverst|erlaub|zulass|annehm|aktivier|autoris|activer|dac+ord|acept|aceit|concord|autoriz|accett|acconsent|consenti|permett',
        'akkoord|accepteer|toesta|godk|godt|tillad|tillat|aksept|samtyk|samtyck|hyvak|salli|akcept|zgadzam|zezw|zgod|prijmout|prijim|prijat|souhlas|suhlas|povol',
        'elfogad|engedely|hozzajar|acord|permite|prihva|sprejm|dopust|dovoli|strinja|slazem|piekrit|atlaut|sutink|leisti|noustu|luba|kabul|izinver',
        'αποδοχ|αποδεχ|συμφων|επιτρ|прием|приим|принят|принима|съглас|соглас|согласен|приин|погодж|дозвол|разреш'
    ].join('|'));
    var EACH = /(?<!dis)all(?!ow)|to[ud][st]|tod[oa]|tudo|tutt|wszyst|vse|vsech|vsetk|kaikki|toate|sve|osszes|mind|ολ|вс[иеі]/;
    /* these are more than "decline", which is also for other questions */
    var STRONG = /necess|neces|essen|required|notwend|erforder|noodz|functione|nødvend|nodvand|valttam|pakoll|niezb|wymag|nezbyt|nutne|nevyhn|szukseg|απαραιτ|αναγκ|необх|without|ohne|sans(?!k)|continuarsin|continuarsem|senza|zonder/;
    var TOPIC = /privacy|privacid|privatsph|datenschutz|vie privee|donnees perso|datos perso|dados pesso|dati perso|consent|personvern|privatliv|integritet|prywatnos|soukrom|sukrom|tietosuoj|adatved|confiden|απορρητ|поверит|конфиден/;
    var USE = /\bus(e|es|ing|a|amos|ando|iamo|o)\b|utili[sz]|verwend|nutz|einsetz|gebruik|plaats|brug|bruk|anvand|kaytt|stosuj|uzyw|wykorzyst|korzyst|pouziv|hasznal|folos|korist|uporab|kasuta|izmanto|naudoj|kullan|store|speicher|accept|consent|allow|akzept|zustimm|einwillig|acept|aceit|accett|toestem|χρησιμοποι|използв|использ|викорис/;

    function getter(p, k) {
        var g = Object.getOwnPropertyDescriptor(p, k).get;
        return function (n) {
            return g.call(n);
        };
    }
    /* a page can replace the properties of a document or a form */
    var E = Element.prototype;
    var D = Document.prototype;
    var N = Node.prototype;
    var parent = getter(N, 'parentNode');
    var live = getter(N, 'isConnected');
    var content = getter(N, 'textContent');
    var words = getter(HTMLElement.prototype, 'innerText');
    var body = getter(D, 'body');
    var html = getter(D, 'documentElement');
    var shadow = getter(E, 'shadowRoot');
    var slot = getter(E, 'assignedSlot');
    var base = getter(N, 'baseURI');

    var framed = window.parent !== window;
    var watcher = null;
    var timer = 0;
    var changed = true;         /* the page is different from the last look */
    var stop = false;
    var now = null;             /* the window that we answered */
    var presses = 0;
    var loaded = 0;
    var told = false;
    var seen = 0;               /* the first look at a known window */
    var input = -1e9;           /* the last click or key of the user */

    function all(n, s) {
        var p = n === document ? D : n instanceof ShadowRoot ? ShadowRoot.prototype : E;
        return s ? Array.from(p.querySelectorAll.call(n, s)) : [];
    }
    function plain(s) {
        return String(s || '').toLowerCase().normalize('NFD').replace(/\p{M}/gu, '');
    }
    function text(e) {
        return plain(e instanceof HTMLElement ? words(e) : '');
    }
    function letters(s) {
        return plain(s).replace(/[\s\p{P}\p{Sm}\p{So}\u200b]/gu, '');
    }
    function label(e) {
        var s = content(e).trim() || (e instanceof HTMLInputElement ? e.value : E.getAttribute.call(e, 'aria-label')) || '';
        return s.length > 100 ? '' : letters(s);
    }
    function visible(e) {
        var r = E.getBoundingClientRect.call(e);
        return r.width > 0 && r.height > 0 && getComputedStyle(e).visibility == 'visible' && (!e.checkVisibility || E.checkVisibility.call(e, {opacityProperty: true, checkOpacity: true}));
    }
    function above(e) {
        e = parent(e);
        return e instanceof ShadowRoot ? e.host : e instanceof Element ? e : null;
    }
    /* the ad blocker hides the window, but the page still waits for an answer */
    function locked(e) {
        return input < 0 && getComputedStyle(e).display == 'none' && e.style.display != 'none' && [html(document), body(document)].some(function (n) {
            return getComputedStyle(n).overflowY == 'hidden';
        });
    }

    /* the document and the open shadow roots near its top */
    function roots() {
        var l = [document];
        var i;
        function add(e) {
            var s = shadow(e);
            if (s && l.length < 50) {
                l.push(s);
            }
        }
        all(document, 'body>*,body>*>*,body>*>*>*').forEach(add);
        for (i = 1; i < l.length; i++) {
            all(l[i], '*').slice(0, 500).forEach(add);
        }
        return l;
    }

    /* the next element on the path of a click */
    function next(e) {
        return slot(e) || above(e);
    }
    function address(e, k) {
        try {
            return new URL(E.getAttribute.call(e, k) || '', base(document));
        } catch (x) {
            return null;
        }
    }
    /* does a click on this element send a form to a different site? */
    function submits(e) {
        var f = e instanceof HTMLButtonElement || e instanceof HTMLInputElement ? e.form : null;
        var u;
        if (!f || !/^(submit|image)$/.test(e.type)) {
            return false;
        }
        u = E.hasAttribute.call(e, 'formaction') ? address(e, 'formaction') : E.hasAttribute.call(f, 'action') ? address(f, 'action') : location;
        /* the windows of Google save the answer at a host for this */
        return !u || (u.origin !== location.origin && !/^https:\/\/consent\.(google|youtube)\.[a-z]+(\.[a-z]+)?$/.test(u.origin));
    }
    /* does a link go to a different page? */
    function follows(e) {
        var u;
        if (!/^(a|area)$/i.test(e.localName) || (!E.hasAttribute.call(e, 'href') && !E.hasAttribute.call(e, 'xlink:href'))) {
            return false;
        }
        u = E.hasAttribute.call(e, 'href') && address(e, 'href');
        return !u || (u.protocol != 'javascript:' && u.href.split('#')[0] !== location.href.split('#')[0]);
    }
    /* does a click leave the page?  Look at its complete path */
    function leaves(e) {
        for (; e; e = next(e)) {
            if (follows(e) || submits(e) || (e instanceof HTMLLabelElement && e.control && submits(e.control))) {
                return true;
            }
        }
        return false;
    }
    /*
     * A closed shadow root on the path can hide a link.  Only these elements
     * need more than the script of the page.
     */
    function click(e) {
        var b = E.closest.call(e, 'button,input');
        function hold(ev) {
            ev.preventDefault();
        }
        if (!(b && (b.form || /^(checkbox|radio)$/.test(b.type))) && !E.closest.call(e, 'a[href^="javascript:" i],label')) {
            window.addEventListener('click', hold, true);
        }
        HTMLElement.prototype.click.call(e);
        window.removeEventListener('click', hold, true);
    }
    /* does one of the texts of this button accept? */
    function accepts(e) {
        return [content(e), e instanceof HTMLInputElement ? e.value : '', E.getAttribute.call(e, 'aria-label'), E.getAttribute.call(e, 'title')].some(function (s) {
            s = letters(s);
            return !REJECT.test(s) && ACCEPT.test(s);
        });
    }
    /* the inner one of the buttons with a text that rejects */
    function rejects(n) {
        return all(n, BUTTON).filter(function (e) {
            return REJECT.test(label(e)) && visible(e);
        }).filter(function (e, i, l) {
            return !l.some(function (x) {
                return x !== e && e.contains(x);
            });
        });
    }
    /* a window that sells something, or asks for the age, is for the user */
    function sells(w) {
        return PRICE.test(text(w)) || all(w, BUTTON).some(function (e) {
            var s = text(e);
            return s.length < 80 && MONEY.test(s);
        });
    }

    function report(what) {
        window.xt_report('c ' + what);
    }
    function end(what) {
        stop = true;
        if (watcher) {
            watcher.disconnect();
        }
        if (what) {
            report(what);
        }
    }
    function press(b, w, root, k, opens) {
        /* the user opened this window */
        if (!now && performance.now() - input < RETRY) {
            return end();
        }
        if (!window.xt_consent(presses ? '' : location.hostname) || presses++ >= PRESSES) {
            return end('left');
        }
        now = {w: w, root: root, k: k, until: performance.now() + (k && opens ? 500 : RETRY)};
        report('press');
        click(b);
    }

    /* the window of a known provider; returns false if we can't answer it */
    function known(k, root, w) {
        /* only the elements of the provider */
        function own(i) {
            return all(root, k[1]).reduce(function (l, n) {
                return l.concat(all(n, k[i]));
            }, []).filter(function (e) {
                return label(e) && !leaves(e);
            });
        }
        var no = own(2).filter(function (e) {
            return !accepts(e);
        });
        var b = no.find(visible) || rejects(w).find(function (e) {
            return !leaves(e) && !accepts(e);
        }) || no[0];
        /* "allow the selection" is good after all is off, "allow all" is not */
        var save = own(5).find(function (e) {
            return !accepts(e) || !EACH.test(label(e));
        });
        var opens = !b && !save && own(3).find(function (e) {
            return !accepts(e);
        });
        b = b || save || opens;
        if (!b) {
            /* nobody has to wait for a window that only the user can answer */
            seen = seen || performance.now();
            if (!told && performance.now() - seen > RETRY) {
                told = true;
                report('left');
            }
            return false;
        }
        if (sells(w)) {
            end('pay');
            return true;
        }
        if (b === save) {
            all(root, k[4]).forEach(function (e) {
                if (e.checked && !e.disabled) {
                    click(e);
                }
            });
        }
        press(b, w, root, k, opens);
        return true;
    }
    /*
     * The visible blocks of text in a window, without its buttons, its footer
     * and the blocks that are mostly links.
     */
    function blocks(w) {
        var i = D.createTreeWalker.call(document, w, NodeFilter.SHOW_TEXT);
        var l = [];
        var last = null;
        var t;
        var p;
        var x;
        while (i.nextNode()) {
            t = plain(content(i.currentNode));
            p = parent(i.currentNode);
            x = E.closest.call(p, 'button,[role=button],footer,[role=contentinfo],[class*=footer],[class*=Footer],nav,label,script,style');
            if (!t.trim() || !visible(p) || (x && x !== w && N.contains.call(w, x))) {
                continue;
            }
            x = E.closest.call(p, 'a') ? 0 : t.trim().length;
            while (p !== w && /^(inline|contents)$/.test(getComputedStyle(p).display)) {
                p = parent(p);
            }
            if (p !== last) {
                l.push({s: '', own: 0});
                last = p;
            }
            p = l[l.length - 1];
            p.s += t;
            p.own += x;
        }
        return l.filter(function (o) {
            return o.own * 2 > o.s.trim().length;
        }).map(function (o) {
            return o.s;
        });
    }
    /*
     * Is the question of this window about cookies?  Words about cookies are
     * also below other questions, so the first sentence must be about them.
     * It can be about privacy if the button is not a simple "decline".
     */
    function asks(w, b, l) {
        var s = label(b);
        var first = (l[0] || '').split(/[.!?:]\s/)[0];
        var says = l.slice(0, 2).join('. ').split(/[.!?:]\s/).some(function (t) {
            return COOKIE.test(t) && USE.test(t);
        });
        if (!says || !(COOKIE.test(first) || ((EACH.test(s) || STRONG.test(s)) && TOPIC.test(first))) || !ABOUT.test(l.join(' ')) || ADULT.test(text(w))) {
            return false;
        }
        /* a window that needs a text from the user has a different purpose */
        return !all(w, 'main,[role=main],textarea,select,input:not([type=checkbox]):not([type=radio]):not([type=button]):not([type=submit]):not([type=hidden])').length && all(w, BUTTON).some(function (e) {
            return visible(e) && accepts(e) && label(e).length < 50;
        });
    }
    /* the window about cookies around a button, or nothing */
    function around(b) {
        var e;
        var l;
        var s;
        for (e = above(b); e && e !== html(document); e = above(e)) {
            s = [e.id, E.getAttribute.call(e, 'class'), E.getAttribute.call(e, 'aria-label')].join(' ');
            if (e === body(document) ? framed : /^(fixed|sticky)$/.test(getComputedStyle(e).position) || E.matches.call(e, ':modal,[role=dialog],[role=alertdialog],[aria-modal=true]') || /(cookie|consent|gdpr)\S*(banner|notice|bar|popup|modal|dialog|message)/i.test(s)) {
                l = text(e).length < 9000 ? blocks(e) : [''];
                /* a bar with only the buttons is a part of the window */
                if (l.length) {
                    return asks(e, b, l) ? e : null;
                }
            }
        }
        return null;
    }
    function unknown(root) {
        return rejects(root).some(function (b) {
            var w = !leaves(b) && !accepts(b) && around(b);
            if (!w) {
                return false;
            }
            if (sells(w)) {
                end('pay');
            } else {
                press(b, w, root, null, false);
            }
            return true;
        });
    }

    /* the visible window of this provider */
    function shown(k, root) {
        return all(root, k[1]).find(function (e) {
            return visible(e) || locked(e);
        });
    }
    /* the first window of a known provider that f accepts */
    function find(l, f) {
        return l.some(function (r) {
            return KNOWN.some(function (k) {
                var w = shown(k, r);
                return w && f(k, r, w);
            });
        });
    }
    function look() {
        var l;
        var w;
        if (now) {
            w = now.k ? shown(now.k, now.root) : live(now.w) && visible(now.w);
            if (!w) {
                return end('gone');
            }
            if (performance.now() < now.until) {
                return;
            }
        }
        l = roots();
        find(l, known) || l.some(unknown);
    }
    function tick() {
        var t = performance.now();
        timer = 0;
        if (stop) {
            return;
        }
        if (t > END) {
            return end(now ? 'left' : '');
        }
        /* one more look after the last change, for a window that fades in */
        if (body(document) && (changed || now || t < 10000)) {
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

    /*
     * Can such a window still come?  The assistant waits for it.  A provider
     * has a frame with this name, or a script with a name like these.
     */
    window.xt_expects = function () {
        var t = performance.now();
        if (stop || now || !watcher || t > 12000) {
            return false;
        }
        seen = seen || (find(roots(), function () {
            return true;
        }) ? t : 0);
        return seen ? t - seen < RETRY : !(loaded && t - loaded > 3000) && (all(document, 'iframe[name=__tcfapiLocator]').length > 0 || all(document, 'script[src]').some(function (e) {
            return /consent|cookie|onetrust|didomi|usercentrics|\bcmp|privacy|trustarc|fundingchoices|iubenda|osano|axeptio|termly|ketch/i.test(e.src);
        }));
    };
    if (!/^https?:$/.test(location.protocol) || typeof window.xt_consent != 'function' || !window.xt_consent('')) {
        return;
    }
    ['mousedown', 'keydown'].forEach(function (t) {
        window.addEventListener(t, function (e) {
            if (e.isTrusted) {
                input = performance.now();
            }
        }, true);
    });
    /* the answer can load a new page */
    window.addEventListener('pagehide', function () {
        if (now && !stop) {
            end('gone');
        }
    }, true);
    window.addEventListener('load', function (e) {
        loaded = e.target === document ? performance.now() : loaded;
    }, true);
    watcher = new MutationObserver(function () {
        changed = true;
        later(0);
    });
    watcher.observe(document, {subtree: true, childList: true, attributes: true, attributeFilter: ['class', 'style', 'hidden', 'open']});
    later(0);
})();
