/*
 * Copyright (c) 2026 Marco Peereboom <marco@peereboom.us>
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
 * The ad blocker.  WebKit has a filter for the requests and the elements of a
 * page.  It compiles the rules one time and keeps the result in a store.  We
 * get the lists, convert them in adlist.c, and select which pages use the
 * filters.
 */

#include <xombrero.h>

#define XT_AB_DIR		"adblock"
#define XT_AB_FILE		"source"	/* see ab_source() */
#define XT_AB_TRIED		"tried"		/* the same, after an error */
#define XT_AB_OWN		"adblock.txt"	/* the rules of the user */
#define XT_AB_AGE		(7 * 24 * 60 * 60)
#define XT_AB_CHECK		(10 * 60)
#define XT_AB_POST		"adblock-post"
#define XT_AB_TIME		(5 * 60)
#define XT_AB_MAX		(32 * 1024 * 1024)
#define XT_AB_READ		(64 * 1024)
#define XT_AB_BLOCKED		(104)	/* policy error, not in the API */

/* rules that the lists do not have */
static const char	ab_gaps[] =
    /* the question about cookies, and an ad that looks like a story */
    "||consentmanager.net^$domain=slashdot.org|sourceforge.net\n"
    "slashdot.org##article:has(.ntv-sponsored-disclaimer)\n";

struct ab_fetch {
	SoupSession		*session;
	SoupMessage		*msg;
	GInputStream		*in;
	GCancellable		*cancel;
	GString			*text;		/* of the present list */
	char			**list;		/* the text of each one, or NULL */
	gsize			size;		/* of all lists */
	char			*more;		/* rules of the user and ours */
	char			*from;		/* the value of adblock_url */
	char			**uri;
	int			i;		/* the present one */
	guint			timer;
	char			*why;		/* a list did not come */
	int			user;		/* the user waits */
	int			off;		/* the settings changed */
	GString			*json[2];
	WebKitUserContentFilter	*new[2];
	int			rules;
	long long		own;		/* date of the user's rules */
};

/* two filters: a rule that permits has an effect only in its own filter */
static const char			*ab_name[2] = { "hide", "block" };
static WebKitUserContentFilter		*ab_filter[2];
static WebKitUserContentFilterStore	*ab_store;
static struct ab_fetch			*ab_now;
static int				ab_loaded;	/* store was read */
static char				*ab_note;	/* for the status bar */
static guint				ab_serial;	/* 0: no filter */

static void	ab_send(void);
static void	ab_next(void);
static void	ab_save(int);
static void	ab_convert(void);
static void	ab_fetch(int);
static gboolean	ab_check(gpointer);

static guint
ab_get(struct tab *t, int i)
{
	return (GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(t->ucm),
	    ab_name[i])));
}

/* use the filters with these serial numbers in the tab; 0 is none */
static void
ab_set(struct tab *t, guint hide, guint block)
{
	guint			on[2] = { hide, block };
	int			i;

	for (i = 0; i < LENGTH(ab_filter); i++) {
		if (ab_get(t, i) == on[i])
			continue;
		webkit_user_content_manager_remove_filter_by_id(t->ucm,
		    ab_name[i]);
		if (on[i])
			webkit_user_content_manager_add_filter(t->ucm,
			    ab_filter[i]);
		g_object_set_data(G_OBJECT(t->ucm), ab_name[i],
		    GUINT_TO_POINTER(on[i]));
	}
}

/*
 * Select the filter for the page that comes next in this tab.  This runs before
 * WebKit shows the page, like the settings for scripts.
 */
void
adblock_apply(struct tab *t, const char *uri)
{
	struct xt_uri		*u;
	guint			on = 0;

	/* a window without an address shares the filter with its opener */
	if (uri == NULL || !strcmp(uri, "about:blank"))
		return;

	u = xt_uri_new(uri);
	if (enable_adblock && xt_uri_valid_for_http(u) &&
	    wl_find(u->host, &adblock_wl) == NULL)
		on = ab_serial;
	xt_uri_free(u);

	if (t->sbe.adblock)
		gtk_label_set_text(GTK_LABEL(t->sbe.adblock),
		    on ? "adblock" : "");
	ab_set(t, on, on);
}

