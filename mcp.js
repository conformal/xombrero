/*
 * Read and use a page for the MCP server.  The script runs in the isolated
 * world of the main frame.  A page can replace the properties of a document or
 * a form with its own elements, so get them from the prototypes.
 *
 * The merge helper joins all lines and removes the spaces beside the
 * operators, also in a string, so write such a space as \x20.
 */
(function () {
    var KEY = Symbol.for('xt-mcp');
    /*
     * The challenges of the common services: name, address of the page or the
     * frame, an element, 1 if it can go away without a person, and 1 if it is
     * a page of the service, so an answer in it is not yet the end.
     */
    var CHECKS = [
        ['Google', /^https?:\/\/([^\/]+\.)?google\.[a-z.]+\/sorry\//, '', 0, 1],
        ['DuckDuckGo', null, '.anomaly-modal__modal,form[action*="/anomaly.js"]', 0, 1],
        ['Cloudflare', null, 'script[src*="/cdn-cgi/challenge-platform/"][src*="/chl_page/"],#challenge-running,#cf-challenge-running', 1, 1],
        ['DataDome', /^https:\/\/([^\/]+\.)?captcha-delivery\.com\/captcha\//, '', 0, 1],
        ['HUMAN', null, '#px-captcha,#px-captcha-wrapper', 0, 1],
        ['AWS WAF', null, 'awswaf-captcha,html:has(script[src*=".captcha.awswaf.com/"])\x20#captcha-container', 0, 1],
        ['reCAPTCHA', /^https?:\/\/[^\/]+\/recaptcha\/(api2|enterprise)\/(bframe|anchor(?!.*[?&]size=invisible))/, '', 0, 0],
        ['hCaptcha', /^https:\/\/([^\/]+\.)?hcaptcha\.com\/.*[#&]frame=(checkbox|challenge)(&|$)/, '', 0, 0],
        ['Turnstile', null, '[name="cf-turnstile-response"]', 1, 0],
        ['Arkose', /^https:\/\/([^\/]+\.)?(arkoselabs|funcaptcha)\.com\//, '', 0, 0],
        ['GeeTest', null, '.geetest_holder,.geetest_panel,.geetest_captcha:not(.geetest_lock_success)', 0, 0],
        ['Friendly Captcha', null, '.frc-captcha', 1, 0]
    ];
    var SOLVED = '[name=g-recaptcha-response],[name=h-captcha-response],[name=cf-turnstile-response],[name=geetest_validate],[name^=frc-captcha-]';
    var LIMIT = 10000;
    var OPEN = '\ue000';        /* our own brackets, until br() */
    var CLOSE = '\ue001';
    var FROM = '\ue002';        /* the host of a line in a foreign frame */
    var ROLE = /^(button|link|checkbox|radio|switch|tab|menuitem|menuitemcheckbox|menuitemradio|option|combobox|textbox|searchbox|treeitem|slider|spinbutton)$/;
    var ITEM = 'a[href],button,input,select,textarea,summary,[contenteditable],[onclick],[role=button],[role=link],[role=checkbox],[role=radio],[role=switch],[role=tab],[role=menuitem],[role=option],[role=combobox],[role=textbox]';
    var START = '[frame of\x20';
    var END = '[end of the frame of\x20';
    var GONE = '\x20is gone. Read the page again.';

    function getter(p, k) {
        var g = Object.getOwnPropertyDescriptor(p, k).get;
        return function (n) {
            return g.call(n);
        };
    }
    function method(p, k) {
        var f = p[k];
        return function (n, a) {
            return f.call(n, a);
        };
    }
    var N = Node.prototype;
    var E = Element.prototype;
    var D = Document.prototype;
    var nodes = getter(N, 'childNodes');
    var parent = getter(N, 'parentNode');
    var type = getter(N, 'nodeType');
    var owner = getter(N, 'ownerDocument');
    var live = getter(N, 'isConnected');
    var tag = getter(E, 'localName');
    var shadow = getter(E, 'shadowRoot');
    var slot = getter(E, 'assignedSlot');
    var body = getter(D, 'body');
    var phase = getter(D, 'readyState');
    var links = getter(D, 'links');
    var scroller = getter(D, 'scrollingElement');
    var focus = method(HTMLElement.prototype, 'focus');
    var view = getter(D, 'defaultView');
    var html = getter(D, 'documentElement');
    var attr = method(E, 'getAttribute');
    var rect = method(E, 'getBoundingClientRect');
    var rects = method(E, 'getClientRects');
    var query = method(E, 'querySelector');
    var is = method(E, 'matches');

    var items = new Map();              /* number: element */
    var numbers = new WeakMap();
    var frames = new WeakMap();         /* window: document, from the extension */
    var holder = new WeakMap();         /* document: its frame element */
    var secrets = new WeakSet();        /* once a password, always one */
    var count = 0;
    var known = null;                   /* the lines that the assistant has */
    var told = null;                    /* the lines of the cover it knows */
    var over = null;                    /* the same, new in this answer */
    var target = null;                  /* the element of a click */
    var guard = null;                   /* what the next events are for */
    var last = Date.now();
    var done = 0;                       /* when the page was complete */
    var born = last;
    var warned = false;
    var doubt = 0;                      /* since when a challenge is there */

    if (window[KEY] || window.parent !== window) {
        return;
    }

    function touch() {
        last = Date.now();
    }
    function on(d, l, f) {
        l.forEach(function (e) {
            EventTarget.prototype.addEventListener.call(d, e, f, true);
        });
    }
    /*
     * A page can change between our look at a place and the events there.  So
     * stop the events of the assistant that come to a different element.
     */
    function stray(ev) {
        var t = ev.composedPath()[0];
        var key = /^key/.test(ev.type);
        var l;
        if (!guard || !ev.isTrusted || key != guard.key) {
            return;
        }
        if (key) {
            /* a page can go to the next entry, but not to a different site */
            t = (owner(t) || t) === owner(guard.e);
        } else {
            l = type(t) == 1 && E.closest.call(t, 'label');
            t = has(guard.e, t) || (guard.label && guard.label.control === t) || (l && l.control === guard.e);
        }
        if (!t && !(ev.type == 'click' && guard.good > 1)) {
            ev.preventDefault();
            ev.stopImmediatePropagation();
            guard.bad = true;
        } else if (/^mouse/.test(ev.type)) {
            guard.good++;
        }
    }
    function protect(d) {
        on(d, ['pointerdown', 'pointerup', 'mousedown', 'mouseup', 'click', 'keydown', 'keypress'], stray);
    }
    function watch(d) {
        protect(d);
        on(d, ['keydown', 'keyup', 'input', 'mousedown', 'click', 'scroll'], touch);
        new MutationObserver(function (l) {
            if (l.some(function (m) {
                return !/^(head|title)$/.test(m.target.localName);
            })) {
                touch();
            }
        }).observe(d, {subtree: true, childList: true, characterData: true});
    }
    watch(document);
    if (phase(document) == 'complete') {
        done = last;
    }
    on(window, ['load'], function (e) {
        if (e.target === document) {
            done = Date.now();
        }
    });
    /* the scripts of the page had the time to start */
    function ready(busy) {
        var t = Date.now();
        return (done && t - done > 3000) || (phase(document) != 'loading' && t - last >= 400 && !busy);
    }

    /* the document in a frame, also of a different origin */
    function inner(n) {
        var d = null;
        try {
            d = n.contentDocument || frames.get(n.contentWindow);
            if (d && view(d) && !holder.has(d)) {
                holder.set(d, n);
                watch(d);
            }
        } catch (e) {
            d = null;
        }
        return d && html(d) ? d : null;
    }
    /* the host of a frame from a different origin, or nothing */
    function foreign(n, d) {
        try {
            if (n.contentDocument) {
                return '';
            }
        } catch (e) {
        }
        return address(getter(D, 'URL')(d)).split('/')[2] || 'a different site';
    }
    function above(n) {
        return type(n) == 9 ? holder.get(n) : type(n) == 11 ? n.host : slot(n) || parent(n);
    }
    function has(n, e) {
        while (e && e !== n) {
            e = above(e);
        }
        return !!e;
    }

    /* remove what nobody can see */
    function scrub(s) {
        return String(s || '').replace(/[\u200b\u200e\u200f\u202a-\u202e\u2060-\u2069\ufeff\u00ad\ue000-\ue002]|\udb40[\udc00-\udfff]/g, '').replace(/[\u0000-\u001f\u007f-\u009f\u2028\u2029]/g, ' ');
    }
    function clean(s) {
        return scrub(s).replace(/\s+/g, ' ');
    }
    function cut(s, max) {
        s = s.trim();
        return s.length > max ? s.slice(0, max).replace(/[\ud800-\udbff]$/, '') + '\u2026' : s;
    }
    function say(o, s) {
        s = clean(s);
        o.cur += o.cur === '' || o.cur.slice(-1) == ' ' ? s.replace(/^ /, '') : s;
    }
    /* only we write a bracket, so a page can't write a mark like ours */
    function esc(s) {
        return s.replace(/[\[\uff3b]/g, '\u27e6').replace(/[\]\uff3d]/g, '\u27e7');
    }
    /* end a line */
    function br(o, end) {
        var s = o.cur.replace(/(\s|\s\|)+$/, '');
        var mark = /^(-|#+)$/.test(s);
        if (mark && !end) {
            return;
        }
        if (s.trim() && !mark) {
            o.lines.push(esc(s).replace(/\ue000/g, '[').replace(/\ue001/g, ']') + (o.from ? FROM + o.from : ''));
        }
        o.cur = '';
    }
    function number(n) {
        if (!numbers.has(n)) {
            numbers.set(n, ++count);
            items.set(count, new WeakRef(n));
        }
        return numbers.get(n);
    }
    function address(s) {
        try {
            s = new URL(s);
            s.username = s.password = '';
            s = s.href;
        } catch (e) {
            return '';
        }
        /* a bracket after the host has a different form in an address */
        return cut(clean(s).replace(/^[^\/]*\/\/[^\/]*|[\[\]]/g, function (m) {
            return m == '[' ? '%5B' : m == ']' ? '%5D' : m;
        }), 120);
    }

    /* how much can a person see of this element and of what is in it? */
    function seen(n, cs, up) {
        var r;
        var w;
        var d;
        var o = up * cs.opacity;
        if (cs.display == 'contents' || tag(n) == 'body') {
            return o;
        }
        if (cs.display == 'none' || cs.contentVisibility == 'hidden' || o < 0.1 || (n.checkVisibility && !n.checkVisibility()) || /opacity\(0(\.0\d*)?%?\)/.test(cs.filter)) {
            return 0;
        }
        r = rect(n);
        if ((r.width < 4 || r.height < 4) && (cs.overflowX != 'visible' || cs.transform != 'none' || /^(input|select|textarea|img|iframe)$/.test(tag(n)))) {
            return 0;
        }
        if (/^(inset\((5\d|[6-9]\d|100)|circle\(0(px|%)?[\x20)]|polygon\(0(px|%)?\x200(px|%)?(,\x200(px|%)?\x200(px|%)?)*\))/.test(cs.clipPath) || (cs.position == 'absolute' && /^rect\((0px|1px),?\x20(0px|1px),?\x20(0px|1px)/.test(cs.clip))) {
            return 0;
        }
        d = owner(n);
        w = html(d);
        d = scroller(d) || w;
        w = rect(w);
        return r.width > 0 && r.height > 0 && (r.right <= Math.min(w.left, 0) || r.bottom <= Math.min(w.top, 0) || r.left - w.left > d.scrollWidth + 2000) ? 0 : o;
    }

    function kids(n, o, st) {
        var s = shadow(n);
        var l = nodes(s || n);
        var i;
        if (tag(n) == 'slot' && n.assignedNodes().length) {
            l = n.assignedNodes({flatten: true});
        }
        l = Array.from(l);
        for (i = 0; i < l.length; i++) {
            if (tag(n) == 'details' && !n.open && l[i].localName != 'summary') {
                continue;
            }
            if (type(l[i]) == 1) {
                walk(l[i], o, st);
            } else if (type(l[i]) == 3 && st.show && !st.mute) {
                if (st.pre && !o.plain) {
                    l[i].data.split('\n').forEach(function (t, k) {
                        if (k) {
                            br(o);
                        }
                        o.cur += scrub(t.replace(/\t/g, '\x20\x20\x20\x20'));
                    });
                } else {
                    say(o, l[i].data);
                }
            }
        }
    }
    /* what a person sees of the text that is directly in an element */
    function style(n, cs, up) {
        return {
            see: seen(n, cs, up.see),
            hand: cs.cursor == 'pointer',
            on: cs.visibility == 'visible',
            show: cs.visibility == 'visible' && parseFloat(cs.fontSize) >= 4 && !(parseInt(cs.textIndent, 10) < -500) && !(/^rgba\(.*,\x200(\.0\d*)?\)$/.test(cs.webkitTextFillColor) && !/text/.test(cs.webkitBackgroundClip)),
            pre: /^pre/.test(cs.whiteSpace),
            mute: up.mute
        };
    }
    /* the visible words of an element, without the entries in it */
    function words(n) {
        var o = {lines: [], cur: '', plain: true};
        kids(n, o, style(n, getComputedStyle(n), {see: 1}));
        /* a style sheet can have the text */
        ['::before', '::after'].forEach(function (p) {
            if (!o.cur.trim()) {
                say(o, (/^"(.*\w.*)"$/.exec(getComputedStyle(n, p).content) || [])[1]);
            }
        });
        return o.cur.trim();
    }
    function label(n) {
        var s = Array.from(n.labels || [], words).join(' ');
        (attr(n, 'aria-labelledby') || '').split(' ').forEach(function (id) {
            var e = id && !s && n.getRootNode().querySelector('[id=' + CSS.escape(id) + ']');
            s = e ? words(e) : s;
        });
        return cut(clean(s || attr(n, 'aria-label') || attr(n, 'placeholder') || attr(n, 'title') || attr(n, 'name')), 150);
    }

    function kindOf(n) {
        var t = tag(n);
        var r = attr(n, 'role');
        if (t == 'input' || t == 'textarea') {
            r = t == 'input' ? n.type : 'text';
            if (secrets.has(n) || r == 'password' || /password/.test(attr(n, 'autocomplete')) || !/^(none)?$/.test(getComputedStyle(n).webkitTextSecurity || '')) {
                secrets.add(n);
                return 'password';
            }
            return /^(checkbox|radio|file)$/.test(r) ? r : /^(button|submit|reset|image)$/.test(r) ? 'button' : /^(text|search|email|url|tel|number)$/.test(r) ? 'entry' : r + ' entry';
        }
        if (t == 'select') {
            return t;
        }
        if (!/^(false)?$/.test(attr(n, 'contenteditable') === null ? '' : attr(n, 'contenteditable') || 'true') || (t == 'body' && owner(n).designMode == 'on')) {
            return 'entry';
        }
        if (ROLE.test(r)) {
            return r;
        }
        if (t == 'button' || t == 'summary') {
            return 'button';
        }
        return t == 'a' && attr(n, 'href') !== null ? 'link' : attr(n, 'onclick') !== null ? 'click' : '';
    }
    function off(n) {
        return is(n, ':disabled') || attr(n, 'aria-disabled') == 'true';
    }
    function state(n) {
        var s = '';
        var a = attr(n, 'aria-checked') || attr(n, 'aria-pressed');
        var e = tag(n) == 'summary' ? String(parent(n).open) : attr(n, 'aria-expanded');
        if (tag(n) == 'input' && /^(checkbox|radio)$/.test(n.type)) {
            a = String(n.checked);
        }
        s += a ? (a == 'true' ? ' on' : a == 'mixed' ? ' mixed' : ' off') : '';
        s += e ? (e == 'true' ? ' open' : ' closed') : '';
        s += attr(n, 'aria-selected') == 'true' ? ' selected' : '';
        return s + (off(n) ? ' disabled' : /^(input|textarea)$/.test(tag(n)) && n.readOnly ? ' readonly' : '');
    }
    function options(n) {
        return Array.from(n.options, function (e) {
            return cut(clean(e.text), 60);
        });
    }

    /* write "[12 link: words]"; returns false if the words come next */
    function item(n, k, o, c) {
        var s = '';
        var l = '';
        var v = c || n;
        var t = tag(v);
        var control = /^(input|select|textarea)$/.test(t);
        var href = o.hrefs && t == 'a' ? address(n.href) : '';
        var all;
        var head;
        if (c) {
            s = words(n) || label(c);
        } else if (t == 'select') {
            l = label(n);
            all = options(n);
            s = Array.from(n.selectedOptions, function (e) {
                return cut(clean(e.text), 60);
            }).join(',\x20') + '\x20|\x20options:\x20' + all.slice(0, 10).join(',\x20') + (all.length > 10 ? ',\x20\u2026\x20(' + all.length + ')' : '');
        } else if (k == 'password') {
            l = label(n);
            s = v.value ? '(filled)' : '';
        } else if (/(^|\x20)entry$/.test(k) || t == 'textarea') {
            l = label(n);
            s = cut(control ? clean(v.value) : words(v), 200);
        } else if (control) {
            s = k == 'button' ? cut(clean(n.value || attr(n, 'alt')), 80) || label(n) || n.type : label(n);
        } else {
            s = words(n);
            all = query(n, ITEM) || s.length > 150;
            s = s || label(n);
        }
        if (k == 'click' && (!s || query(n, ITEM))) {
            return false;
        }
        head = OPEN + number(n) + ' ' + k + state(v) + (l ? ' "' + l.replace(/"/g, "'") + '"' : '');
        href = href ? '\x20=\x20' + href : '';
        if (all && !control && k != 'entry') {
            o.cur += head + href + CLOSE + ' ';
            return false;
        }
        if (!s && !l) {
            s = (t == 'a' && address(n.href)) || 'no name';
        }
        o.cur += head + (s ? ':\x20' + s : '') + href + CLOSE;
        return true;
    }

    function walk(n, o, up) {
        var t = tag(n);
        var cs;
        var st;
        var k;
        var d;
        var block;
        if (/^(script|style|template|head|datalist)$/.test(t)) {
            return;
        }
        if (t == 'br') {
            return o.plain ? say(o, ' ') : br(o);
        }
        cs = getComputedStyle(n);
        st = style(n, cs, up);
        if (!st.see) {
            return;
        }
        st.mute = up.mute || (t == 'label' && n.control && !o.plain);
        block = !/^(inline|contents|table-cell|ruby)/.test(cs.display);
        if (block && !o.plain) {
            br(o);
        } else if (block || cs.display != 'inline' || cs.position == 'absolute' || t == 'img') {
            say(o, ' ');
        }
        if (!o.plain && o.main === undefined && (t == 'main' || attr(n, 'role') == 'main')) {
            o.main = o.lines.length;
        }
        if (t == 'img' || t == 'svg') {
            d = t == 'img' ? attr(n, 'alt') : (query(n, 'title') || {}).textContent;
            d = st.on ? cut(clean(d), 150) : '';
            return say(o, d && !o.plain ? '(image:\x20' + d + ')' : d);
        }
        if (t == 'iframe' || t == 'frame') {
            if (o.plain) {
                return;
            }
            d = inner(n);
            br(o);
            if (d && body(d)) {
                k = o.from;
                o.from = foreign(n, d);
                walk(body(d), o, {see: st.see, show: true});
                br(o);
                o.from = k;
            } else if (!d && n.clientWidth > 10 && n.clientHeight > 10) {
                d = address(n.src).split('/')[2] || 'a different site';
                say(o, '(frame of ' + d + ':\x20not readable)');
            }
            return br(o);
        }
        if (!o.plain && /^(h[1-6]|li)$/.test(t)) {
            o.cur = t == 'li' ? '-\x20' : '#'.repeat(t[1]) + ' ';
        }
        k = st.on && !o.plain ? kindOf(n) : '';
        d = t == 'label' && !o.plain && n.control;
        if (d && /^(checkbox|radio|file)$/.test(d.type) && !seen(d, getComputedStyle(d), 1)) {
            /* only the label is visible, so it is the thing to click */
            if (!item(n, d.type, o, d)) {
                kids(n, o, st);
            }
        } else {
            if (!k && !o.plain && st.on && st.hand && !up.hand && !/^(html|body|label)$/.test(t)) {
                k = 'click';
            }
            if (k ? !item(n, k, o) : !(o.plain && /^(input|select|textarea)$/.test(t))) {
                kids(n, o, st);
            }
        }
        if (/^t[dh]$/.test(t) && !o.plain) {
            o.cur += '\x20|\x20';
        }
        if (block) {
            (o.plain ? say : br)(o, o.plain ? ' ' : /^(h[1-6]|li)$/.test(t));
        } else if (cs.display != 'inline') {
            say(o, ' ');
        }
    }
    function text(hrefs, from) {
        var o = {lines: [], cur: '', hrefs: hrefs, from: ''};
        from = from || body(document);
        if (from) {
            walk(from, o, {hand: false, show: true, see: 1});
        }
        br(o, true);
        return o;
    }

    /* the lines for the answer, with marks around the frames */
    function render(lines) {
        var from = '';
        var res = {at: []};
        var out = [];
        var n = 0;
        function put(s) {
            out.push(s);
            n += s.length + 1;
        }
        lines.concat('').forEach(function (s, i) {
            var p = s.split(FROM);
            if (from && from !== p[1]) {
                put(END + from + ']');
            }
            if (p[1] && from !== p[1]) {
                put(START + p[1] + ']');
            }
            from = p[1];
            res.at[i] = n;
            if (i < lines.length) {
                put(p[0]);
            }
        });
        res.text = out.join('\n');
        return res;
    }
    /* the host of the frame at this position */
    function within(all, at) {
        var s = all.lastIndexOf(START, at - 1);
        return s >= 0 && at > s && all.lastIndexOf(END, at - 1) < s ? all.slice(s + START.length, all.indexOf(']\n', s)) : '';
    }
    /* a part of the text, cut at the end of a line */
    function part(all, start) {
        var s;
        var end = Math.min(start + LIMIT, all.length);
        var e = all.lastIndexOf('\n', end);
        if (end < all.length) {
            end = e > start ? e + 1 : end - (/[\ud800-\udbff]/.test(all[end - 1]) ? 1 : 0);
        }
        s = within(all, start);
        s = (s ? START + s + ']\n' : '') + all.slice(start, end);
        if (end < all.length && within(all, end)) {
            s += END + within(all, end) + ']';
        }
        return {text: s, end: start || end < all.length ? 'These are the characters ' + start + ' to ' + end + ' of ' + all.length + '.' + (end < all.length ? ' Use read with start ' + end + ' for the rest.' : '') : ''};
    }

    /* the place of a rectangle in the window, through all its frames */
    function place(n, r) {
        var p = {x: r.left, y: r.top};
        var f = holder.get(owner(n));
        var b;
        var cs;
        while (f) {
            b = rect(f);
            cs = getComputedStyle(f);
            p.x += b.left + f.clientLeft + parseFloat(cs.paddingLeft);
            p.y += b.top + f.clientTop + parseFloat(cs.paddingTop);
            f = holder.get(owner(f));
        }
        return p;
    }
    /* what does a person hit at this point? */
    function hit(x, y) {
        var e = D.elementFromPoint.call(document, x, y);
        var n = e;
        var d;
        var p = {x: 0, y: 0};
        while (n && n === e) {
            n = null;
            d = /^i?frame$/.test(tag(e)) && inner(e);
            if (d) {
                p = place(html(d), {left: 0, top: 0});
            }
            d = d || shadow(e);
            if (d) {
                n = (type(d) == 9 ? D : ShadowRoot.prototype).elementFromPoint.call(d, x - p.x, y - p.y);
                n = n === e ? null : n;
                e = n || e;
            }
        }
        return e;
    }
    /* a point of the element where nothing covers it */
    function spot(n) {
        var res = {};
        Array.from(rects(n)).filter(function (r) {
            return r.width > 0 && r.height > 0;
        }).slice(0, 3).some(function (r) {
            var p = place(n, r);
            return [0.5, 0.1, 0.9].some(function (f) {
                var x = p.x + r.width * f;
                var y = p.y + r.height / 2;
                var e = hit(x, y);
                var l = e && E.closest.call(e, 'label');
                /* a frame in the element is a different thing */
                if (e && owner(e) === owner(n) && (has(n, e) && !/^i?frame$/.test(tag(e)) || (l && l.control === n))) {
                    res = {x: x, y: y};
                    return true;
                }
                res.cover = res.cover || e;
                return false;
            });
        });
        return res;
    }

    /* something in front of the page, for example a question about cookies */
    function cover() {
        var w = window.innerWidth;
        var h = window.innerHeight;
        var res = null;
        [0.5, 0.88, 0.12].some(function (f) {
            var e = hit(w / 2, h * f);
            var top = null;
            var r;
            for (; e; e = above(e)) {
                if (type(e) == 1 && !/^(html|body)$/.test(tag(e)) && (getComputedStyle(e).position == 'fixed' || is(e, ':modal'))) {
                    top = e;
                }
            }
            if (!top) {
                return false;
            }
            r = rect(top);
            e = top;
            while (e && !words(e) && !query(e, 'iframe') && parent(e) && !/^(html|body)$/.test(tag(parent(e)))) {
                e = parent(e);
            }
            if (r.width * r.height > w * h / 8 && !query(e, 'main,[role=main]') && words(e).length < 5000) {
                res = e;
            }
            return !!res;
        });
        return res;
    }

    /* is a part of this in the window?  A script stands for its page */
    function visible(n) {
        var r;
        var p;
        n = tag(n) == 'script' ? html(owner(n)) : /^(input|textarea)$/.test(tag(n)) ? parent(n) : n;
        r = rect(n);
        p = place(n, r);
        return r.width > 30 && r.height > 30 && p.x < window.innerWidth && p.y < window.innerHeight && p.x + r.width > 0 && p.y + r.height > 0 && getComputedStyle(n).visibility == 'visible' && (!n.checkVisibility || n.checkVisibility({opacityProperty: true}));
    }
    /*
     * A visible challenge for a person in this document and its frames.  The
     * page around a frame, but not the frame, has the answer for it.
     */
    function challenge(d, url, solved) {
        function all(css) {
            return d ? Array.from(D.querySelectorAll.call(d, css)) : [];
        }
        var good = all(SOLVED).some(function (n) {
            return /^[^.]/.test(n.value);
        });
        var c = CHECKS.find(function (c) {
            return (c[1] && (c[4] || !solved) && c[1].test(url)) || (c[2] && (c[4] || !good) && all(c[2]).some(visible));
        });
        all('iframe').some(function (n) {
            c = c || (visible(n) && challenge(inner(n), n.src, good));
            return c;
        });
        return c;
    }
    /* some go away without a person, so first wait for a moment */
    function captcha() {
        var c = challenge(document, location.href, false);
        doubt = c ? doubt || Date.now() : 0;
        return c ? {captcha: c[0], soon: !!c[3] && Date.now() - doubt < 8000} : {};
    }

    /* a new thing in front goes to the start of the answer */
    function front() {
        var c = cover();
        var l = c ? text(false, c).lines : [];
        var n = 0;
        function plain(s) {
            return s.replace(/\[\d+\x20/g, '[');
        }
        c = [];
        if (told && l.length) {
            diff(told.map(plain), l.map(plain), c);
        }
        /* the assistant knows most of it */
        if (l.length && (!told || c.length * 2 > l.length)) {
            over = l.filter(function (s, i) {
                n += s.length;
                return n < 3000 || !i;
            });
        }
        told = l.length ? l : null;
    }

    function hunk(gone, add, out) {
        add.forEach(function (s) {
            out.push(s);
        });
        if (gone.length > add.length) {
            gone.slice(0, add.length ? 0 : 10).forEach(function (s) {
                s = s.split(FROM);
                out.push('gone:\x20' + cut(s[0], 100) + (s[1] ? FROM + s[1] : ''));
            });
            if (add.length || gone.length > 10) {
                out.push('gone:\x20' + (gone.length - (add.length ? 0 : 10)) + ' lines');
            }
        }
    }
    /* write the lines of b that are not in a, by position; none gets lost */
    function diff(a, b, out) {
        var i = same(a, b, 1);
        var j;
        var m;
        var n;
        var t;
        var once;
        a = a.slice(i);
        b = b.slice(i);
        i = same(a, b, -1);
        m = a.length - i;
        n = b.length - i;
        a = a.slice(0, m);
        b = b.slice(0, n);
        if (m && n && m * n < 4e6) {
            /* the longest common part */
            t = Array.from({length: m + 1}, function () {
                return new Uint16Array(n + 1);
            });
            for (i = m - 1; i >= 0; i--) {
                for (j = n - 1; j >= 0; j--) {
                    t[i][j] = a[i] === b[j] ? t[i + 1][j + 1] + 1 : Math.max(t[i + 1][j], t[i][j + 1]);
                }
            }
            for (i = j = m = n = 0; i < a.length && j < b.length;) {
                if (a[i] === b[j]) {
                    hunk(a.slice(m, i), b.slice(n, j), out);
                    m = ++i;
                    n = ++j;
                } else if (t[i + 1][j] >= t[i][j + 1]) {
                    i++;
                } else {
                    j++;
                }
            }
            return hunk(a.slice(m), b.slice(n), out);
        }
        /* cut a large part at a line that is there one time, near the middle */
        once = new Map();
        a.forEach(function (s, k) {
            once.set(s, once.has(s) ? -1 : k);
        });
        t = new Map();
        b.forEach(function (s) {
            t.set(s, (t.get(s) || 0) + 1);
        });
        for (i = 0; i < n; i++) {
            j = (n >> 1) + (i & 1 ? -(i + 1 >> 1) : i >> 1);
            if (t.get(b[j]) == 1 && once.get(b[j]) >= 0) {
                diff(a.slice(0, once.get(b[j])), b.slice(0, j), out);
                return diff(a.slice(once.get(b[j]) + 1), b.slice(j + 1), out);
            }
        }
        hunk(a, b, out);
    }
    /* the number of equal lines at one end */
    function same(a, b, way) {
        var n = 0;
        var x = way > 0 ? 0 : a.length - 1;
        var y = way > 0 ? 0 : b.length - 1;
        while (n < a.length && n < b.length && a[x + n * way] === b[y + n * way]) {
            n++;
        }
        return n;
    }

    /* the element with this number, or what is wrong */
    function find(a) {
        var r = items.get(Number(a.number));
        var e = r && r.deref();
        if (!/^\d+$/.test(a.number)) {
            throw 'The tool needs the number of an element,\x20for example 12.';
        }
        if (!e || !live(e) || !view(owner(e))) {
            throw 'Element ' + a.number + GONE;
        }
        if (off(e)) {
            throw 'Element ' + a.number + ' is disabled.';
        }
        return e;
    }
    function string(a, k) {
        if (typeof a[k] != 'string') {
            throw 'The tool needs the string "' + k + '".';
        }
        return a[k];
    }
    function locate(a) {
        var e = find(a);
        var p = spot(e);
        var c;
        if (p.x === undefined) {
            e.scrollIntoView({block: 'center', inline: 'center', behavior: 'instant'});
            p = spot(e);
        }
        if (p.x !== undefined) {
            p.name = cut(words(e) || label(e), 60);
            return p;
        }
        c = p.cover;
        if (!c || has(c, e)) {
            throw 'A person cannot use element ' + a.number + ' now. It has no visible place.';
        }
        while (above(c) && !has(above(c), e)) {
            c = above(c);
        }
        throw {error: 'Something covers element ' + a.number + '. This is the text of the thing that covers it.', text: cut(render(text(false, type(c) == 9 ? body(c) : c).lines).text || '(' + tag(c) + ' without text)', 2000)};
    }
    /* the document of the viewer for a PDF */
    function viewer() {
        var f = body(document) && query(body(document), 'iframe');
        f = f && inner(f);
        return f && query(html(f), '#viewerContainer');
    }
    function changed(e) {
        e.dispatchEvent(new Event('input', {bubbles: true}));
        e.dispatchEvent(new Event('change', {bubbles: true}));
        return {wait: true};
    }

    var tools = {
        /* ask this until the page is complete */
        quiet: function (a) {
            var b = body(document);
            var age = Date.now() - last;
            var c = captcha();
            var t = age >= a.age && !(a.consent && window.xt_expects && window.xt_expects()) && b && phase(document) != 'loading' && (b.innerText.trim() !== '' || (phase(document) == 'complete' && age > 1500));
            /* the answer of a search is a list of other sites */
            return {age: age, loading: phase(document) == 'loading', soon: c.soon, ready: !!t && (!a.search || !!c.captcha || !!cover() || Array.from(links(document)).filter(function (e) {
                return /^http/.test(e.protocol) && e.host !== location.host && e.innerText.length > 10;
            }).length > 3)};
        },
        captcha: captcha,
        /* ask this before an action */
        started: function (a) {
            var r = !!ready(a.busy);
            var late = !r && a.waited > 2000 && Date.now() - born > 10000;
            /* tell it one time */
            r = {ready: r || late, warn: late && !warned};
            warned = warned || r.warn;
            return r;
        },
        /* the viewer has drawn the pages that a person sees; also scroll it */
        pdf: function (a) {
            var v = viewer();
            var r;
            var l;
            if (!v) {
                return {};
            }
            r = rect(v);
            if (a.key) {
                v.scrollTop = a.key == 'Home' ? 0 : a.key == 'End' ? v.scrollHeight : v.scrollTop + ({Page_Down: 0.9, Page_Up: -0.9, Down: 0.1, Up: -0.1}[a.key] || 0) * r.height;
                return {wait: true};
            }
            l = Array.from(E.querySelectorAll.call(v, '.page'));
            r = l.filter(function (p) {
                p = rect(p);
                return p.bottom > r.top + 9 && p.top < r.bottom - 9;
            });
            return {ready: r.length > 0 && r.every(function (p) {
                return attr(p, 'data-loaded') == 'true';
            }), page: l.indexOf(r[0]) + 1, pages: l.length};
        },
        read: function (a) {
            var o = text(a.links);
            var all = render(o.lines).text;
            var start = Math.max(0, Math.min(Number(a.start) || 0, 1e9));
            if (start && start >= all.length) {
                throw 'The text of the page has only ' + all.length + ' characters.';
            }
            if (!a.links) {
                known = o.lines;
            }
            return part(all, start);
        },
        /* the page after an action: all of it, or only what is new */
        page: function (a) {
            var o = text();
            var old = known;
            var res;
            var out = [];
            var start;
            known = o.lines;
            if (old && !a.all) {
                diff(old, known, out);
                out = out.filter(function (l) {
                    return !over || over.indexOf(l) < 0;
                });
                res = part(render(out).text, 0);
                if (res.end) {
                    res.end = 'There are more changes. Use read to get the page.';
                }
                res.top = out.length ? 'Only the changes follow.' : 'Nothing ' + (over ? 'else ' : '') + 'changed in the text of the page.';
                res.text = out.length ? res.text : undefined;
                res.end += (res.end ? '\n' : '') + 'The window shows the pixels ' + Math.round(window.scrollY) + ' to ' + Math.round(window.scrollY + window.innerHeight) + ' of ' + html(document).scrollHeight + '.';
            } else {
                res = render(o.lines);
                start = res.at[o.main || 0];
                res = res.text;
                start = start > 300 && res.length - start > 300 ? start : 0;
                res = part(res, start);
                if (start) {
                    res.end += '\nThe text before the main part is not here,\x20for example the menus. Use read with start 0 for it.';
                }
            }
            return res;
        },
        find: function (a) {
            var s = esc(string(a, 'text').toLowerCase());
            var res = [];
            var at = render(text().lines).at;
            var skip = Math.max(0, Number(a.start) || 0);
            var n = 0;
            if (!s) {
                throw 'The tool find needs a text.';
            }
            text(true).lines.forEach(function (l, i) {
                var p;
                l = l.split(FROM);
                p = l[0].toLowerCase().indexOf(s);
                if (p >= 0 && n++ >= skip && res.length < 30) {
                    res.push(at[i] + ':\x20' + (p > 200 ? '\u2026' : '') + cut(l[0].slice(Math.max(p - 200, 0)), 400) + (l[1] ? FROM + l[1] : ''));
                }
            });
            if (!n && !ready(a.busy) && !a.late) {
                return {late: true};
            }
            if (!res.length) {
                throw n ? 'Only ' + n + ' lines have this text.' : ready(a.busy) ? 'The page does not have this text.' : 'The page does not have this text now,\x20but it still loads.';
            }
            skip += res.length;
            return {text: render(res).text, end: n > skip ? 'There are ' + (n - skip) + ' more lines with this text. Use find with start ' + skip + ' for them.' : ''};
        },
        click: function (a) {
            var p = locate(a);
            var e = find(a);
            if (tag(e) == 'select') {
                throw 'Element ' + a.number + ' is a list. Use the tool select.';
            }
            target = {a: a, name: p.name};
            return p;
        },
        /* the pointer is there now; is it still the same thing? */
        again: function () {
            var p = locate(target.a);
            var e = find(target.a);
            if (p.name !== target.name) {
                throw {error: 'Element ' + target.a.number + ' changed when the pointer came,\x20so the browser did not click. This is its new text.', text: esc(p.name)};
            }
            guard = {e: e, label: E.closest.call(e, 'label'), key: false, good: 0};
            return {press: true, x: p.x, y: p.y};
        },
        type: function (a) {
            var s = string(a, 'text');
            var p = locate(a);
            var e = find(a);
            var k;
            e = tag(e) == 'label' && e.control || e;
            k = kindOf(e);
            if (!/^(entry|password|textbox|searchbox|combobox)$|\x20entry$/.test(k) || e.readOnly) {
                throw 'A person cannot write in element ' + a.number + '.';
            }
            window.xt.allow();
            focus(e);
            guard = {e: e, key: true};
            if (/\x20entry$/.test(k)) {
                e.value = s;
                if (e.value.toLowerCase() !== s.toLowerCase()) {
                    throw 'The entry does not accept this value. Examples:\x202026-01-31 for a date,\x2014:30 for a time,\x20#ff0000 for a color.';
                }
                return changed(e);
            }
            if (/^(input|textarea)$/.test(tag(e))) {
                e.select();
            } else {
                D.getSelection.call(owner(e)).selectAllChildren(e);
            }
            if (tag(e) == 'input') {
                s = s.replace(/\n/g, ' ');
            }
            if (s.length > 1000) {
                /* too much for single keys */
                D.execCommand.call(owner(e), 'insertText', false, s);
                return {wait: true, submit: a.submit === true, name: p.name};
            }
            return {keys: s, submit: a.submit === true, name: p.name};
        },
        select: function (a) {
            var s = string(a, 'option').trim();
            var e = find(a);
            var all;
            var i;
            if (tag(e) != 'select') {
                throw 'Element ' + a.number + ' is not a list of the browser. Click it instead.';
            }
            all = options(e);
            i = all.map(esc).indexOf(esc(s));
            if (i < 0) {
                i = Array.from(e.options).findIndex(function (x, k) {
                    return x.value === s || all[k].toLowerCase() == s.toLowerCase();
                });
            }
            if (i < 0 || e.options[i].disabled) {
                throw {error: 'The list has no such option. These are the options.', text: cut(esc(all.join('\n')), 5000)};
            }
            if (e.multiple) {
                e.options[i].selected = !e.options[i].selected;
            } else {
                e.selectedIndex = i;
            }
            return changed(e);
        }
    };

    /* the extension gives the document of each frame */
    window.xt_frame = function (w, d) {
        frames.set(w, d);
        protect(d);
    };
    window[KEY] = {
        /* the numbers of a new page start after those of the old page */
        run: function (name, a, n) {
            var res;
            var g = guard;
            count = Math.max(count, n);
            over = null;
            if (name != 'quiet') {
                guard = null;
            }
            try {
                if (name == 'page') {
                    if (g && g.bad) {
                        throw 'The page put a different element at this place when the input came,\x20so the browser stopped the input. Use read to see the page.';
                    }
                    front();
                }
                res = tools[name](a);
            } catch (e) {
                if (e instanceof Error) {
                    throw e;
                }
                res = e.error ? e : {error: e};
            }
            if (res.error || res.text !== undefined || res.top) {
                /* the answer for the assistant */
                if (name != 'page') {
                    front();
                }
                if (over) {
                    res.over = render(over).text;
                }
                Object.assign(res, captcha());
            }
            res.last = count;
            return res;
        }
    };
})();
