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

#include <xombrero.h>

#ifndef XT_EXT_DIR
#define XT_EXT_DIR		"/usr/local/lib/xombrero"
#endif

#define XT_EXT_FILE		"xombrero-ext.so"

#define XT_STYLE_TAB		"xt-style-tab"	/* gives the user styles */

#define XT_SCROLL_STEP		(40.0)
#define XT_SCROLL_SETTLE	(150 * 1000)	/* usec */

WebKitWebContext		*wctx;
WebKitWebsiteDataManager	*wdm;

struct xt_uri *
xt_uri_new(const char *s)
{
	struct xt_uri		*u;
	char			*host = NULL;

	if (s == NULL)
		return (NULL);

	u = g_malloc0(sizeof *u);
	if (!g_uri_split(s, G_URI_FLAGS_PARSE_RELAXED | G_URI_FLAGS_ENCODED,
	    &u->scheme, NULL, &host, &u->port, &u->path, &u->query, NULL,
	    NULL) || u->scheme == NULL) {
		g_free(host);
		xt_uri_free(u);
		return (NULL);
	}
	if (host)
		u->host = g_ascii_strdown(host, -1);
	g_free(host);

	return (u);
}

void
xt_uri_free(struct xt_uri *u)
{
	if (u == NULL)
		return;
	g_free(u->scheme);
	g_free(u->host);
	g_free(u->path);
	g_free(u->query);
	g_free(u);
}

int
xt_uri_valid_for_http(struct xt_uri *u)
{
	return (u && u->host && u->host[0] != '\0' &&
	    (!strcmp(u->scheme, "http") || !strcmp(u->scheme, "https")));
}

char *
xt_uri_encode(const char *s)
{
	return (g_uri_escape_string(s, NULL, FALSE));
}

/* return a copy of the address without the user name and the password */
char *
uri_hide_login(const char *uri)
{
	const char		*p, *at = NULL;

	if (uri == NULL)
		return (NULL);

	/* no parser: webkit also accepts addresses that glib refuses */
	p = uri + strcspn(uri, ":/?#");
	if (g_str_has_prefix(p, "://")) {
		p += strlen("://");
		if (!g_ascii_strncasecmp(uri, "http", strlen("http")))
			p += strspn(p, "/\\\t\r\n");
		at = g_strrstr_len(p, strcspn(p, "/\\?#"), "@");
	}
	if (at == NULL)
		return (g_strdup(uri));

	return (g_strdup_printf("%.*s%s", (int)(p - uri), uri, at + 1));
}

/* make a double quoted javascript string literal */
char *
js_quote(const char *s)
{
	GString			*o;
	const unsigned char	*p;

	o = g_string_new("\"");
	for (p = (const unsigned char *)(s ? s : ""); *p; p++) {
		if (*p == '"' || *p == '\\')
			g_string_append_printf(o, "\\%c", *p);
		else if (*p < 0x20 || *p == '<')
			g_string_append_printf(o, "\\u%04x", *p);
		else
			g_string_append_c(o, *p);
	}
	g_string_append_c(o, '"');

	return (g_string_free(o, FALSE));
}

struct tab *
wk2_find_tab(WebKitWebView *wv)
{
	struct tab		*t;

	TAILQ_FOREACH(t, &tabs, entry)
		if (t->wv == wv)
			return (t);
	return (NULL);
}

/* a script that waits for its value */
struct script_call {
	script_value_cb		cb;
	gpointer		data;
};

static void
script_done_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct script_call	*c = data;
	JSCValue		*v;
	GError			*gerr = NULL;

	v = webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(o), res,
	    &gerr);
	if (v == NULL) {
		DNPRINTF(XT_D_JS, "%s: %s\n", __func__, gerr->message);
	}

	/* the tab can be gone by now */
	c->cb(wk2_find_tab(WEBKIT_WEB_VIEW(o)), v, c->data);
	g_clear_error(&gerr);
	g_clear_object(&v);
	g_free(c);
}

