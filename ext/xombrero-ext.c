/*
 * Copyright (c) 2010, 2011, 2026 Marco Peereboom <marco@peereboom.us>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/*
 * Web process extension.  WebKit loads this into each web process.  It changes
 * the requests before they leave: https upgrade, referer, DNT, user agent and
 * accept headers.  It also tells hosts.js which hosts can supply scripts, and
 * consent.js if it can press a button.
 */

#include <regex.h>
#include <string.h>

#include <webkit2/webkit-web-extension.h>
#include <libsoup/soup.h>

/* keep in sync with xombrero.h */
#define XT_REFERER_ALWAYS	(0)
#define XT_REFERER_NEVER	(1)
#define XT_REFERER_SAME_DOMAIN	(2)
#define XT_REFERER_CUSTOM	(3)
#define XT_REFERER_SAME_FQDN	(4)
#define XT_WORLD		("xombrero")	/* wk2.h */
#define XT_CONSENT_MAX		(6)	/* for one host in one minute */

static GPtrArray		*https_re;
static char			**user_agents;
static char			**http_accepts;
static char			*referer_custom;
static int			referer_mode;
static gboolean			dnt;
static gboolean			mcp;		/* mcp.js runs */
static gboolean			reject;		/* consent.js runs */
static guint32			seed;
static char			**js_hosts;	/* NULL: all hosts */
static WebKitWebExtension	*extension;

static void
re_free(gpointer p)
{
	regfree(p);
	g_free(p);
}

static void
set_force_https(GVariant *v)
{
	GVariantIter		it;
	const char		*s;
	regex_t			*re;

	g_ptr_array_set_size(https_re, 0);
	g_variant_iter_init(&it, v);
	while (g_variant_iter_next(&it, "&s", &s)) {
		re = g_malloc(sizeof *re);
		if (regcomp(re, s, REG_EXTENDED | REG_NOSUB))
			g_free(re);
		else
			g_ptr_array_add(https_re, re);
	}
}

static gboolean
must_use_https(const char *host)
{
	guint			i;

	for (i = 0; i < https_re->len; i++)
		if (!regexec(g_ptr_array_index(https_re, i), host, 0, NULL, 0))
			return (TRUE);
	return (FALSE);
}

static char *
uri_host(const char *uri)
{
	char			*host = NULL, *rv;

	if (uri == NULL || !g_uri_split(uri, G_URI_FLAGS_PARSE_RELAXED |
	    G_URI_FLAGS_ENCODED, NULL, NULL, &host, NULL, NULL, NULL, NULL,
	    NULL) || host == NULL)
		return (NULL);
	rv = g_ascii_strdown(host, -1);
	g_free(host);

	return (rv);
}

static gboolean
same_domain(const char *a, const char *b)
{
	const char		*da, *db;

	/* this fails for an IP address or a bare host name */
	da = soup_tld_get_base_domain(a, NULL);
	db = soup_tld_get_base_domain(b, NULL);

	return (!strcmp(da ? da : a, db ? db : b));
}

static void
fix_referer(SoupMessageHeaders *h, const char *host)
{
	const char		*ref;
	char			*rh;
	gboolean		same;

	if (referer_mode == XT_REFERER_ALWAYS ||
	    (ref = soup_message_headers_get_one(h, "Referer")) == NULL)
		return;

	switch (referer_mode) {
	case XT_REFERER_NEVER:
		soup_message_headers_remove(h, "Referer");
		break;
	case XT_REFERER_CUSTOM:
		soup_message_headers_replace(h, "Referer", referer_custom);
		break;
	case XT_REFERER_SAME_DOMAIN:
	case XT_REFERER_SAME_FQDN:
		rh = uri_host(ref);
		if (rh == NULL)
			same = FALSE;
		else if (referer_mode == XT_REFERER_SAME_FQDN)
			same = !strcmp(rh, host);
		else
			same = same_domain(rh, host);
		if (!same)
			soup_message_headers_remove(h, "Referer");
		g_free(rh);
		break;
	}
}

