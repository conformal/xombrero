/*
 * This script runs in an isolated world in each frame.  It reports the focus
 * and the scroll position to the browser.  The merge helper joins all lines,
 * so end each statement with a semicolon and do not use line comments.
 */
if (!window.xt) {
    window.xt = (function () {
        var id = Math.random().toString(36).slice(2, 12);
        var top = window.parent === window;
        var last = false;
        var user = false;
        var saved = null;
        var scroller = null;
        var timer = 0;
        var guard = 0;

        function post(m) {
            try {
                /* related tabs share the handler, so name the page */
                window.webkit.messageHandlers.xt.postMessage((window.xt_page || 0) + ' ' + m);
            } catch (e) {
                return;
            }
        }

        function inner(e) {
            try {
                return e.contentDocument;
            } catch (x) {
                return null;
            }
        }

        function active(deep) {
            var a = document.activeElement;
            while (a) {
                if (a.shadowRoot && a.shadowRoot.activeElement) {
                    a = a.shadowRoot.activeElement;
                } else if (deep && /^i?frame$/i.test(a.nodeName) && inner(a)) {
                    a = inner(a).activeElement;
                } else {
                    break;
                }
            }
            return a;
        }

        function editable(e) {
            var n;
            if (!e || !e.nodeName) {
                return false;
            }
            n = e.nodeName.toLowerCase();
            if (n == 'input') {
                return !e.disabled && !/^(button|submit|reset|checkbox|radio|file|image|color|range|hidden)$/i.test(e.type);
            }
            return n == 'select' || (n == 'textarea' && !e.disabled) || e.isContentEditable === true;
        }

        function report(always) {
            var on = editable(active(false));
            if (on !== last || always === true) {
                last = on;
                post('f ' + id + ' ' + (on ? 1 : 0));
            }
        }

        function scrolls(e) {
            var s;
            if (!e || !e.isConnected) {
                return false;
            }
            if (e.scrollHeight <= e.clientHeight + 1 && e.scrollWidth <= e.clientWidth + 1) {
                return false;
            }
            s = getComputedStyle(e);
            return /auto|scroll/.test(s.overflowY + s.overflowX);
        }

        function target() {
            var d = document.scrollingElement || document.documentElement;
            var e;
            if (!d || d.scrollHeight > window.innerHeight + 1 || d.scrollWidth > window.innerWidth + 1) {
                return d;
            }
            if (scrolls(scroller)) {
                return scroller;
            }
            e = document.elementFromPoint(window.innerWidth / 2, window.innerHeight / 2);
            while (e && !scrolls(e)) {
                e = e.parentElement;
            }
            return e || d;
        }

        function send() {
            var t = target();
            var doc;
            timer = 0;
            if (!t) {
                return;
            }
            doc = t === document.scrollingElement || t === document.documentElement;
            post(['s', t.scrollLeft, t.scrollTop, t.scrollWidth, t.scrollHeight, doc ? window.innerWidth : t.clientWidth, doc ? window.innerHeight : t.clientHeight].join(' '));
        }

        function later() {
            if (!timer) {
                timer = setTimeout(send, 50);
            }
        }

        function touched(e) {
            if (e.isTrusted) {
                user = true;
            }
        }

        /* webkit does not open a local file from an internal page */
        function local(e) {
            var a = location.protocol == 'xxxt:' && e.target.closest('a');
            var tab = e.button == 1 || (e.ctrlKey && !e.shiftKey && !e.altKey && !e.metaKey);
            if (a && e.button < 2 && /^file:/.test(a.href)) {
                e.preventDefault();
                post((tab ? 'newtab;' : 'open;') + a.href);
            }
        }

        function find(doc) {
            var l = doc.querySelectorAll('input,textarea,[contenteditable]');
            var i;
            var r;
            var f;
            for (i = 0; i < l.length; i++) {
                r = l[i].getBoundingClientRect();
                if (editable(l[i]) && r.width > 0 && r.height > 0 && getComputedStyle(l[i]).visibility == 'visible') {
                    return l[i];
                }
            }
            f = doc.querySelectorAll('frame,iframe');
            for (i = 0; i < f.length; i++) {
                r = inner(f[i]) ? find(inner(f[i])) : null;
                if (r) {
                    return r;
                }
            }
            return null;
        }

        window.addEventListener('focusin', function () {
            /* the page can set the focus a moment after the load */
            if (!user && Date.now() < guard) {
                window.xt.blur();
            } else {
                report();
            }
        }, true);
        window.addEventListener('focusout', function () {
            setTimeout(report, 0);
        }, true);
        window.addEventListener('click', local, true);
        window.addEventListener('auxclick', local, true);
        window.addEventListener('keydown', touched, true);
        window.addEventListener('mousedown', function (e) {
            touched(e);
            /* the browser guessed what the click does to the focus */
            setTimeout(report, 0, true);
        }, true);
        window.addEventListener('pagehide', function () {
            if (last) {
                last = false;
                post('f ' + id + ' 0');
            }
        }, true);
        if (top) {
            window.addEventListener('scroll', function (e) {
                if (e.target.nodeType == 1 && scrolls(e.target)) {
                    scroller = e.target;
                }
                later();
            }, true);
            window.addEventListener('resize', later, true);
            window.addEventListener('load', later, true);
            window.addEventListener('pageshow', later, true);
            document.addEventListener('DOMContentLoaded', function () {
                later();
                new ResizeObserver(later).observe(document.documentElement);
            }, true);
        }

        return {
            to: function (x, y) {
                var t = target();
                if (t) {
                    t.scrollTo({left: x, top: y, behavior: 'instant'});
                }
                later();
            },
            blur: function () {
                var a = active(true);
                if (a && a.blur) {
                    a.blur();
                }
                if (document.activeElement && document.activeElement !== document.body) {
                    document.activeElement.blur();
                }
                report();
            },
            autoblur: function () {
                if (!user) {
                    guard = Date.now() + 1000;
                    window.xt.blur();
                }
            },
            allow: function () {
                user = true;
            },
            focusInput: function () {
                var a = active(true);
                user = true;
                if (!editable(a)) {
                    a = find(document);
                    if (!a) {
                        return 'none;';
                    }
                    a.focus();
                }
                return 'insert;';
            },
            editGet: function () {
                var a = active(true);
                if (!editable(a) || a.nodeName.toLowerCase() == 'select') {
                    return 'noedit;';
                }
                saved = a;
                return 'edit;' + (a.isContentEditable ? a.innerText : a.value);
            },
            editSet: function (v) {
                if (!saved || !saved.isConnected) {
                    return;
                }
                if (saved.isContentEditable) {
                    saved.innerText = v;
                } else {
                    saved.value = v;
                }
                saved.dispatchEvent(new Event('input', {bubbles: true}));
                saved.dispatchEvent(new Event('change', {bubbles: true}));
            }
        };
    })();
}
