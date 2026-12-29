/*
 * Copyright (c) 2010, 2011 Marco Peereboom <marco@peereboom.us>
 * Copyright (c) 2011 Stevan Andjelkovic <stevan@student.chalmers.se>
 * Copyright (c) 2010, 2011 Edd Barrett <vext01@gmail.com>
 * Copyright (c) 2011 Todd T. Fries <todd@fries.net>
 * Copyright (c) 2011 Raphael Graf <r@undefined.ch>
 * Copyright (c) 2011 Michal Mazurek <akfaew@jasminek.net>
 * Copyright (c) 2012 Josh Rickmar <jrick@devio.us>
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

gchar *
find_domain(const gchar *s, int flags)
{
	struct xt_uri			*uri;
	gchar			*ret, *p;

	if (s == NULL)
		return (NULL);

	uri = xt_uri_new(s);

	if (uri == NULL)
		return (NULL);
	if (!strcmp(uri->scheme, "file")) {
		xt_uri_free(uri);
		return (g_strdup(XT_WL_LOCAL));
	}
	if (!xt_uri_valid_for_http(uri)) {
		xt_uri_free(uri);
		return (NULL);
	}

	if (flags & XT_WL_TOPLEVEL &&
	    !isdigit((unsigned char)uri->host[strlen(uri->host) - 1]))
		p = tld_get_suffix(uri->host);
	else
		p = uri->host;

	if (flags & XT_WL_TOPLEVEL)
		ret = g_strdup_printf(".%s", p);
	else	/* assume FQDN */
		ret = g_strdup(p);

	xt_uri_free(uri);

	return (ret);
}

struct wl_entry *
wl_find(const gchar *s, struct wl_list *wl)
{
	struct wl_entry		*w;
	int			local;

	if (s == NULL || strlen(s) == 0 || wl == NULL)
		return (NULL);

	local = !strcmp(s, XT_WL_LOCAL);

	TAILQ_FOREACH(w, wl, entry) {
		if (w->re == NULL)
			continue;
		/* a pattern for hosts must not permit the local files */
		if (local && strcmp(w->pat + (w->pat[0] == '.'), XT_WL_LOCAL))
			continue;
		if (!regexec(w->re, s, 0, 0, 0))
			return (w);
	}

	return (NULL);
}

/* returns 0 for a new line, 1 if the file has it already, -1 on failure */
static int
wl_save_line(struct tab *t, const char *lt)
{
	char			file[PATH_MAX], *line;
	size_t			linelen;
	int			rv = 1;
	FILE			*f;

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, runtime_settings);
	if ((f = fopen(file, "r+")) == NULL) {
		show_oops(t, "can't open file %s: %s", file,
		    strerror(errno));
		return (-1);
	}

	while (!feof(f)) {
		line = fparseln(f, &linelen, NULL, NULL, 0);
		if (line == NULL)
			continue;
		if (!strcmp(line, lt)) {
			free(line);
			goto done;
		}
		free(line);
	}

	fprintf(f, "%s\n", lt);
	rv = 0;
done:
	fclose(f);

	return (rv);
}

