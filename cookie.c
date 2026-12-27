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

/*
 * The network process owns the cookies.  We keep a copy for the about pages
 * and remove the cookies that are not white listed when the jar changes.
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
	static int		first = 1;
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
		/*
		 * The first run also removes what the previous session left
		 * behind: volatile cookies and session white list cookies.
		 */
		if (enable_cookie_whitelist &&
		    wl_find(soup_cookie_get_domain(c), &c_wl) == NULL &&
		    (first || !allow_volatile_cookies)) {
			if (!first)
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
	first = 0;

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
	else if (cookie_policy == XT_COOKIE_NO_THIRD_PARTY)
		p = WEBKIT_COOKIE_POLICY_ACCEPT_NO_THIRD_PARTY;
	else
		p = WEBKIT_COOKIE_POLICY_ACCEPT_ALWAYS;
	webkit_cookie_manager_set_accept_policy(cookie_manager(), p);
}

void
setup_cookies(void)
{
	char			file[PATH_MAX];
	SoupCookieJar		*jar;
	GSList			*l, *all;

	cookies_set_policy();
	if (cookies_enabled == 0)
		return;

	if (save_rejected_cookies)
		snprintf(rc_fname, sizeof rc_fname, "%s" PS "%s", work_dir,
		    XT_REJECT_FILE);

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_COOKIE_FILE);
	if (read_only_cookies) {
		/* use the saved cookies but never write the file */
		jar = soup_cookie_jar_text_new(file, TRUE);
		all = soup_cookie_jar_all_cookies(jar);
		for (l = all; l; l = l->next)
			webkit_cookie_manager_add_cookie(cookie_manager(),
			    l->data, NULL, NULL, NULL);
		g_slist_free_full(all, (GDestroyNotify)soup_cookie_free);
		g_object_unref(jar);
	} else
		webkit_cookie_manager_set_persistent_storage(cookie_manager(),
		    file, WEBKIT_COOKIE_PERSISTENT_STORAGE_TEXT);

	g_signal_connect(cookie_manager(), "changed",
	    G_CALLBACK(cookies_refresh), NULL);
	cookies_refresh();
}