/*
 * WebKit already hides elements for the request of a page, and
 * apply_page_state() runs at its response.  So a permitted site must not have
 * that filter now.  WebKit does not say if this is a frame, so the filter for
 * requests stays: the scripts of the page around a frame must not load.  The
 * response of a frame sets the state of the page again.
 *
 * After a redirect it is too late: WebKit keeps the elements of the first
 * request.  So this loads the address again and returns 1; then this request
 * must not go out.  A load that the page started without the user goes on,
 * because the new load has the rights of the user.
 */
int
adblock_request(struct tab *t, WebKitNavigationAction *na)
{
	WebKitURIRequest	*r = webkit_navigation_action_get_request(na);
	const char		*uri = webkit_uri_request_get_uri(r);
	const char		*method = webkit_uri_request_get_http_method(r);
	int			get, hide = ab_get(t, 0) != 0;

	if (wl_find_uri(uri, &adblock_wl) == NULL)
		return (0);
	get = method == NULL || !strcmp(method, "GET");
	/* for adblock_failed() */
	g_object_set_data_full(G_OBJECT(t->wv), XT_AB_POST,
	    get ? NULL : g_strdup(uri), g_free);
	ab_set(t, 0, ab_get(t, 1));

	/* only the main frame changes the address of the view */
	return (hide && get && webkit_navigation_action_is_redirect(na) &&
	    t->load_status == XT_LOAD_PROVISIONAL &&
	    (t->load_by == XT_LO_USER || t->load_by == XT_LO_CLICK) &&
	    !g_strcmp0(webkit_web_view_get_uri(t->wv), uri));
}

/*
 * A list can block the address of a permitted site itself.  Only a page comes
 * here, not a frame, and no request went out.  So load it again without the
 * filter; returns 1 then.  WebKit does not give us the data of a form, so why
 * tells the user about it.
 */
int
adblock_failed(struct tab *t, const char *uri, GError *gerr, const char **why)
{
	if (!g_error_matches(gerr, WEBKIT_POLICY_ERROR, XT_AB_BLOCKED) ||
	    ab_get(t, 1) == 0 || wl_find_uri(uri, &adblock_wl) == NULL)
		return (0);
	if (!g_strcmp0(g_object_get_data(G_OBJECT(t->wv), XT_AB_POST), uri)) {
		*why = "The ad filter stopped this form, and the site did not "
		    "get it. The command \"set enable_adblock=0\" switches the "
		    "filter off. Then go back and send the form again.";
		return (0);
	}
	ab_set(t, 0, 0);
	webkit_web_view_load_uri(t->wv, uri);

	return (1);
}

/* the filter, the setting or the whitelist changed */
void
adblock_changed(void)
{
	struct tab		*t;

	TAILQ_FOREACH(t, &tabs, entry)
		adblock_apply(t, t->page_uri);
}

/* use these filters if there are two; takes the references */
static void
ab_use(WebKitUserContentFilter **new)
{
	int			i;

	for (i = 0; i < LENGTH(ab_filter); i++) {
		if (new[0] && new[1]) {
			if (ab_filter[i])
				webkit_user_content_filter_unref(ab_filter[i]);
			ab_filter[i] = new[i];
		} else if (new[i])
			webkit_user_content_filter_unref(new[i]);
	}
	if (new[0] && new[1])
		ab_serial++;
	new[0] = new[1] = NULL;
	adblock_changed();
}

static char *
ab_path(const char *name)
{
	return (g_build_filename(work_dir, XT_AB_DIR, name, NULL));
}

/* the date of the file with the rules of the user, 0 if there is none */
static long long
ab_own(char **file)
{
	struct stat		sb;

	*file = g_build_filename(work_dir, XT_AB_OWN, NULL);

	return (stat(*file, &sb) == -1 ? 0 : (long long)sb.st_mtime);
}