int
wl_save(struct tab *t, struct karg *args, int list)
{
	char			*lst_str = NULL, *lt = NULL, *dom;
	const gchar		*uri;
	struct karg		a;
	struct wl_entry		*w;

	if (t == NULL || args == NULL)
		return (1);

	if (runtime_settings[0] == '\0')
		return (1);

	switch (list) {
	case XT_WL_JAVASCRIPT:
		lst_str = "JavaScript";
		break;
	case XT_WL_COOKIE:
		lst_str = "Cookie";
		break;
	case XT_WL_PLUGIN:
		lst_str = "Plugin";
		break;
	case XT_WL_HTTPS:
		lst_str = "HTTPS";
		break;
	case XT_WL_ADBLOCK:
		lst_str = "ad";
		break;
	default:
		show_oops(t, "Invalid list id: %d", list);
		return (1);
	}

	uri = get_uri(t);
	dom = find_domain(uri, args->i);
	if (uri == NULL || dom == NULL ||
	    ((list == XT_WL_HTTPS || list == XT_WL_ADBLOCK) &&
	    !strcmp(dom, XT_WL_LOCAL)) ||
	    t->load_status == XT_LOAD_FAILED) {
		show_oops(t, "Can't add domain to %s whitelist", lst_str);
		goto done;
	}

	switch (list) {
	case XT_WL_JAVASCRIPT:
		lt = g_strdup_printf("js_wl=%s", dom);
		break;
	case XT_WL_COOKIE:
		lt = g_strdup_printf("cookie_wl=%s", dom);
		break;
	case XT_WL_PLUGIN:
		lt = g_strdup_printf("pl_wl=%s", dom);
		break;
	case XT_WL_HTTPS:
		lt = g_strdup_printf("force_https=%s", dom);
		break;
	case XT_WL_ADBLOCK:
		lt = g_strdup_printf("adblock_wl=%s", dom);
		break;
	default:
		/* can't happen */
		show_oops(t, "Invalid list id: %d", list);
		goto done;
	}

	if (wl_save_line(t, lt))
		goto done;

	a.i = XT_WL_ENABLE;
	a.i |= args->i;
	switch (list) {
	case XT_WL_JAVASCRIPT:
		w = wl_find(dom, &js_wl);
		if (w == NULL) {
			settings_add("js_wl", dom);
			w = wl_find(dom, &js_wl);
		}
		toggle_js(t, &a);
		break;

	case XT_WL_COOKIE:
		w = wl_find(dom, &c_wl);
		if (w == NULL) {
			settings_add("cookie_wl", dom);
			w = wl_find(dom, &c_wl);
		}
		toggle_cwl(t, &a);

		/* webkit saves all cookies that we do not reject */
		break;

	case XT_WL_PLUGIN:
		w = wl_find(dom, &pl_wl);
		if (w == NULL) {
			settings_add("pl_wl", dom);
			w = wl_find(dom, &pl_wl);
		}
		toggle_pl(t, &a);
		break;
	case XT_WL_HTTPS:
		w = wl_find(dom, &force_https);
		if (w == NULL) {
			settings_add("force_https", dom);
			w = wl_find(dom, &force_https);
		}
		toggle_force_https(t, &a);
		break;
	case XT_WL_ADBLOCK:
		w = wl_find(dom, &adblock_wl);
		if (w == NULL) {
			settings_add("adblock_wl", dom);
			w = wl_find(dom, &adblock_wl);
		}
		toggle_adblock(t, &a);
		break;
	default:
		abort(); /* can't happen */
	}
	if (w != NULL)
		w->handy = 1;
	if (list == XT_WL_COOKIE)
		cookies_wl_changed();

done:
	if (dom)
		g_free(dom);
	if (lt)
		g_free(lt);

	return (0);
}

int
wl_show(struct tab *t, struct karg *args, char *title, struct wl_list *wl)
{
	struct wl_entry		*w;
	char			*tmp, *body, *pat;

	body = g_strdup("");

	/* p list */
	if (args->i & XT_WL_PERSISTENT) {
		tmp = body;
		body = g_strdup_printf("%s<h2>Persistent</h2>", body);
		g_free(tmp);
		TAILQ_FOREACH(w, wl, entry) {
			if (w->handy == 0)
				continue;
			tmp = body;
			pat = html_escape(w->pat);
			body = g_strdup_printf("%s%s<br/>", body, pat);
			g_free(pat);
			g_free(tmp);
		}
	}

	/* s list */
	if (args->i & XT_WL_SESSION) {
		tmp = body;
		body = g_strdup_printf("%s<h2>Session</h2>", body);
		g_free(tmp);
		TAILQ_FOREACH(w, wl, entry) {
			if (w->handy == 1)
				continue;
			tmp = body;
			pat = html_escape(w->pat);
			body = g_strdup_printf("%s%s<br/>", body, pat);
			g_free(pat);
			g_free(tmp);
		}
	}

	tmp = get_html_page(title, body, "", 0);
	g_free(body);
	if (wl == &js_wl)
		load_webkit_string(t, tmp, XT_URI_ABOUT_JSWL, 0);
	else if (wl == &js_host_wl)
		load_webkit_string(t, tmp, XT_URI_ABOUT_JSHOSTWL, 0);
	else if (wl == &c_wl)
		load_webkit_string(t, tmp, XT_URI_ABOUT_COOKIEWL, 0);
	else if (wl == &pl_wl)
		load_webkit_string(t, tmp, XT_URI_ABOUT_PLUGINWL, 0);
	else if (wl == &force_https)
		load_webkit_string(t, tmp, XT_URI_ABOUT_HTTPS, 0);
	else if (wl == &adblock_wl)
		load_webkit_string(t, tmp, XT_URI_ABOUT_ADBLOCKWL, 0);
	g_free(tmp);
	return (0);
}