/*
 * Run a script that belongs to the browser; the page can't see it.  The
 * callback gets no value after an error, and no tab if the tab is gone.
 */
void
run_script_value(struct tab *t, const char *s, script_value_cb cb,
    gpointer data)
{
	struct script_call	*c = g_malloc(sizeof *c);

	c->cb = cb;
	c->data = data;
	webkit_web_view_evaluate_javascript(t->wv, s, -1, XT_WORLD, NULL, NULL,
	    script_done_cb, c);
}

static void
script_string_cb(struct tab *t, JSCValue *v, gpointer data)
{
	char			*s;

	if (t == NULL || v == NULL || !jsc_value_is_string(v))
		return;
	s = jsc_value_to_string(v);
	DNPRINTF(XT_D_JS, "%s: val %s\n", __func__, s);
	script_result(t, s);
	g_free(s);
}

int
run_script(struct tab *t, char *s)
{
	run_script_value(t, s, script_string_cb, NULL);
	return (0);
}

/* run a user script in the world of the page */
int
run_page_js(struct tab *t, const char *s)
{
	webkit_web_view_evaluate_javascript(t->wv, s, -1, NULL, NULL, NULL,
	    NULL, NULL);
	return (0);
}

/*
 * The message is "p host" for a permitted host or "b host" for a blocked one,
 * and "c state" for a window about cookies.
 */
static gboolean
user_message_cb(WebKitWebView *wv, WebKitUserMessage *m, struct tab *t)
{
	GVariant		*v;
	const char		*s;
	guint			i;
	int			js, process;

	process = !strcmp(webkit_user_message_get_name(m), "mcp-process");
	if (!process && strcmp(webkit_user_message_get_name(m), "js-host"))
		return (FALSE);
	v = webkit_user_message_get_parameters(m);
	if (v == NULL || !g_variant_is_of_type(v, G_VARIANT_TYPE_STRING))
		return (TRUE);
	s = g_variant_get_string(v, NULL);
	if (process) {
		mcp_process(s);
		return (TRUE);
	}
	if (g_str_has_prefix(s, "c ")) {
		if (mcp)
			mcp_consent(s + 2);
		return (TRUE);
	}

	g_object_get(G_OBJECT(t->settings),
	    "enable-javascript-markup", &js, (char *)NULL);
	if (!js || (s[0] != 'p' && s[0] != 'b') || s[1] != ' ' ||
	    s[2] == '\0' || s[2 + strspn(s + 2, XT_HOST_CHARS ":")] != '\0' ||
	    t->js_seen->len >= XT_MAX_JS_SEEN)
		return (TRUE);
	for (i = 0; i < t->js_seen->len; i++)
		if (!strcmp(g_ptr_array_index(t->js_seen, i), s))
			return (TRUE);
	g_ptr_array_add(t->js_seen, g_strdup(s));

	return (TRUE);
}