static gboolean
send_request_cb(WebKitWebPage *page, WebKitURIRequest *req,
    WebKitURIResponse *redirect, gpointer data)
{
	SoupMessageHeaders	*h;
	const char		*uri;
	char			*host, *s;
	guint			n, hash;

	uri = webkit_uri_request_get_uri(req);
	if (!g_str_has_prefix(uri, "http://") &&
	    !g_str_has_prefix(uri, "https://"))
		return (FALSE);
	if ((host = uri_host(uri)) == NULL)
		return (FALSE);

	h = webkit_uri_request_get_http_headers(req);
	if (h) {
		fix_referer(h, host);
		if (dnt)
			soup_message_headers_replace(h, "DNT", "1");
		if (reject)
			soup_message_headers_replace(h, "Sec-GPC", "1");
		hash = g_str_hash(host) ^ seed;
		if (user_agents && (n = g_strv_length(user_agents)))
			soup_message_headers_replace(h, "User-Agent",
			    user_agents[hash % n]);
		if (http_accepts && (n = g_strv_length(http_accepts)))
			soup_message_headers_replace(h, "Accept",
			    http_accepts[hash % n]);
	}

	if (g_str_has_prefix(uri, "http://") && must_use_https(host)) {
		s = g_strdup_printf("https://%s", uri + strlen("http://"));
		webkit_uri_request_set_uri(req, s);
		g_free(s);
	}
	g_free(host);

	return (FALSE);
}

/* the hosts for a page, or nothing if all hosts can supply scripts */
static char **
js_hosts_cb(const char *host, gpointer data)
{
	GPtrArray		*a;
	const char		*dom = NULL;
	guint			i;

	a = g_ptr_array_new();
	if (js_hosts) {
		/* this fails for an address, a bare name and a public suffix */
		if (!g_str_has_suffix(host, "."))
			dom = soup_tld_get_base_domain(host, NULL);
		g_ptr_array_add(a, dom ? g_strdup_printf(".%s", dom) :
		    g_strdup(host));
		for (i = 0; js_hosts[i]; i++)
			g_ptr_array_add(a, g_strdup(js_hosts[i]));
	}
	g_ptr_array_add(a, NULL);

	return ((char **)g_ptr_array_free(a, FALSE));
}

/*
 * Can the browser reject the cookies of this host now?  A page can load itself
 * again after each answer, so there is a limit for one minute.  Without a host
 * this is only the setting.
 */
static gboolean
consent_cb(const char *host, gpointer data)
{
	static struct {
		guint		host;
		gint64		at;
	}			old[XT_CONSENT_MAX];
	static guint		next;
	gint64			now = g_get_monotonic_time();
	guint			i, n = 0, hash = g_str_hash(host);

	if (!reject || *host == '\0')
		return (reject);
	for (i = 0; i < XT_CONSENT_MAX; i++)
		n += old[i].at && old[i].host == hash &&
		    now - old[i].at < 60 * G_USEC_PER_SEC;
	if (n == XT_CONSENT_MAX)
		return (FALSE);
	old[next].host = hash;
	old[next].at = now;
	next = (next + 1) % XT_CONSENT_MAX;

	return (TRUE);
}

/*
 * The script of a page can ask for this.  Old versions of WebKit do not have
 * it, and new ones have the value false.  bind() hides the source, but a page
 * can still find out that the browser made this function.
 */
static void
page_window_cb(WebKitScriptWorld *w, WebKitWebPage *page, WebKitFrame *f,
    gpointer data)
{
	JSCContext		*c;
	JSCValue		*v;

	if (!reject)
		return;
	c = webkit_frame_get_js_context_for_script_world(f, w);
	v = jsc_context_evaluate(c, "Object.defineProperty(Navigator.prototype,"
	    "'globalPrivacyControl',{get:function(){return true}.bind(),"
	    "enumerable:true,configurable:true})", -1);
	g_object_unref(v);
	g_object_unref(c);
}

/* a tab can share its scripts with its opener, so name the page */
static void
js_report_cb(const char *s, gpointer id)
{
	WebKitWebPage		*page;

	page = webkit_web_extension_get_page(extension, GPOINTER_TO_SIZE(id));
	if (page)
		webkit_web_page_send_message_to_view(page,
		    webkit_user_message_new("js-host", g_variant_new_string(s)),
		    NULL, NULL, NULL);
}

/*
 * mcp.js runs in the main frame.  It can't reach the document of a frame from
 * a different origin, so give it the document.  A page can't see this.
 */
static void
give_frame(WebKitScriptWorld *w, WebKitWebPage *page, JSCContext *c)
{
	JSCContext		*top;
	JSCValue		*f, *win, *doc, *rv;

G_GNUC_BEGIN_IGNORE_DEPRECATIONS	/* there is no other call for this */
	top = webkit_frame_get_js_context_for_script_world(
	    webkit_web_page_get_main_frame(page), w);
G_GNUC_END_IGNORE_DEPRECATIONS
	f = jsc_context_get_value(top, "xt_frame");
	if (jsc_value_is_function(f)) {
		win = jsc_context_get_value(c, "window");
		doc = jsc_context_get_value(c, "document");
		rv = jsc_value_function_call(f, JSC_TYPE_VALUE, win,
		    JSC_TYPE_VALUE, doc, G_TYPE_NONE);
		g_object_unref(rv);
		g_object_unref(doc);
		g_object_unref(win);
	}
	g_object_unref(f);
	g_object_unref(top);
}