/* returns 0 on success and 1 if the pattern is not valid */
int
wl_add(const char *str, struct wl_list *wl, int flags)
{
	struct wl_entry		*w;
	int			add_dot = 0, chopped = 0;
	const char		*s;
	char			*escstr, *host, *p;
	char			**sv;

	if (str == NULL || wl == NULL || strlen(str) < 2)
		return (0);

	DNPRINTF(XT_D_COOKIE, "wl_add in: %s\n", str);

	w = g_malloc(sizeof *w);
	w->re = g_malloc(sizeof *w->re);
	if (flags & XT_WL_REGEX) {
		w->pat = g_strdup_printf("re:%s", str);
		w->rx = g_strdup(str);
	} else {
		/* slice off port number, but keep an IPv6 address */
		host = g_strdup(str);
		if ((p = strchr(host, ':')) && strchr(p + 1, ':') == NULL)
			*p = '\0';

		/* treat *.moo.com the same as .moo.com */
		s = host;
		if (s[0] == '*' && s[1] == '.')
			s = &s[1];
		else if (s[0] != '.' && (flags & XT_WL_TOPLEVEL))
			add_dot = 1;

		if (s[0] == '.') {
			s = &s[1];
			chopped = 1;
		}
		sv = g_strsplit(s, ".", 0);
		escstr = g_strjoinv("\\.", sv);
		g_strfreev(sv);

		w->pat = g_strdup_printf("%s%s", add_dot ? "." : "", host);
		w->rx = g_strdup_printf(add_dot || chopped ?
		    "^(.*\\.)*%s$" : "^%s$", escstr);
		g_free(escstr);
		g_free(host);
	}
	DNPRINTF(XT_D_COOKIE, "wl_add: %s\n", w->rx);

	if (regcomp(w->re, w->rx, REG_EXTENDED | REG_NOSUB)) {
		g_free(w->re);
		g_free(w->pat);
		g_free(w->rx);
		g_free(w);
		return (1);
	}

	w->handy = (flags & XT_WL_PERSISTENT) ? 1 : 0;

	TAILQ_INSERT_HEAD(wl, w, entry);

	return (0);
}

void
wl_remove(struct wl_entry *w, struct wl_list *wl)
{
	TAILQ_REMOVE(wl, w, entry);
	regfree(w->re);
	g_free(w->re);
	g_free(w->pat);
	g_free(w->rx);
	g_free(w);
}

/*
 * More than one entry can permit a host, for example www.moo.com and
 * .moo.com.  Remove all of them.
 */
static void
wl_remove_host(const gchar *uri, struct wl_list *wl)
{
	struct wl_entry		*w;
	char			*host;

	host = find_domain(uri, 0);
	while ((w = wl_find(host, wl)) != NULL)
		wl_remove(w, wl);
	g_free(host);
}