static void
script_message_cb(WebKitUserContentManager *ucm, WebKitJavascriptResult *r,
    gpointer data)
{
	struct tab		*t;
	guint64			page;
	char			*s, *m, id[32];
	int			on;
	double			x, y, w, h, vw, vh;

	s = jsc_value_to_string(webkit_javascript_result_get_js_value(r));
	if (s == NULL)
		return;

	/* the number of the page comes first; it is 0 without the extension */
	page = g_ascii_strtoull(s, &m, 10);
	TAILQ_FOREACH(t, &tabs, entry)
		if (t->ucm == ucm && (page == 0 ||
		    page == webkit_web_view_get_page_id(t->wv)))
			break;
	if (t == NULL) {
		g_free(s);
		return;
	}

	if (sscanf(m, " f %31s %d", id, &on) == 2) {
		if (on) {
			strlcpy(t->focus_frame, id, sizeof t->focus_frame);
			t->dom_input = 1;
		} else if (!strcmp(t->focus_frame, id))
			t->dom_input = 0;
		if (!t->dom_input && t->mode == XT_MODE_INSERT)
			t->mode = XT_MODE_COMMAND;
	} else if (sscanf(m, " s %lf %lf %lf %lf %lf %lf", &x, &y, &w, &h, &vw,
	    &vh) == 6) {
		/* do not fight with a scroll that is still in progress */
		if (g_get_monotonic_time() - t->scroll_time <
		    XT_SCROLL_SETTLE) {
			x = gtk_adjustment_get_value(t->adjust_h);
			y = gtk_adjustment_get_value(t->adjust_v);
		}
		t->adjust_sync = 1;
		gtk_adjustment_configure(t->adjust_h, x, 0, MAX(w, vw),
		    XT_SCROLL_STEP, vw * 0.9, vw);
		gtk_adjustment_configure(t->adjust_v, y, 0, MAX(h, vh),
		    XT_SCROLL_STEP, vh * 0.9, vh);
		t->adjust_sync = 0;
		update_statusbar_position(NULL, NULL);
	} else if (t->page_uri && g_str_has_prefix(t->page_uri, XT_XTP_STR)) {
		/* webkit refuses this link; only our own pages can do this */
		if (g_str_has_prefix(m, " open;file:"))
			load_uri(t, m + strlen(" open;"));
		else if (g_str_has_prefix(m, " newtab;file:"))
			script_result(t, m + 1);
	}
	g_free(s);
}

static void
adjust_changed_cb(GtkAdjustment *a, struct tab *t)
{
	char			s[128], x[G_ASCII_DTOSTR_BUF_SIZE];
	char			y[G_ASCII_DTOSTR_BUF_SIZE];

	if (t->adjust_sync)
		return;

	t->scroll_time = g_get_monotonic_time();
	g_ascii_dtostr(x, sizeof x, gtk_adjustment_get_value(t->adjust_h));
	g_ascii_dtostr(y, sizeof y, gtk_adjustment_get_value(t->adjust_v));
	snprintf(s, sizeof s, "xt.to(%s,%s);", x, y);
	run_script(t, s);
	update_statusbar_position(NULL, NULL);
}

static void
add_script(WebKitUserContentManager *ucm, const char *js,
    WebKitUserContentInjectedFrames frames)
{
	WebKitUserScript	*us;

	us = webkit_user_script_new_for_world(js, frames,
	    WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, XT_WORLD, NULL, NULL);
	webkit_user_content_manager_add_script(ucm, us);
	webkit_user_script_unref(us);
}

/* colour of the area behind the page */
void
wk2_set_canvas(struct tab *t, int use_theme)
{
	GdkRGBA			c = { 1, 1, 1, 1 };

	if (use_theme && gtk_style_context_lookup_color(
	    gtk_widget_get_style_context(GTK_WIDGET(t->wv)),
	    "theme_base_color", &c))
		/* the page colours of XT_SCHEME_STYLE */
		gdk_rgba_parse(&c, c.green < 0.5 ? "#202124" : "#ffffff");
	webkit_web_view_set_background_color(t->wv, &c);
}

/*
 * The other storage of a site can hold an identifier too, so it follows the
 * local storage.
 */
static void
storage_changed_cb(WebKitSettings *s, GParamSpec *pspec, gpointer data)
{
#if WEBKIT_CHECK_VERSION(2, 42, 0)
	WebKitFeatureList	*l;
	WebKitFeature		*f;
	const char		*id;
	gsize			i;
	int			on;

	on = webkit_settings_get_enable_html5_local_storage(s);
	l = webkit_settings_get_all_features();
	for (i = 0; i < webkit_feature_list_get_length(l); i++) {
		f = webkit_feature_list_get(l, i);
		id = webkit_feature_get_identifier(f);
		if (!strcmp(id, "CacheAPI") || !strcmp(id, "ServiceWorkers") ||
		    !strcmp(id, "FileSystem"))
			webkit_settings_set_feature_enabled(s, f,
			    on && webkit_feature_get_default_value(f));
	}
	webkit_feature_list_unref(l);
#endif
}

