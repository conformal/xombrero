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

#define XT_REJECT_FILE		("rejected.txt")
#define XT_COOKIE_FILE		("cookies.txt")
#define XT_COOKIE_KEEP_FILE	("cookies.keep")
#define XT_COOKIE_NO_FILE	("/dev/null")
#define XT_COOKIE_QUIT_TIMEOUT	(5)	/* seconds */

/*
 * The network process owns the cookies.  We keep a copy for the about pages
 * and remove the cookies that are not white listed when the jar changes.
 *
 * The network process writes all cookies to the cookie file.  With the cookie
 * white list, only the cookies of persistent entries can stay there after the
 * session.  We remove the other cookies from the file when we quit.  The keep
 * file has the patterns of the persistent entries.  It shows the next start
 * what to remove after a crash, also if the white list is off at that time.
 */
GList			*cookies;
static int		refreshing, refresh_again;

static WebKitCookieManager *
cookie_manager(void)
{
	return (webkit_website_data_manager_get_cookie_manager(wdm));
}

static int
cookie_cmp(gconstpointer a, gconstpointer b)
{
	int			rv;

	rv = strcmp(soup_cookie_get_domain((SoupCookie *)a),
	    soup_cookie_get_domain((SoupCookie *)b));
	if (rv == 0)
		rv = strcmp(soup_cookie_get_name((SoupCookie *)a),
		    soup_cookie_get_name((SoupCookie *)b));
	return (rv);
}

static void
log_rejected_cookie(SoupCookie *c)
{
	FILE			*f;
	const char		*domain = soup_cookie_get_domain(c);
	GDateTime		*exp = soup_cookie_get_expires(c);

	blocked_cookies++;
	if (!save_rejected_cookies)
		return;
	if ((f = fopen(rc_fname, "a+")) == NULL) {
		show_oops(NULL, "can't open reject cookie file");
		return;
	}
	fprintf(f, "%s%s\t%s\t%s\t%s\t%lld\t%s\t%s\n",
	    soup_cookie_get_http_only(c) ? "#HttpOnly_" : "", domain,
	    *domain == '.' ? "TRUE" : "FALSE", soup_cookie_get_path(c),
	    soup_cookie_get_secure(c) ? "TRUE" : "FALSE",
	    exp ? (long long)g_date_time_to_unix(exp) : 0,
	    soup_cookie_get_name(c), soup_cookie_get_value(c));
	fclose(f);
}

static void
cookies_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	WebKitCookieManager	*cm = WEBKIT_COOKIE_MANAGER(o);
	GList			*l, *all, *keep = NULL;
	GError			*gerr = NULL;
	SoupCookie		*c;
	GDateTime		*when, *exp;

	refreshing = 0;
	all = webkit_cookie_manager_get_all_cookies_finish(cm, res, &gerr);
	if (gerr) {
		DNPRINTF(XT_D_COOKIE, "%s: %s\n", __func__, gerr->message);
		g_error_free(gerr);
		return;
	}

	for (l = all; l; l = l->next) {
		c = l->data;
		if (enable_cookie_whitelist && !allow_volatile_cookies &&
		    wl_find(soup_cookie_get_domain(c), &c_wl) == NULL) {
			log_rejected_cookie(c);
			webkit_cookie_manager_delete_cookie(cm, c, NULL, NULL,
			    NULL);
			soup_cookie_free(c);
		} else {
			/* the changed signal comes again, but with a date */
			if (session_timeout && !read_only_cookies &&
			    soup_cookie_get_expires(c) == NULL) {
				when = g_date_time_new_now_utc();
				exp = g_date_time_add_seconds(when,
				    session_timeout);
				soup_cookie_set_expires(c, exp);
				g_date_time_unref(exp);
				g_date_time_unref(when);
				webkit_cookie_manager_add_cookie(cm, c, NULL,
				    NULL, NULL);
			}
			keep = g_list_prepend(keep, c);
		}
	}
	g_list_free(all);

	g_list_free_full(cookies, (GDestroyNotify)soup_cookie_free);
	cookies = g_list_sort(keep, cookie_cmp);

	if (refresh_again) {
		refresh_again = 0;
		cookies_refresh();
	}
}

void
cookies_refresh(void)
{
	if (refreshing) {
		refresh_again = 1;
		return;
	}
	refreshing = 1;
	webkit_cookie_manager_get_all_cookies(cookie_manager(), NULL,
	    cookies_cb, NULL);
}

static void
cookie_delete(GList *l)
{
	webkit_cookie_manager_delete_cookie(cookie_manager(), l->data, NULL,
	    NULL, NULL);
	soup_cookie_free(l->data);
	cookies = g_list_delete_link(cookies, l);
}