void
js_host_save(struct tab *t, const char *host)
{
	struct wl_entry		*w;
	char			*lt;
	int			rv;

	lt = g_strdup_printf("js_host_wl=%s", host);
	rv = wl_save_line(t, lt);
	g_free(lt);
	if (rv == -1)
		return;

	if (wl_find(host, &js_host_wl) == NULL)
		wl_add(host, &js_host_wl, 0);
	if ((w = wl_find(host, &js_host_wl)) != NULL)
		w->handy = 1;
}

int
add_cookie_wl(struct settings *s, char *entry)
{
	if (g_str_has_prefix(entry, "re:")) {
		entry = &entry[3];
		return (wl_add(entry, &c_wl,
		    XT_WL_PERSISTENT | XT_WL_REGEX));
	}
	return (wl_add(entry, &c_wl, XT_WL_PERSISTENT));
}

int
add_js_wl(struct settings *s, char *entry)
{
	if (g_str_has_prefix(entry, "re:")) {
		entry = &entry[3];
		return (wl_add(entry, &js_wl,
		    XT_WL_PERSISTENT | XT_WL_REGEX));
	}
	return (wl_add(entry, &js_wl, XT_WL_PERSISTENT));
}

int
add_adblock_wl(struct settings *s, char *entry)
{
	if (g_str_has_prefix(entry, "re:")) {
		entry = &entry[3];
		return (wl_add(entry, &adblock_wl,
		    XT_WL_PERSISTENT | XT_WL_REGEX));
	}
	return (wl_add(entry, &adblock_wl, XT_WL_PERSISTENT));
}

int
add_js_host_wl(struct settings *s, char *entry)
{
	const char		*host = entry;

	/* webkit gets a name, so no other pattern is possible */
	if (g_str_has_prefix(host, "*."))
		host++;
	if (host[strspn(host, XT_HOST_CHARS)] != '\0')
		return (1);
	return (wl_add(entry, &js_host_wl, XT_WL_PERSISTENT));
}

int
add_pl_wl(struct settings *s, char *entry)
{
	if (g_str_has_prefix(entry, "re:")) {
		entry = &entry[3];
		return (wl_add(entry, &pl_wl,
		    XT_WL_PERSISTENT | XT_WL_REGEX));
	}
	return (wl_add(entry, &pl_wl, XT_WL_PERSISTENT));
}

int
toggle_cwl(struct tab *t, struct karg *args)
{
	const gchar		*uri;
	char			*dom = NULL;
	int			es;

	if (args == NULL)
		return (1);

	uri = get_uri(t);
	dom = find_domain(uri, args->i);

	if (uri == NULL || dom == NULL ||
	    t->load_status == XT_LOAD_FAILED) {
		show_oops(t, "Can't toggle domain in cookie whitelist");
		goto done;
	}
	es = wl_find_uri(uri, &c_wl) != NULL;

	if (args->i & XT_WL_TOGGLE)
		es = !es;
	else if ((args->i & XT_WL_ENABLE) && es != 1)
		es = 1;
	else if ((args->i & XT_WL_DISABLE) && es != 0)
		es = 0;

	if (es) {
		/* enable cookies for domain */
		wl_add(dom, &c_wl, args->i);
	} else {
		/* disable cookies for domain */
		wl_remove_host(uri, &c_wl);
	}
	cookies_wl_changed();

	if (args->i & XT_WL_RELOAD)
		reload_page(t);

done:
	g_free(dom);
	return (0);
}