static WebKitUserContentManager *
content_manager_new(struct tab *t)
{
	WebKitUserContentManager	*ucm;

	ucm = webkit_user_content_manager_new();
	g_object_set_data(G_OBJECT(ucm), XT_STYLE_TAB, t);
	g_signal_connect(ucm, "script-message-received::xt",
	    G_CALLBACK(script_message_cb), NULL);
	webkit_user_content_manager_register_script_message_handler_in_world(
	    ucm, "xt", XT_WORLD);
	add_script(ucm, JS_XT, WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES);
	add_script(ucm, JS_HOSTS, WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES);
	add_script(ucm, JS_CONSENT, WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES);
	add_script(ucm, JS_HINTING, WEBKIT_USER_CONTENT_INJECT_TOP_FRAME);
	if (mcp)
		add_script(ucm, JS_MCP, WEBKIT_USER_CONTENT_INJECT_TOP_FRAME);
	if (enable_autoscroll)
		add_script(ucm, JS_AUTOSCROLL,
		    WEBKIT_USER_CONTENT_INJECT_TOP_FRAME);

	return (ucm);
}

static void	resource_started_cb(WebKitWebView *, WebKitWebResource *,
		    WebKitURIRequest *, gpointer);

void
wk2_webview_new(struct tab *t, WebKitWebView *related)
{
	WebKitUserContentManager	*ucm;
	struct tab			*opener;

	/* webkit gives a view that a page opens the manager of its opener */
	if (related && (opener = wk2_find_tab(related)) != NULL)
		ucm = g_object_ref(opener->ucm);
	else
		ucm = content_manager_new(t);

	t->settings = webkit_settings_new();
	g_signal_connect(t->settings, "notify::enable-html5-local-storage",
	    G_CALLBACK(storage_changed_cb), NULL);
	if (related)
		t->wv = g_object_new(WEBKIT_TYPE_WEB_VIEW,
		    "related-view", related,
		    "user-content-manager", ucm,
		    "settings", t->settings, NULL);
	else
		t->wv = g_object_new(WEBKIT_TYPE_WEB_VIEW,
		    "web-context", wctx,
		    "user-content-manager", ucm,
		    "settings", t->settings, NULL);
	t->ucm = ucm;
	t->js_seen = g_ptr_array_new_with_free_func(g_free);
	g_signal_connect(t->wv, "resource-load-started",
	    G_CALLBACK(resource_started_cb), NULL);
	g_signal_connect(t->wv, "user-message-received",
	    G_CALLBACK(user_message_cb), t);

	/*
	 * No white flash before the first page with a dark theme.  A popup can
	 * get its content without a load, so it keeps the white canvas.
	 */
	if (related == NULL)
		wk2_set_canvas(t, 1);

	/* webkit can't do this before the first view exists */
	wk2_clear_hsts();

	/* these only mirror the scroll position that the page reports */
	t->adjust_h = g_object_ref_sink(gtk_adjustment_new(0, 0, 0, 0, 0, 0));
	t->adjust_v = g_object_ref_sink(gtk_adjustment_new(0, 0, 0, 0, 0, 0));
	g_signal_connect(t->adjust_h, "value-changed",
	    G_CALLBACK(adjust_changed_cb), t);
	g_signal_connect(t->adjust_v, "value-changed",
	    G_CALLBACK(adjust_changed_cb), t);
}

void
wk2_update_styles(struct tab *t)
{
	WebKitUserStyleSheet	*us;
	char			*file, *css = NULL;

	if (g_object_get_data(G_OBJECT(t->ucm), XT_STYLE_TAB) != t)
		return;		/* wk2_show_styles() does it later */

	webkit_user_content_manager_remove_all_style_sheets(t->ucm);

	if (t->hide_scrollbars) {
		us = webkit_user_style_sheet_new(
		    "*::-webkit-scrollbar { display: none !important; }",
		    WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
		    WEBKIT_USER_STYLE_LEVEL_USER, NULL, NULL);
		webkit_user_content_manager_add_style_sheet(t->ucm, us);
		webkit_user_style_sheet_unref(us);
	}

	if (!t->styled || t->stylesheet == NULL)
		return;
	if ((file = g_filename_from_uri(t->stylesheet, NULL, NULL)) == NULL)
		return;
	if (g_file_get_contents(file, &css, NULL, NULL)) {
		us = webkit_user_style_sheet_new(css,
		    WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
		    WEBKIT_USER_STYLE_LEVEL_USER, NULL, NULL);
		webkit_user_content_manager_add_style_sheet(t->ucm, us);
		webkit_user_style_sheet_unref(us);
		g_free(css);
	} else
		show_oops(t, "can't read stylesheet %s", file);
	g_free(file);
}

