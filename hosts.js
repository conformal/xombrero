(function () {
    /*
     * This script runs in an isolated world at the start of each document,
     * before the page can run a script.  It gives the document a policy with
     * the hosts that can supply scripts.  The web process extension supplies
     * xt_hosts().  The first host is the site of the page in the tab.  A host
     * with a dot in front includes its subdomains.
     */
    var http = /^https?:/;
    var root = document.documentElement;
    var ns = 'http://www.w3.org/1999/xhtml';
    var up = location.ancestorOrigins;
    var page = up.length ? up[up.length - 1] : http.test(location.protocol) ? location.href : self.origin;
    var name = plain(location.hostname);
    var src = ['script-src', "'unsafe-eval'", 'file:'];
    var hosts;
    var own;
    var head;
    var meta;

    function plain(host) {
        return host.replace(/[\[\]]/g, '');
    }

    hosts = window.xt_hosts ? window.xt_hosts(http.test(page) ? plain(new URL(page).hostname) : '') : [];
    if (!hosts.length) {
        return;
    }

    /* a document without a host also has the policy of its parent */
    own = !http.test(location.protocol) || hosts.some(function (h) {
        return h[0] == '.' ? ('.' + name).endsWith(h) : name == h;
    });
    if (own) {
        src.push("'self'", "'unsafe-inline'", 'data:', 'blob:');
    }
    hosts.forEach(function (h) {
        /* a policy can't name an IPv6 address */
        if (h && h.indexOf(':') < 0) {
            src.push('http://' + h.replace(/^\./, '') + ':*');
            if (h[0] == '.') {
                src.push('http://*' + h + ':*');
            }
        }
    });
    src = src.join(' ');

    /* the policy stays when the element goes away */
    head = document.createElementNS(ns, 'head');
    meta = document.createElementNS(ns, 'meta');
    meta.httpEquiv = 'Content-Security-Policy';
    meta.content = src;
    head.append(meta);
    root.prepend(head);
    head.remove();
})();