int
remove_cookie(int index)
{
	GList			*l;

	/* ids start at 1 */
	if (index < 1 || (l = g_list_nth(cookies, index - 1)) == NULL)
		return (1);
	cookie_delete(l);

	return (0);
}

int
remove_cookie_domain(int domain_id)
{
	GList			*l, *next;
	char			*last = g_strdup("");
	const char		*domain;
	int			count = 0, rv = 1;

	for (l = cookies; l; l = next) {
		next = l->next;
		domain = soup_cookie_get_domain(l->data);
		if (strcmp(last, domain)) {
			count++;
			g_free(last);
			last = g_strdup(domain);
		}
		if (count > domain_id)
			break;
		if (count == domain_id) {
			cookie_delete(l);
			rv = 0;
		}
	}
	g_free(last);

	return (rv);
}

int
remove_cookie_all(void)
{
	if (cookies == NULL)
		return (1);
	while (cookies)
		cookie_delete(cookies);

	return (0);
}

void
cookies_set_policy(void)
{
	WebKitCookieAcceptPolicy	p;

	if (wdm == NULL)
		return;
	if (cookies_enabled == 0 || cookie_policy == XT_COOKIE_NEVER)
		p = WEBKIT_COOKIE_POLICY_ACCEPT_NEVER;
	else if (enable_cookie_whitelist && TAILQ_EMPTY(&c_wl) &&
	    !allow_volatile_cookies && !save_rejected_cookies)
		/* no cookie can stay, so do not store it for a short time */
		p = WEBKIT_COOKIE_POLICY_ACCEPT_NEVER;
	else if (cookie_policy == XT_COOKIE_NO_THIRD_PARTY)
		p = WEBKIT_COOKIE_POLICY_ACCEPT_NO_THIRD_PARTY;
	else
		p = WEBKIT_COOKIE_POLICY_ACCEPT_ALWAYS;
	webkit_cookie_manager_set_accept_policy(cookie_manager(), p);
}

static char *
cookie_path(const char *name)
{
	return (g_strdup_printf("%s" PS "%s", work_dir, name));
}

/* read the patterns of the previous session; returns 0 if there is no file */
static int
keep_load(struct wl_list *keep)
{
	char			*file, *s = NULL, **sv;
	int			i, rv = 0;

	TAILQ_INIT(keep);
	file = cookie_path(XT_COOKIE_KEEP_FILE);
	if (g_file_get_contents(file, &s, NULL, NULL)) {
		sv = g_strsplit(s, "\n", -1);
		for (i = 0; sv[i]; i++)
			wl_add(sv[i], keep, XT_WL_REGEX);
		g_strfreev(sv);
		g_free(s);
		rv = 1;
	}
	g_free(file);

	return (rv);
}

/* write the patterns for the next start */
static void
keep_save(void)
{
	struct wl_entry		*w;
	GString			*s;
	GError			*gerr = NULL;
	char			*file;

	if (read_only_cookies)
		return;

	file = cookie_path(XT_COOKIE_KEEP_FILE);
	if (enable_cookie_whitelist) {
		s = g_string_new("");
		TAILQ_FOREACH(w, &c_wl, entry)
			if (w->handy)
				g_string_append_printf(s, "%s\n", w->rx);
		if (!g_file_set_contents(file, s->str, -1, &gerr)) {
			warnx("%s: %s", __func__, gerr->message);
			g_error_free(gerr);
		}
		g_string_free(s, TRUE);
	} else
		unlink(file);
	g_free(file);
}

/* the cookies of this domain can stay after the session */
static int
cookie_stays(const char *domain, struct wl_list *keep)
{
	struct wl_entry		*w;

	TAILQ_FOREACH(w, &c_wl, entry)
		if (w->handy && !regexec(w->re, domain, 0, NULL, 0))
			return (1);

	return (!enable_cookie_whitelist && wl_find(domain, keep) != NULL);
}

/*
 * Remove the cookies that can't stay from the cookie file.  The network
 * process must not use the file while this runs.  Returns 0 on success.
 */
static int
cookies_purge(void)
{
	struct wl_list		keep;
	GString			*o = NULL;
	GError			*gerr = NULL;
	char			*file, *s = NULL, **sv = NULL, *d;
	int			i, crashed, removed = 0, rv = 0;

	crashed = keep_load(&keep);
	file = cookie_path(XT_COOKIE_FILE);
	if ((!crashed && !enable_cookie_whitelist) ||
	    !g_file_get_contents(file, &s, NULL, NULL))
		goto done;

	/* one cookie in each line; the domain is the first field */
	o = g_string_new("");
	sv = g_strsplit(s, "\n", -1);
	for (i = 0; sv[i]; i++) {
		d = sv[i];
		if (g_str_has_prefix(d, "#HttpOnly_"))
			d += strlen("#HttpOnly_");
		if (*d != '\0' && *d != '#') {
			d = g_strndup(d, strcspn(d, "\t"));
			if (!cookie_stays(d, &keep)) {
				g_free(d);
				removed = 1;
				continue;
			}
			g_free(d);
		}
		g_string_append_printf(o, "%s%s", sv[i], sv[i + 1] ? "\n" : "");
	}
	if (removed && !g_file_set_contents_full(file, o->str, o->len,
	    G_FILE_SET_CONTENTS_CONSISTENT, 0600, &gerr)) {
		warnx("%s: %s", __func__, gerr->message);
		g_error_free(gerr);
		rv = 1;
	}
done:
	while (!TAILQ_EMPTY(&keep))
		wl_remove(TAILQ_FIRST(&keep), &keep);
	if (o)
		g_string_free(o, TRUE);
	g_strfreev(sv);
	g_free(s);
	g_free(file);

	return (rv);
}