/* tabs that share a content manager: the tab on the screen sets the styles */
void
wk2_show_styles(struct tab *t)
{
	if (g_object_get_data(G_OBJECT(t->ucm), XT_STYLE_TAB) == t)
		return;
	g_object_set_data(G_OBJECT(t->ucm), XT_STYLE_TAB, t);
	wk2_update_styles(t);
}

/* a new tab can get the address of the closed tab */
void
wk2_forget_styles(struct tab *t)
{
	if (g_object_get_data(G_OBJECT(t->ucm), XT_STYLE_TAB) == t)
		g_object_set_data(G_OBJECT(t->ucm), XT_STYLE_TAB, NULL);
}

void
wk2_set_cache_model(void)
{
	if (wctx == NULL)
		return;
	webkit_web_context_set_cache_model(wctx, enable_cache ?
	    WEBKIT_CACHE_MODEL_WEB_BROWSER :
	    WEBKIT_CACHE_MODEL_DOCUMENT_VIEWER);
}

void
wk2_set_tls_policy(void)
{
	if (wdm == NULL)
		return;
	webkit_website_data_manager_set_tls_errors_policy(wdm,
	    ssl_strict_certs ? WEBKIT_TLS_ERRORS_POLICY_FAIL :
	    WEBKIT_TLS_ERRORS_POLICY_IGNORE);
}

/* http content in a https page */
void
wk2_set_insecure(struct tab *t)
{
#if WEBKIT_CHECK_VERSION(2, 42, 0)
	WebKitFeatureList	*l;
	WebKitFeature		*f;
	const char		*id;
	gsize			i;
	int			found = 0;
	static int		warned = 0;

	l = webkit_settings_get_all_features();
	for (i = 0; i < webkit_feature_list_get_length(l); i++) {
		f = webkit_feature_list_get(l, i);
		id = webkit_feature_get_identifier(f);
		if (!strcmp(id, "AllowDisplayOfInsecureContent")) {
			webkit_settings_set_feature_enabled(t->settings, f,
			    allow_insecure_content);
			found = 1;
		} else if (!strcmp(id, "AllowRunningOfInsecureContent")) {
			webkit_settings_set_feature_enabled(t->settings, f,
			    allow_insecure_scripts);
			found = 1;
		} else if (!strcmp(id, "UpgradeMixedContent"))
			webkit_settings_set_feature_enabled(t->settings, f,
			    !allow_insecure_content &&
			    webkit_feature_get_default_value(f));
	}
	webkit_feature_list_unref(l);

	/* newer webkit versions always block this content */
	if (!found && !warned &&
	    (allow_insecure_content || allow_insecure_scripts)) {
		warnx("this WebKit version always blocks insecure content");
		warned = 1;
	}
#endif
}

/* webkit always obeys HSTS, so forget the hosts if the user does not want it */
void
wk2_clear_hsts(void)
{
	if (wdm == NULL || enable_strict_transport)
		return;
	webkit_website_data_manager_clear(wdm, WEBKIT_WEBSITE_DATA_HSTS_CACHE,
	    0, NULL, NULL, NULL);
}

/*
 * Check a certificate against ssl_ca_file.  Returns 0 if it is good, and also
 * if there is no ssl_ca_file, because webkit already did the check.
 */