int
toggle_js(struct tab *t, struct karg *args)
{
	int			es;
	const gchar		*uri;
	char			*dom = NULL;

	if (args == NULL)
		return (1);

	g_object_get(G_OBJECT(t->settings),
	    "enable-javascript-markup", &es, (char *)NULL);
	if (args->i & XT_WL_TOGGLE)
		es = !es;
	else if ((args->i & XT_WL_ENABLE) && es != 1)
		es = 1;
	else if ((args->i & XT_WL_DISABLE) && es != 0)
		es = 0;
	else
		return (1);

	uri = get_uri(t);
	dom = find_domain(uri, args->i);

	if (uri == NULL || dom == NULL ||
	    t->load_status == XT_LOAD_FAILED) {
		show_oops(t, "Can't toggle domain in JavaScript whitelist");
		goto done;
	}

	if (es) {
		button_set_icon_name(t->js_toggle, "media-playback-start");
		wl_add(dom, &js_wl, args->i);
	} else {
		wl_remove_host(uri, &js_wl);
		button_set_icon_name(t->js_toggle, "media-playback-pause");
	}
	t->scripts = es;
	g_object_set(G_OBJECT(t->settings),
	    "enable-javascript-markup", es, (char *)NULL);
	g_object_set(G_OBJECT(t->settings),
	    "javascript-can-open-windows-automatically", js_auto_open_windows ? es : 0, (char *)NULL);

	if (args->i & XT_WL_RELOAD)
		reload_page(t);
done:
	if (dom)
		g_free(dom);
	return (0);
}

int
toggle_pl(struct tab *t, struct karg *args)
{
	int			es;
	const gchar		*uri;
	char			*dom = NULL;

	if (args == NULL)
		return (1);

	/* webkit has no plugins now; this only keeps the list */
	es = wl_find_uri(get_uri(t), &pl_wl) != NULL;
	if (args->i & XT_WL_TOGGLE)
		es = !es;
	else if ((args->i & XT_WL_ENABLE) && es != 1)
		es = 1;
	else if ((args->i & XT_WL_DISABLE) && es != 0)
		es = 0;
	else
		return (1);

	uri = get_uri(t);
	dom = find_domain(uri, args->i);

	if (uri == NULL || dom == NULL ||
	    t->load_status == XT_LOAD_FAILED) {
		show_oops(t, "Can't toggle domain in plugins whitelist");
		goto done;
	}

	if (es) {
		wl_add(dom, &pl_wl, args->i);
	} else {
		wl_remove_host(uri, &pl_wl);
	}

	if (args->i & XT_WL_RELOAD)
		reload_page(t);
done:
	if (dom)
		g_free(dom);
	return (0);
}

int
toggle_force_https(struct tab *t, struct karg *args)
{
	int			es;
	const gchar		*uri;
	char			*dom = NULL;

	if (args == NULL)
		return (1);

	uri = get_uri(t);
	dom = find_domain(uri, args->i);

	if (uri == NULL || dom == NULL || !strcmp(dom, XT_WL_LOCAL) ||
	    t->load_status == XT_LOAD_FAILED) {
		show_oops(t, "Can't toggle domain in https force list");
		goto done;
	}
	es = wl_find_uri(uri, &force_https) != NULL;

	if (args->i & XT_WL_TOGGLE)
		es = !es;
	else if ((args->i & XT_WL_ENABLE) && es != 1)
		es = 1;
	else if ((args->i & XT_WL_DISABLE) && es != 0)
		es = 0;

	if (es) {
		wl_add(dom, &force_https, args->i);
	} else
		wl_remove_host(uri, &force_https);

	wk2_push_ext_state();

	if (args->i & XT_WL_RELOAD)
		reload_page(t);
done:
	if (dom)
		g_free(dom);
	return (0);
}

int
toggle_adblock(struct tab *t, struct karg *args)
{
	const gchar		*uri = get_uri(t);
	char			*dom = find_domain(uri, args->i);
	int			es;

	if (dom == NULL || !strcmp(dom, XT_WL_LOCAL) ||
	    t->load_status == XT_LOAD_FAILED) {
		show_oops(t, "Can't toggle domain in ad whitelist");
		goto done;
	}
	es = wl_find_uri(uri, &adblock_wl) != NULL;
	if (args->i & XT_WL_TOGGLE)
		es = !es;
	else if (args->i & XT_WL_ENABLE)
		es = 1;

	if (es)
		wl_add(dom, &adblock_wl, args->i);
	else
		wl_remove_host(uri, &adblock_wl);
	adblock_changed();

	if (args->i & XT_WL_RELOAD)
		reload_page(t);
done:
	g_free(dom);
	return (0);
}