/* the file has the values of ab_source() */
static void
ab_source_set(const char *name, int rules, long long own, const char *from)
{
	char			*file = ab_path(name), *s;
	GError			*gerr = NULL;

	s = g_strdup_printf("%d %lld %s", rules, own, from);
	if (!g_file_set_contents(file, s, -1, &gerr)) {
		warnx("%s: %s", __func__, gerr->message);
		g_error_free(gerr);
	}
	g_free(s);
	g_free(file);
}

/*
 * Returns the number of rules that we use, or of errors.  The file also has the
 * date of the user's rules in them, and the address of the lists.
 */
static int
ab_source(const char *name, char **from, long long *own)
{
	char			*file = ab_path(name), *s = NULL;
	int			rules = 0, n = 0;

	*from = NULL;
	*own = 0;
	if (g_file_get_contents(file, &s, NULL, NULL) &&
	    sscanf(s, "%d %lld %n", &rules, own, &n) == 2 && n)
		*from = g_strdup(s + n);
	g_free(s);
	g_free(file);

	return (rules);
}

/*
 * Say one time in the status bar what is wrong.  A page that loads
 * would replace the text, so this also runs at its end.
 */
void
adblock_note(struct tab *t)
{
	if (ab_note == NULL || t != get_current_tab())
		return;
	set_status(t, "%s", ab_note);
	g_clear_pointer(&ab_note, g_free);
}

static void
ab_say(const char *msg)
{
	struct tab		*t;

	g_free(ab_note);
	ab_note = g_strdup(msg);
	if ((t = get_current_tab()) != NULL &&
	    t->load_status == XT_LOAD_FINISHED)
		adblock_note(t);
}

/* an old filter is not worth a message in the window */
static void
ab_warn(const char *msg)
{
	warnx("%s", msg);
	if (ab_serial == 0)
		ab_say(msg);
}

/* count the errors, see ab_wait() */
static void
ab_tried(const char *from)
{
	char			*s;
	long long		own, now = ab_own(&s);
	int			n;

	g_free(s);
	n = ab_source(XT_AB_TRIED, &s, &own);
	if (g_strcmp0(s, from) || own != now)
		n = 0;
	g_free(s);
	ab_source_set(XT_AB_TRIED, CLAMP(n, 0, 2) + 1, now, from);
}

/* also the end after an error; the filter that we have stays */
static void
ab_fetch_end(const char *why)
{
	struct ab_fetch		*f = ab_now;
	GString			*left = g_string_new(NULL);
	char			*msg;
	int			i, off = f->off, user = f->user;

	ab_now = NULL;
	for (i = 0; f->uri[i]; i++) {
		if (f->list[i] && *f->list[i] == '\0')
			g_string_append_printf(left, " %s", f->uri[i]);
		g_free(f->list[i]);
	}
	if (off)
		;
	else if (why || f->why)
		ab_tried(f->from);
	else {
		msg = ab_path(XT_AB_TRIED);
		unlink(msg);
		g_free(msg);
	}
	msg = why ? g_strdup_printf("no new ad filter: %s", why) :
	    g_strdup_printf("the ad filter is new and has %d rules%s%s",
	    f->rules, left->len ? ", but there are too many for" : "",
	    left->str);
	if (off)
		;
	else if (f->user)
		show_oops(NULL, "%s", msg);
	else if (why)
		ab_warn(msg);
	else if (left->len) {
		warnx("%s", msg);
		ab_say(msg);
	}
	g_free(msg);
	g_string_free(left, TRUE);

	if (f->timer)
		g_source_remove(f->timer);
	for (i = 0; i < LENGTH(f->json); i++) {
		if (f->json[i])
			g_string_free(f->json[i], TRUE);
		if (f->new[i])
			webkit_user_content_filter_unref(f->new[i]);
	}
	g_clear_object(&f->in);
	g_clear_object(&f->msg);
	g_clear_object(&f->session);
	g_clear_object(&f->cancel);
	g_string_free(f->text, TRUE);
	g_strfreev(f->uri);
	g_free(f->from);
	g_free(f->why);
	g_free(f->more);
	g_free(f->list);
	g_free(f);
	if (plugin && plugin->filter)
		plugin->filter(0);

	/* the settings can be different now */
	if (off && user && enable_adblock)
		ab_fetch(1);
	else if (off)
		ab_check(NULL);
}