int
wk2_ca_check(GTlsCertificate *cert, const char *uri)
{
	static GTlsDatabase	*db;
	static char		*db_file;
	GSocketConnectable	*id;
	GTlsCertificateFlags	flags;
	GError			*gerr = NULL;
	struct xt_uri		*u;

	if (strlen(ssl_ca_file) == 0)
		return (0);

	if (db == NULL || g_strcmp0(db_file, ssl_ca_file)) {
		g_clear_object(&db);
		g_free(db_file);
		db_file = g_strdup(ssl_ca_file);
		if ((db = g_tls_file_database_new(ssl_ca_file, &gerr)) ==
		    NULL) {
			show_oops(NULL, "can't use ssl_ca_file: %s",
			    gerr->message);
			g_error_free(gerr);
			return (1);
		}
	}

	if ((u = xt_uri_new(uri)) == NULL || u->host == NULL) {
		xt_uri_free(u);
		return (1);
	}
	id = g_network_address_new(u->host, 443);
	flags = g_tls_database_verify_chain(db, cert,
	    G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER, id, NULL,
	    G_TLS_DATABASE_VERIFY_NONE, NULL, NULL);
	g_object_unref(id);
	xt_uri_free(u);

	return (flags != 0);
}

/* the system does not trust the certificate, but ssl_ca_file can */
static int
ca_allow(GTlsCertificate *cert, const char *uri)
{
	struct xt_uri		*u;

	if (strlen(ssl_ca_file) == 0 || wk2_ca_check(cert, uri))
		return (0);
	if ((u = xt_uri_new(uri)) == NULL)
		return (0);
	webkit_web_context_allow_tls_certificate_for_host(wctx, cert, u->host);
	xt_uri_free(u);

	return (1);
}

/* webkit can't load a frame or an image again, so the user must do it */
static void
resource_tls_cb(WebKitWebResource *r, GTlsCertificate *cert,
    GTlsCertificateFlags flags, WebKitWebView *wv)
{
	const char		*uri = webkit_web_resource_get_uri(r);
	struct tab		*t;
	char			*s;

	/* wk2_tls_failed_cb() loads the page itself again */
	if (r == webkit_web_view_get_main_resource(wv) || !ca_allow(cert, uri))
		return;
	if ((t = wk2_find_tab(wv)) != NULL) {
		s = uri_hide_login(uri);
		show_oops(t, "ssl_ca_file trusts %s now; reload the page", s);
		g_free(s);
	}
}

static void
resource_started_cb(WebKitWebView *wv, WebKitWebResource *r,
    WebKitURIRequest *req, gpointer data)
{
	if (strlen(ssl_ca_file))
		g_signal_connect_object(r, "failed-with-tls-errors",
		    G_CALLBACK(resource_tls_cb), wv, 0);
}

gboolean
wk2_tls_failed_cb(WebKitWebView *wv, char *uri, GTlsCertificate *cert,
    GTlsCertificateFlags flags, struct tab *t)
{
	if (!ca_allow(cert, uri))
		return (FALSE);

	/* the finish of the failed load comes before the new load */
	t->load_skip = 1;
	t->load_next = t->load_by;
	webkit_web_view_load_uri(wv, uri);
	if (t->user_load)
		user_load_set(t, webkit_web_view_get_uri(wv));

	return (TRUE);
}

void
wk2_set_spelling(void)
{
	char			**sv;

	if (wctx == NULL)
		return;
	sv = g_strsplit(spell_check_languages ? spell_check_languages : "",
	    ",", -1);
	webkit_web_context_set_spell_checking_languages(wctx,
	    (const gchar * const *)sv);
	webkit_web_context_set_spell_checking_enabled(wctx,
	    enable_spell_checking);
	g_strfreev(sv);
}