/* this runs for each new document, before all scripts */
static void
window_cleared_cb(WebKitScriptWorld *w, WebKitWebPage *page, WebKitFrame *f,
    gpointer data)
{
	JSCContext		*c;
	JSCValue		*v;
	gpointer		id;

	id = GSIZE_TO_POINTER(webkit_web_page_get_id(page));
	c = webkit_frame_get_js_context_for_script_world(f, w);
	v = jsc_value_new_function(c, "xt_hosts", G_CALLBACK(js_hosts_cb),
	    NULL, NULL, G_TYPE_STRV, 1, G_TYPE_STRING);
	jsc_context_set_value(c, "xt_hosts", v);
	g_object_unref(v);
	v = jsc_value_new_function(c, "xt_report", G_CALLBACK(js_report_cb),
	    id, NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
	jsc_context_set_value(c, "xt_report", v);
	g_object_unref(v);
	v = jsc_value_new_function(c, "xt_consent", G_CALLBACK(consent_cb),
	    NULL, NULL, G_TYPE_BOOLEAN, 1, G_TYPE_STRING);
	jsc_context_set_value(c, "xt_consent", v);
	g_object_unref(v);
	v = jsc_value_new_number(c, webkit_web_page_get_id(page));
	jsc_context_set_value(c, "xt_page", v);
	g_object_unref(v);
	if (mcp && !webkit_frame_is_main_frame(f))
		give_frame(w, page, c);
	g_object_unref(c);
}

static void
page_created_cb(WebKitWebExtension *ext, WebKitWebPage *page, gpointer data)
{
	char			*ns;

	g_signal_connect(page, "send-request", G_CALLBACK(send_request_cb),
	    NULL);
	if (mcp) {
		/* the browser compares this with its own, for the sandbox */
		ns = g_file_read_link("/proc/self/ns/mnt", NULL);
		webkit_web_page_send_message_to_view(page,
		    webkit_user_message_new("mcp-process",
		    g_variant_new_string(ns ? ns : "")), NULL, NULL, NULL);
		g_free(ns);
	}
}

static void
set_state(GVariant *v)
{
	GVariant		*l;

	if ((l = g_variant_lookup_value(v, "force-https",
	    G_VARIANT_TYPE("as")))) {
		set_force_https(l);
		g_variant_unref(l);
	}
	g_strfreev(user_agents);
	user_agents = NULL;
	g_variant_lookup(v, "user-agent", "^as", &user_agents);
	g_strfreev(http_accepts);
	http_accepts = NULL;
	g_variant_lookup(v, "http-accept", "^as", &http_accepts);
	g_free(referer_custom);
	referer_custom = NULL;
	g_variant_lookup(v, "referer-custom", "s", &referer_custom);
	g_strfreev(js_hosts);
	js_hosts = NULL;
	g_variant_lookup(v, "js-hosts", "^as", &js_hosts);
	g_variant_lookup(v, "seed", "u", &seed);
	g_variant_lookup(v, "dnt", "b", &dnt);
	g_variant_lookup(v, "mcp", "b", &mcp);
	g_variant_lookup(v, "reject", "b", &reject);
	g_variant_lookup(v, "referer-mode", "i", &referer_mode);
}

static void
message_cb(WebKitWebExtension *ext, WebKitUserMessage *m, gpointer data)
{
	if (!strcmp(webkit_user_message_get_name(m), "state"))
		set_state(webkit_user_message_get_parameters(m));
}

G_MODULE_EXPORT void
webkit_web_extension_initialize_with_user_data(WebKitWebExtension *ext,
    GVariant *v)
{
	extension = ext;
	https_re = g_ptr_array_new_with_free_func(re_free);
	set_state(v);

	/* webkit uses this world for the scripts of the browser */
	g_signal_connect(webkit_script_world_new_with_name(XT_WORLD),
	    "window-object-cleared", G_CALLBACK(window_cleared_cb), NULL);
	g_signal_connect(webkit_script_world_get_default(),
	    "window-object-cleared", G_CALLBACK(page_window_cb), NULL);

	g_signal_connect(ext, "page-created", G_CALLBACK(page_created_cb),
	    NULL);
	g_signal_connect(ext, "user-message-received", G_CALLBACK(message_cb),
	    NULL);
}