/*
 * This list did not come.  The lists that we have are better than new ones
 * without it, but a first start uses the others.
 */
static void
ab_skip(const char *why)
{
	struct ab_fetch		*f = ab_now;
	char			*s;

	s = g_strdup_printf("%s: %s", f->uri[f->i], why);
	if (ab_serial || f->off)
		ab_fetch_end(s);
	else {
		warnx("%s", s);
		g_free(f->why);
		f->why = s;
		g_string_truncate(f->text, 0);
		ab_next();
		return;
	}
	g_free(s);
}

static void
ab_skip_error(GError *gerr)
{
	ab_skip(gerr->message);
	g_error_free(gerr);
}

static void
ab_save_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct ab_fetch		*f = ab_now;
	int			i = GPOINTER_TO_INT(data);
	GError			*gerr = NULL;

	f->new[i] = webkit_user_content_filter_store_save_finish(ab_store, res,
	    &gerr);
	if (f->new[i] == NULL) {
		ab_fetch_end(gerr->message);
		g_error_free(gerr);
		return;
	}
	if (++i < LENGTH(f->new)) {
		ab_save(i);
		return;
	}
	ab_use(f->new);

	/* without an address ab_check() asks for all lists again */
	ab_source_set(XT_AB_FILE, f->rules, f->own, f->why ? "" : f->from);
	ab_fetch_end(NULL);
}

static void
ab_save(int i)
{
	GBytes			*b;

	b = g_string_free_to_bytes(ab_now->json[i]);
	ab_now->json[i] = NULL;
	webkit_user_content_filter_store_save(ab_store, ab_name[i], b, NULL,
	    ab_save_cb, GINT_TO_POINTER(i));
	g_bytes_unref(b);
}

/* go on with the next list, or with the result */
static void
ab_next(void)
{
	struct ab_fetch		*f = ab_now;

	if (f->uri[++f->i])
		ab_send();
	else
		ab_convert();
}

/* large lists take some time, and the window must not wait */
static void
ab_convert_thread(GTask *task, gpointer o, gpointer data, GCancellable *cancel)
{
	struct ab_fetch		*f = data;

	f->rules = adlist_convert(f->list, g_strv_length(f->uri), f->more,
	    &f->json[0], &f->json[1]);
	g_task_return_boolean(task, TRUE);
}

/* a bad list must not replace a good one */
static void
ab_convert_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct ab_fetch		*f = ab_now;
	char			*from;
	long long		own;
	int			old = ab_source(XT_AB_FILE, &from, &own);

	if (g_strcmp0(from, f->from) || ab_serial == 0)
		old = 0;
	g_free(from);
	/* both filters belong together, so from here on nothing stops it */
	if (f->off)
		ab_fetch_end("the settings changed");
	else if (f->rules == -1)
		ab_fetch_end(XT_AB_OWN " has too many rules");
	else if (f->rules == 0)
		ab_fetch_end(f->why ? f->why :
		    "the lists have no rules, or too many");
	else if (f->rules < old / 2 && !f->user)
		ab_fetch_end("the lists have less than half of the old rules; "
		    "the command \"adblock update\" accepts it");
	else
		ab_save(0);
}

/* all lists are here */
static void
ab_convert(void)
{
	struct ab_fetch		*f = ab_now;
	GTask			*task;
	char			*file, *s = NULL;

	f->own = ab_own(&file);
	g_file_get_contents(file, &s, NULL, NULL);
	g_free(file);
	f->more = g_strconcat(ab_gaps, s, NULL);
	g_free(s);
	/* only the thread uses these until ab_convert_cb() */
	task = g_task_new(NULL, NULL, ab_convert_cb, NULL);
	g_task_set_task_data(task, f, NULL);
	g_task_run_in_thread(task, ab_convert_thread);
	g_object_unref(task);
}