void
wk2_set_proxy(void)
{
	WebKitNetworkProxySettings	*ps;

	if (wdm == NULL)
		return;
	if (http_proxy == NULL) {
		webkit_website_data_manager_set_network_proxy_settings(wdm,
		    WEBKIT_NETWORK_PROXY_MODE_NO_PROXY, NULL);
		return;
	}
	ps = webkit_network_proxy_settings_new(http_proxy,
	    (const gchar * const *)proxy_exclude);
	webkit_website_data_manager_set_network_proxy_settings(wdm,
	    WEBKIT_NETWORK_PROXY_MODE_CUSTOM, ps);
	webkit_network_proxy_settings_free(ps);
}

static GVariant *
force_https_variant(void)
{
	GVariantBuilder		b;
	struct wl_entry		*w;

	g_variant_builder_init(&b, G_VARIANT_TYPE("as"));
	TAILQ_FOREACH(w, &force_https, entry)
		if (g_utf8_validate(w->rx, -1, NULL))
			g_variant_builder_add(&b, "s", w->rx);
	return (g_variant_builder_end(&b));
}

static GVariant *
js_hosts_variant(void)
{
	GVariantBuilder		b;
	struct wl_entry		*w;

	g_variant_builder_init(&b, G_VARIANT_TYPE("as"));
	/* treat *.moo.com the same as .moo.com */
	TAILQ_FOREACH(w, &js_host_wl, entry)
		g_variant_builder_add(&b, "s", &w->pat[w->pat[0] == '*']);
	return (g_variant_builder_end(&b));
}

static const char *
ext_dir(void)
{
	const char		*dir;

	if ((dir = g_getenv("XOMBRERO_EXT_DIR")) == NULL)
		dir = XT_EXT_DIR;
	return (dir);
}

/* all settings that the web process extension needs */
static GVariant *
ext_state(void)
{
	static guint32		seed;
	GVariantBuilder		b, ua, ha;
	struct user_agent	*u;
	struct http_accept	*h;

	/* one seed for all processes, so a domain always gets one identity */
	if (seed == 0)
		seed = g_random_int();

	g_variant_builder_init(&ua, G_VARIANT_TYPE("as"));
	g_variant_builder_init(&ha, G_VARIANT_TYPE("as"));
	RB_FOREACH(u, user_agent_list, &ua_list)
		if (g_utf8_validate(u->value, -1, NULL))
			g_variant_builder_add(&ua, "s", u->value);
	RB_FOREACH(h, http_accept_list, &ha_list)
		if (g_utf8_validate(h->value, -1, NULL))
			g_variant_builder_add(&ha, "s", h->value);

	g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&b, "{sv}", "force-https", force_https_variant());
	if (enable_js_host_whitelist)
		g_variant_builder_add(&b, "{sv}", "js-hosts",
		    js_hosts_variant());
	g_variant_builder_add(&b, "{sv}", "user-agent",
	    g_variant_builder_end(&ua));
	g_variant_builder_add(&b, "{sv}", "http-accept",
	    g_variant_builder_end(&ha));
	g_variant_builder_add(&b, "{sv}", "seed", g_variant_new_uint32(seed));
	g_variant_builder_add(&b, "{sv}", "dnt",
	    g_variant_new_boolean(do_not_track));
	g_variant_builder_add(&b, "{sv}", "reject",
	    g_variant_new_boolean(reject_cookie_banners));
	g_variant_builder_add(&b, "{sv}", "referer-mode",
	    g_variant_new_int32(referer_mode));
	g_variant_builder_add(&b, "{sv}", "mcp", g_variant_new_boolean(mcp));
	g_variant_builder_add(&b, "{sv}", "referer-custom",
	    g_variant_new_string(referer_custom ? referer_custom : ""));

	return (g_variant_builder_end(&b));
}

/* tell the running web processes about a changed setting */
void
wk2_push_ext_state(void)
{
	if (wctx == NULL)
		return;
	webkit_web_context_send_message_to_all_extensions(wctx,
	    webkit_user_message_new("state", ext_state()));
}

static void
init_ext_cb(WebKitWebContext *c, gpointer data)
{
	webkit_web_context_set_web_extensions_directory(c, ext_dir());
	webkit_web_context_set_web_extensions_initialization_user_data(c,
	    ext_state());
}