/* use the saved cookies but never write the file */
static void
cookies_load_read_only(void)
{
	struct wl_list		keep;
	SoupCookieJar		*jar;
	GSList			*l, *all;
	const char		*domain;
	char			*file;
	int			crashed;

	crashed = keep_load(&keep);
	file = cookie_path(XT_COOKIE_FILE);
	jar = soup_cookie_jar_text_new(file, TRUE);
	all = soup_cookie_jar_all_cookies(jar);
	for (l = all; l; l = l->next) {
		domain = soup_cookie_get_domain(l->data);
		if ((!crashed && !enable_cookie_whitelist) ||
		    cookie_stays(domain, &keep))
			webkit_cookie_manager_add_cookie(cookie_manager(),
			    l->data, NULL, NULL, NULL);
	}
	g_slist_free_full(all, (GDestroyNotify)soup_cookie_free);
	g_object_unref(jar);
	g_free(file);
	while (!TAILQ_EMPTY(&keep))
		wl_remove(TAILQ_FIRST(&keep), &keep);
}

/*
 * WebKit also sends the cookies that it has when its policy is never, so
 * cookies_enabled selects which cookies it has.
 */
void
cookies_set_enabled(void)
{
	char			*file;

	if (wdm == NULL)
		return;

	cookies_set_policy();
	if (read_only_cookies) {
		if (cookies_enabled)
			cookies_load_read_only();
		else
			webkit_cookie_manager_replace_cookies(cookie_manager(),
			    NULL, NULL, NULL, NULL);
	} else {
		file = cookies_enabled ? cookie_path(XT_COOKIE_FILE) :
		    g_strdup(XT_COOKIE_NO_FILE);
		webkit_cookie_manager_set_persistent_storage(cookie_manager(),
		    file, WEBKIT_COOKIE_PERSISTENT_STORAGE_TEXT);
		g_free(file);
	}
	cookies_refresh();
}

/* the white list or its mode changed */
void
cookies_wl_changed(void)
{
	if (wdm == NULL)
		return;
	cookies_set_policy();
	keep_save();
	cookies_refresh();
}

void
setup_cookies(void)
{
	if (save_rejected_cookies)
		snprintf(rc_fname, sizeof rc_fname, "%s" PS "%s", work_dir,
		    XT_REJECT_FILE);

	/* after an error the keep file stays for the next start */
	if (!read_only_cookies && cookies_purge() == 0)
		keep_save();

	g_signal_connect(cookie_manager(), "changed",
	    G_CALLBACK(cookies_refresh), NULL);
	cookies_set_enabled();
}

static gboolean
quit_timeout_cb(gpointer data)
{
	/* the next start removes the cookies */
	warnx("no answer from the network process");
	gtk_main_quit();
	return (FALSE);
}

static void
quit_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	char			*file;

	/* the network process does not use the cookie file now */
	if (cookies_purge() == 0) {
		file = cookie_path(XT_COOKIE_KEEP_FILE);
		unlink(file);
		g_free(file);
	}
	gtk_main_quit();
}

/* end the main loop, but first remove the cookies that can't stay */
void
cookies_quit(void)
{
	static int		quitting;

	if (quitting)
		return;
	quitting = 1;

	if (wdm == NULL || read_only_cookies || !enable_cookie_whitelist) {
		gtk_main_quit();
		return;
	}

	g_signal_handlers_disconnect_by_func(cookie_manager(),
	    cookies_refresh, NULL);
	cookies_enabled = 0;
	cookies_set_policy();
	webkit_cookie_manager_set_persistent_storage(cookie_manager(),
	    XT_COOKIE_NO_FILE, WEBKIT_COOKIE_PERSISTENT_STORAGE_TEXT);
	/* the answer comes after the network process obeyed */
	webkit_cookie_manager_get_all_cookies(cookie_manager(), NULL, quit_cb,
	    NULL);
	g_timeout_add_seconds(XT_COOKIE_QUIT_TIMEOUT, quit_timeout_cb, NULL);
}