static void
ab_read_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct ab_fetch		*f = ab_now;
	GBytes			*b;
	GError			*gerr = NULL;
	gsize			len;

	b = g_input_stream_read_bytes_finish(f->in, res, &gerr);
	if (b == NULL) {
		ab_skip_error(gerr);
		return;
	}
	len = g_bytes_get_size(b);
	g_string_append_len(f->text, g_bytes_get_data(b, NULL), len);
	g_bytes_unref(b);
	if (f->size + f->text->len > XT_AB_MAX)
		ab_skip("the list is too large");
	else if (len)
		g_input_stream_read_bytes_async(f->in, XT_AB_READ,
		    G_PRIORITY_LOW, f->cancel, ab_read_cb, NULL);
	else if ((*f->text->str != '[' && *f->text->str != '!') ||
	    memchr(f->text->str, '\0', f->text->len))
		/* for example the login page of a network, or nothing */
		ab_skip("this is not a filter list");
	else {
		f->size += f->text->len;
		f->list[f->i] = g_string_free(f->text, FALSE);
		f->text = g_string_new(NULL);
		ab_next();
	}
}

static void
ab_send_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct ab_fetch		*f = ab_now;
	GError			*gerr = NULL;
	char			*s;

	f->in = soup_session_send_finish(f->session, res, &gerr);
	if (f->in == NULL)
		ab_skip_error(gerr);
	else if (soup_message_get_status(f->msg) != SOUP_STATUS_OK) {
		s = g_strdup_printf("the server answers %d",
		    soup_message_get_status(f->msg));
		ab_skip(s);
		g_free(s);
	} else
		g_input_stream_read_bytes_async(f->in, XT_AB_READ,
		    G_PRIORITY_LOW, f->cancel, ab_read_cb, NULL);
}

static gboolean
ab_time_cb(gpointer data)
{
	ab_now->timer = 0;
	g_cancellable_cancel(ab_now->cancel);
	return (G_SOURCE_REMOVE);
}

/* the system does not trust the server, but ssl_ca_file can */
static gboolean
ab_cert_cb(SoupMessage *m, GTlsCertificate *cert, GTlsCertificateFlags flags,
    gpointer data)
{
	return (strlen(ssl_ca_file) &&
	    wk2_ca_check(cert, ab_now->uri[ab_now->i]) == 0);
}

/* ask for the next list */
static void
ab_send(void)
{
	struct ab_fetch		*f = ab_now;
	const char		*uri = f->uri[f->i];

	g_clear_object(&f->in);
	g_clear_object(&f->msg);
	if (g_str_has_prefix(uri, "https://"))
		f->msg = soup_message_new("GET", uri);
	if (f->msg == NULL) {
		ab_skip("adblock_url needs a https address");
		return;
	}
	/* a different address could be http */
	soup_message_add_flags(f->msg, SOUP_MESSAGE_NO_REDIRECT);
	g_signal_connect(f->msg, "accept-certificate", G_CALLBACK(ab_cert_cb),
	    NULL);
	soup_session_send_async(f->session, f->msg, G_PRIORITY_LOW, f->cancel,
	    ab_send_cb, NULL);
}

/* returns 1 if the file is not older than age, and is for these settings */
static int
ab_fresh(const char *name, time_t age)
{
	struct stat		sb;
	char			*file = ab_path(name), *from, *s;
	long long		own;
	time_t			now = time(NULL);
	int			rv;

	ab_source(name, &from, &own);
	own -= ab_own(&s);
	rv = g_strcmp0(from, adblock_url) == 0 && own == 0 &&
	    stat(file, &sb) == 0 && sb.st_mtime <= now &&
	    now - sb.st_mtime <= age;
	g_free(s);
	g_free(from);
	g_free(file);

	return (rv);
}

/*
 * Returns 1 if it is too early to ask the servers again after an error: 1 hour,
 * then 6 hours, then 1 day.  A new start does not change this.
 */
static int
ab_wait(void)
{
	static const int	hours[] = { 0, 1, 6, 24 };
	char			*from;
	long long		own;
	int			n = ab_source(XT_AB_TRIED, &from, &own);

	g_free(from);

	return (ab_fresh(XT_AB_TRIED, hours[CLAMP(n, 0, 3)] * 60 * 60));
}