/*
 * WebKit shares GPU buffers between its processes.  With the vmwgfx driver
 * the page stays grey or never changes, so do not use them there.
 */
static void
check_gpu_driver(void)
{
	GDir			*d;
	const char		*name;
	char			*path, *drv;

	if ((d = g_dir_open("/sys/class/drm", 0, NULL)) == NULL)
		return;
	while ((name = g_dir_read_name(d))) {
		path = g_strdup_printf("/sys/class/drm/%s/device/driver", name);
		drv = g_file_read_link(path, NULL);
		if (drv && g_str_has_suffix(drv, "/vmwgfx"))
			g_setenv("WEBKIT_DISABLE_DMABUF_RENDERER", "1", FALSE);
		g_free(drv);
		g_free(path);
	}
	g_dir_close(d);
}

static int		gst_ours;	/* we set GST_REGISTRY */

/*
 * The sandbox permits write access to the folder of the GStreamer registry.  By
 * default that is the complete cache folder of the user.  This must run before
 * the first thread, because another thread can read the environment.
 */
void
wk2_environment(void)
{
	const char		*old = g_getenv("GST_REGISTRY");
	char			*dir, *file;

	dir = g_build_filename(g_get_user_cache_dir(), "xombrero", NULL);
	file = g_build_filename(dir, "registry.bin", NULL);
	/* after a restart, the value is already there */
	if ((old == NULL || !strcmp(old, file)) &&
	    g_mkdir_with_parents(dir, S_IRWXU) == 0)
		gst_ours = g_setenv("GST_REGISTRY", file, TRUE);
	g_free(file);
	g_free(dir);
}

/* start a program of the user, without our own environment for webkit */
int
spawn_program(char **argv, GSpawnFlags flags, GPid *pid, GError **gerr)
{
	char			**env;
	int			rv;

	env = g_get_environ();
	if (gst_ours)
		env = g_environ_unsetenv(env, "GST_REGISTRY");
	rv = g_spawn_async(NULL, argv, env, flags | G_SPAWN_SEARCH_PATH, NULL,
	    NULL, pid, gerr);
	g_strfreev(env);

	return (rv);
}

/* the settings must be known before this runs */
void
wk2_init(void)
{
	char			data[PATH_MAX], cache[PATH_MAX];
	char			icons_dir[PATH_MAX], *ext;

	check_gpu_driver();

	snprintf(data, sizeof data, "%s" PS "webkit", work_dir);
	snprintf(cache, sizeof cache, "%s" PS "cache" PS "webkit", work_dir);
	snprintf(icons_dir, sizeof icons_dir, "%s" PS "cache" PS "icons",
	    work_dir);

	wdm = webkit_website_data_manager_new("base-data-directory", data,
	    "base-cache-directory", cache, NULL);
	wctx = mcp ? mcp_context_new(wdm) :
	    webkit_web_context_new_with_website_data_manager(wdm);
	webkit_web_context_set_favicon_database_directory(wctx, icons_dir);

	/* only Linux has this; it must be on before the first page process */
	webkit_web_context_set_sandbox_enabled(wctx, TRUE);
	if (g_file_test(ext_dir(), G_FILE_TEST_IS_DIR))
		webkit_web_context_add_path_to_sandbox(wctx, ext_dir(), TRUE);

	ext = g_strdup_printf("%s" PS XT_EXT_FILE, ext_dir());
	if (!g_file_test(ext, G_FILE_TEST_IS_REGULAR))
		startpage_add("can't find %s: force_https, referer, "
		    "do_not_track, user_agent, http_accept, "
		    "reject_cookie_banners and "
		    "enable_js_host_whitelist have no effect",
		    ext);
	g_free(ext);

	g_signal_connect(wctx, "initialize-web-extensions",
	    G_CALLBACK(init_ext_cb), NULL);
	g_signal_connect(wctx, "download-started",
	    G_CALLBACK(webview_download_cb), NULL);

	wk2_set_cache_model();
	wk2_set_tls_policy();
	wk2_set_spelling();
}