/* get the lists, without the cookies of the user */
static void
ab_fetch(int user)
{
	struct ab_fetch		*f;
	GProxyResolver		*proxy = NULL;

	if (ab_now) {
		ab_now->user |= user;
		return;
	}
	ab_now = f = g_malloc0(sizeof *f);
	f->user = user;
	f->from = g_strdup(adblock_url);
	f->uri = g_strsplit(adblock_url, " ", -1);
	f->list = g_new0(char *, g_strv_length(f->uri) + 1);
	f->text = g_string_new(NULL);
	if (http_proxy)
		proxy = g_simple_proxy_resolver_new(http_proxy, proxy_exclude);
	f->session = soup_session_new_with_options("proxy-resolver", proxy,
	    "timeout", 60, NULL);
	g_clear_object(&proxy);
	f->cancel = g_cancellable_new();
	f->timer = g_timeout_add_seconds(XT_AB_TIME, ab_time_cb, NULL);
	/* a server that did not answer today can take long again */
	if (plugin && plugin->filter && ab_serial == 0 &&
	    !ab_fresh(XT_AB_TRIED, 24 * 60 * 60))
		plugin->filter(1);
	ab_send();
}

/* get new lists if there are none, or if they are old or not of adblock_url */
static gboolean
ab_check(gpointer data)
{
	if (!enable_adblock || ab_loaded < LENGTH(ab_filter))
		return (G_SOURCE_CONTINUE);
	if ((ab_serial == 0 || !ab_fresh(XT_AB_FILE, XT_AB_AGE)) && !ab_wait())
		ab_fetch(0);

	return (G_SOURCE_CONTINUE);
}

static void
ab_load_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	static WebKitUserContentFilter	*new[2];

	/* without a list this is an error, and ab_check() gets one */
	new[GPOINTER_TO_INT(data)] =
	    webkit_user_content_filter_store_load_finish(ab_store, res, NULL);
	if (++ab_loaded < LENGTH(new))
		return;
	ab_use(new);
	ab_check(NULL);
	if (enable_adblock && ab_serial == 0 && ab_now == NULL)
		ab_warn("no ad filter: the lists did not come; the command "
		    "\"adblock update\" tries it again");
}

/* the settings changed */
void
adblock_set(void)
{
	char			*dir, *msg;
	int			i;

	if (wctx == NULL)
		return;		/* adblock_init() does it later */
	adblock_changed();
	/* no request goes out for a setting that is not in use */
	if (ab_now && (!enable_adblock || strcmp(ab_now->from, adblock_url))) {
		ab_now->off = 1;
		g_cancellable_cancel(ab_now->cancel);
	}
	if (ab_store || !enable_adblock) {
		ab_check(NULL);
		return;
	}
	dir = ab_path(NULL);
	if (g_mkdir_with_parents(dir, S_IRWXU) == -1) {
		msg = g_strdup_printf("no ad filter: %s: %s", dir,
		    strerror(errno));
		ab_warn(msg);
		g_free(msg);
		g_free(dir);
		return;
	}
	ab_store = webkit_user_content_filter_store_new(dir);
	g_free(dir);
	for (i = 0; i < LENGTH(ab_name); i++)
		webkit_user_content_filter_store_load(ab_store, ab_name[i],
		    NULL, ab_load_cb, GINT_TO_POINTER(i));
	g_timeout_add_seconds(XT_AB_CHECK, ab_check, NULL);
}

/*
 * The first page must not start before the filter is there.  WebKit maps the
 * compiled files, so this wait takes some milliseconds.
 */
void
adblock_init(void)
{
	adblock_set();
	while (ab_store && ab_loaded < LENGTH(ab_filter))
		g_main_context_iteration(NULL, TRUE);
}

/* the user wants new lists now */
void
adblock_update(struct tab *t)
{
	if (!enable_adblock)
		show_oops(t, "enable_adblock is off");
	else if (ab_store == NULL)
		show_oops(t, "there is no folder for the ad filter");
	else if (ab_loaded == LENGTH(ab_filter))
		ab_fetch(1);
}
