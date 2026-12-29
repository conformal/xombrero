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
 * Convert filter lists of the EasyList and uBlock Origin projects to the rules
 * of WebKit.  The lists have one rule in each line:
 *
 *	||ads.com^$script,domain=a.com	block the requests to this host
 *	@@||ads.com/ok.js		but permit this one
 *	a.com##.advert			hide these elements
 *	a.com#@#.advert			but not on this site
 *
 * A line that we do not know completely has no effect.  The rules come from a
 * stranger, so only this file writes the actions: a list can block, hide and
 * permit.
 */

#include <xombrero.h>

#define XT_AL_IGNORE	"\"ignore-previous-rules\"}},\n"
#define XT_AL_BLOCK	"\"block\"}},\n"
#define XT_AL_ACTION	",\"action\":{\"type\":"
#define XT_AL_RULES	(149990)		/* webkit takes 150000 */
#define XT_AL_ENTRY	(128)			/* of a hash table */
#define XT_AL_LINE	(64 * 1024)
#define XT_AL_PATTERN	(1024)
#define XT_AL_SIZE	(64 * 1024 * 1024)	/* of the work and the result */

/* types of requests; a rule without a type does not apply to a page itself */
static const struct {
	const char		*name;
	const char		*alias;		/* of uBlock Origin */
	const char		*webkit;	/* NULL: has no such type */
} al_types[] = {
	{ "document",		"doc",		"\"top-document\"," },
	{ "popup",		"popup",	"\"popup\"," },
	{ "script",		"script",	"\"script\"," },
	{ "image",		"image",	"\"image\",\"svg-document\"," },
	{ "stylesheet",		"css",		"\"style-sheet\"," },
	{ "font",		"font",		"\"font\"," },
	{ "media",		"media",	"\"media\"," },
	{ "xmlhttprequest",	"xhr",		"\"fetch\"," },
	{ "subdocument",	"frame",	"\"child-document\"," },
	{ "websocket",		"websocket",	"\"websocket\"," },
	{ "ping",		"ping",		"\"ping\"," },
	{ "other",		"other",	"\"other\"," },
	{ "object",		"object",	NULL },
	{ "popunder",		"popunder",	NULL },
	{ "inline-script",	"inline-script", NULL },
	{ "inline-font",	"inline-font",	NULL },
	{ "webrtc",		"webrtc",	NULL },
};

/* uBlock Origin puts these in the place of a request; we block it */
static const char	*al_empty[] = {
	"1x1.gif", "2x2.png", "3x2.png", "32x32.png", "nooptext", "noop.txt",
	"noopframe", "noop.html", "noop.css", "empty", "none"
};

#define XT_AL_PAGE	(1 | 2)			/* document and popup */
#define XT_AL_ALL	((1 << 12) - 1)		/* all that WebKit has */

struct al_rule {
	int			types;
	int			party;		/* 1: other site, -1: same */
	int			important;	/* stronger than exceptions */
	int			page;		/* exception for a page */
#define XT_AL_GENERIC		(1)
#define XT_AL_HIDE		(2)
	char			*domains;	/* a part of the trigger */
};

/* WebKit reads an ignore rule only for the rules before it */
struct al_out {
	GString			*hide[4];	/* all, permit, site, permit */
	GString			*block[6];	/* all, permit, page, permit, */
						/* important, permit */
	GHashTable		*shown;		/* selector and its domains */
	GHashTable		*bad;		/* rules without an effect */
	int			own;		/* rules of the user and ours */
	int			n[2];		/* rules in hide and block */
	size_t			size;
};

/*
 * Returns the part of the trigger for these domains, "" for all, or NULL if
 * WebKit can't do it.  A domain with "~" is an exception.  We can lose a domain
 * but not an exception.
 */
static char *
al_domains(const char *s, const char *sep)
{
	GString			*o = g_string_new(NULL);
	char			**sv = g_strsplit(s, sep, -1), *d;
	int			i, no = 0, yes = 0, bad = 0;

	for (i = 0; sv[i]; i++) {
		d = sv[i] + (sv[i][0] == '~');
		if (*d == '\0' || d[strspn(d, XT_HOST_CHARS)] != '\0') {
			bad |= d == sv[i] ? 1 : 2;
			continue;
		}
		if (d != sv[i])
			no = 1;
		else
			yes = 1;
		g_string_append_printf(o, "\"*%s\",", d);
	}
	g_strfreev(sv);
	if ((bad & 2) || (bad && !yes) || (yes && no)) {
		g_string_free(o, TRUE);
		return (*s ? NULL : g_strdup(""));
	}
	if (o->len == 0)
		return (g_string_free(o, FALSE));
	g_string_truncate(o, o->len - 1);
	g_string_prepend(o, no ? ",\"unless-domain\":[" : ",\"if-domain\":[");
	g_string_append_c(o, ']');

	return (g_string_free(o, FALSE));
}

/* returns 0 if WebKit can't do what the options say */
static int
al_options(struct al_rule *r, const char *s)
{
	char			**sv = g_strsplit(s, ",", -1), *p, *v;
	int			i, j, no, set = 0, rv = 1;

	r->types = XT_AL_ALL & ~XT_AL_PAGE;
	for (i = 0; sv[i] && rv; i++) {
		no = sv[i][0] == '~';
		p = sv[i] + no;
		if ((v = strchr(p, '=')) != NULL)
			v++;
		for (j = 0; j < LENGTH(al_types); j++)
			if (!strcmp(p, al_types[j].name) ||
			    !strcmp(p, al_types[j].alias))
				break;
		if (j < LENGTH(al_types)) {
			if (!no && !set++)
				r->types = 0;
			if (al_types[j].webkit == NULL)
				continue;
			if (no)
				r->types &= ~(1 << j);
			else
				r->types |= 1 << j;
		} else if (!strcmp(p, "all") && !no) {
			set++;
			r->types = XT_AL_ALL;
		} else if (!strcmp(p, "third-party") || !strcmp(p, "3p"))
			r->party = no ? -1 : 1;
		else if (!strcmp(p, "first-party") || !strcmp(p, "1p"))
			r->party = no ? 1 : -1;
		else if (!strcmp(p, "generichide") || !strcmp(p, "ghide"))
			r->page = XT_AL_GENERIC;
		else if (!strcmp(p, "elemhide") || !strcmp(p, "ehide"))
			r->page = XT_AL_HIDE;
		else if (!strcmp(p, "important"))
			r->important = 1;
		else if ((g_str_has_prefix(p, "domain=") ||
		    g_str_has_prefix(p, "from=")) && r->domains == NULL)
			rv = *v && (r->domains = al_domains(v, "|")) != NULL;
		else if (g_str_has_prefix(p, "redirect=")) {
			/* a page can need the script or the film */
			for (j = 0; j < LENGTH(al_empty); j++)
				if (!strcmp(v, al_empty[j]))
					break;
			rv = j < LENGTH(al_empty);
		} else if (!g_str_has_prefix(p, "reason=") &&
		    p[strspn(p, "_")] != '\0')
			rv = 0;
	}
	g_strfreev(sv);

	return (rv && (r->types || r->page));
}

/* write the pattern as a regular expression; returns 0 if we can't */
static int
al_pattern(GString *o, const char *s, size_t len)
{
	size_t			i = 0, start;

	if (len > 1 && s[0] == '|' && s[1] == '|') {
		g_string_append(o, "^[^:]+://+([^:/]+\\\\.)?");
		i = 2;
	} else if (len && s[0] == '|') {
		g_string_append_c(o, '^');
		i = 1;
	}
	if (len > XT_AL_PATTERN)
		return (0);
	while (i < len && s[i] == '*')
		i++;
	while (len > i && s[len - 1] == '*')
		len--;
	for (start = i; i < len; i++)
		if (s[i] == '*')
			g_string_append(o, ".*");
		else if (s[i] == '^')
			g_string_append(o, "[^a-z0-9_.%-]");
		else if (s[i] == '|' && i == len - 1)
			g_string_append_c(o, '$');
		else if (strchr(".?+()[]{}|$", s[i]))
			g_string_append_printf(o, "\\\\%c", s[i]);
		else if (s[i] == '"' || s[i] == '\\')
			return (0);
		else
			g_string_append_c(o, s[i]);
	if (len == start)
		g_string_append(o, ".*");

	return (1);
}

/* a rule for requests */
static void
al_request(struct al_out *l, const char *s)
{
	struct al_rule		r = { 0 };
	GString			*o = NULL, *to;
	const signed char	*p;
	const char		*opt = strrchr(s, '$');
	char			*host;
	size_t			len, start;
	int			i, page, types, permit = 0;

	if (g_str_has_prefix(s, "@@")) {
		permit = 1;
		s += 2;
	}
	if (opt && (isalnum((unsigned char)opt[1]) ||
	    strchr("~_", opt[1])) && opt[1 + strspn(opt + 1, XT_HOST_CHARS
	    "~,=|*ABCDEFGHIJKLMNOPQRSTUVWXYZ")] == '\0')
		len = opt - s;
	else {
		len = strlen(s);
		opt = NULL;
	}
	if (memchr(s, '$', len) || (len > 1 && s[0] == '/' &&
	    s[len - 1] == '/' && strpbrk(s, "\\^()")) ||
	    !al_options(&r, opt ? opt + 1 : "_"))
		goto done;
	/* a rule for all addresses needs a site */
	if (strspn(s, "*|") >= len &&
	    (r.domains == NULL || !strstr(r.domains, "if-domain")))
		goto done;

	/* an exception for all that a page does */
	if (permit && (r.page || r.types == 1)) {
		if (r.domains == NULL && len > 2 && !strncmp(s, "||", 2)) {
			len -= s[len - 1] == '^';
			host = g_strndup(s + 2, len - 2);
			r.domains = al_domains(host, ",");
			g_free(host);
		} else if (strspn(s, "*") < len)
			goto done;
		if (r.domains == NULL || *r.domains == '\0')
			goto done;
		for (i = 0; i < 2; i++) {
			to = i ? l->block[3] :
			    l->hide[r.page == XT_AL_GENERIC ? 1 : 3];
			if (i == 0 || r.page == 0) {
				g_string_append_printf(to, "{\"trigger\":{"
				    "\"url-filter\":\".*\"%s}" XT_AL_ACTION
				    XT_AL_IGNORE, r.domains);
				l->n[i]++;
				l->size += strlen(r.domains);
			}
		}
		goto done;
	}
	/* only an exception can be for a page, and WebKit needs a type */
	if (r.page || r.types == 0)
		goto done;

	o = g_string_new("{\"trigger\":{\"url-filter\":\"");
	if (!al_pattern(o, s, len))
		goto done;
	for (p = (const signed char *)o->str; *p; p++)
		if (*p < ' ' || *p > '~')
			goto done;
	g_string_append_c(o, '"');
	start = o->len;
	/*
	 * A block rule for pages and requests becomes two rules: an exception
	 * for requests comes before the rules for pages.
	 */
	for (page = 0; page < 2; page++) {
		types = r.types;
		if (!permit && !r.important)
			types &= page ? XT_AL_PAGE : ~XT_AL_PAGE;
		else if (page != ((r.types & XT_AL_PAGE) != 0))
			continue;
		if (types == 0)
			continue;
		g_string_truncate(o, start);
		if (r.important || types != (XT_AL_ALL & ~XT_AL_PAGE)) {
			g_string_append(o, ",\"resource-type\":[");
			for (i = 0; 1 << i <= XT_AL_ALL; i++)
				if (types & 1 << i)
					g_string_append(o, al_types[i].webkit);
			g_string_overwrite(o, o->len - 1, "]");
		}
		if (r.party)
			g_string_append_printf(o, ",\"load-type\":["
			    "\"%s-party\"]", r.party == 1 ? "third" : "first");
		g_string_append_printf(o, "%s}" XT_AL_ACTION "%s",
		    r.domains ? r.domains : "",
		    permit ? XT_AL_IGNORE : XT_AL_BLOCK);
		to = l->block[(r.important ? 4 : page * 2) + permit];
		g_string_append_len(to, o->str, o->len);
		l->size += o->len;
		l->n[1]++;
	}
done:
	if (o)
		g_string_free(o, TRUE);
	g_free(r.domains);
}

/*
 * Do the exceptions "~a,~b" have this site, or a part of it?  WebKit can't
 * permit only a part of a site.
 */
static int
al_shown(const char *site, const char *shown)
{
	const char		*p;
	size_t			len, n = strlen(site);

	for (; *shown; shown += len + (shown[len] == ',')) {
		len = strcspn(shown, ",");
		p = shown + 1;
		/* "a.*" and others that we can't compare */
		if (len < 2 || strspn(p, XT_HOST_CHARS) < len - 1)
			return (1);
		if (len - 1 >= n ? !strncmp(p + len - 1 - n, site, n) &&
		    (len - 1 == n || p[len - 2 - n] == '.') :
		    !strncmp(site + n - (len - 1), p, len - 1) &&
		    site[n - len] == '.')
			return (1);
	}

	return (0);
}

/* the sites of a rule for elements without the exceptions of its selector */
static char *
al_sites(struct al_out *l, const char *sites, const char *shown)
{
	GString			*o = g_string_new(NULL);
	char			**sv;
	int			i;

	if (*sites == '\0' || *sites == '~') {
		/* for all sites, but not for these */
		g_string_printf(o, "%s%s%s", sites, *sites ? "," : "", shown);
		return (g_string_free(o, FALSE));
	}
	sv = g_strsplit(sites, ",", -1);
	for (i = 0; sv[i] && l->size <= XT_AL_SIZE; i++) {
		l->size += strlen(shown);
		if (!al_shown(sv[i], shown))
			g_string_append_printf(o, "%s%s", o->len ? "," : "",
			    sv[i]);
	}
	g_strfreev(sv);

	return (g_string_free(o, FALSE));
}

/* a rule for elements; WebKit drops a selector that it does not know */
static void
al_element(struct al_out *l, const char *sites, const char *sel)
{
	const GString		*shown = g_hash_table_lookup(l->shown, sel);
	char			*d, *q, *s = NULL;

	/* these change the scripts or the source of a page */
	if (*sel == '+' || *sel == '^')
		return;
	if (shown && shown->len == 0)
		return;
	if (shown) {
		l->size += shown->len;
		s = al_sites(l, sites, shown->str);
		/* no site is left; "" would be all sites */
		if (*s == '\0') {
			g_free(s);
			return;
		}
		sites = s;
	}
	d = al_domains(sites, ",");
	g_free(s);
	if (d == NULL)
		return;
	q = js_quote(sel);
	/* only "$ehide" permits a rule that names its sites */
	g_string_append_printf(l->hide[strstr(d, "\"if-") ? 2 : 0], "{\"trigger\":{"
	    "\"url-filter\":\".*\"%s}" XT_AL_ACTION "\"css-display-none\","
	    "\"selector\":%s}},\n", d, q);
	l->size += strlen(d) + strlen(q);
	l->n[0]++;
	g_free(q);
	g_free(d);
}

/* a line can say that a different line is bad */
static int
al_bad(struct al_out *l, const char *s, int exceptions)
{
	static const char	*word[] = { ",badfilter", "badfilter,",
				    "$badfilter" };
	const char		*p;
	int			i;

	for (i = 0; i < LENGTH(word); i++)
		if ((p = strstr(s, word[i])) != NULL) {
			if (exceptions) {
				l->size += XT_AL_ENTRY + strlen(s);
				g_hash_table_add(l->bad, g_strdup_printf(
				    "%.*s%s", (int)(p - s), s,
				    p + strlen(word[i])));
			}
			return (1);
		}

	return (g_hash_table_contains(l->bad, s));
}

/*
 * Some lines are only for one type of browser.  Each bit is one level of
 * "!#if": skip is for the present lines, never is for a condition that we do
 * not know.
 */
static int
al_if(const char *s, unsigned int *skip, unsigned int *never)
{
	const char		*p;
	int			no;

	if (*s == '[' || g_str_has_prefix(s, "! Title:"))
		*skip = *never = 0;		/* the next list */
	else if (g_str_has_prefix(s, "!#if ")) {
		p = s + strlen("!#if ");
		no = *p == '!';
		p += no;
		*never = *never << 1 | (*never & 1) | (*skip & 1) |
		    (p[strspn(p, XT_HOST_CHARS "_")] != '\0');
		*skip = *skip << 1 | ((strcmp(p, "env_safari") != 0) != no);
	} else if (!strcmp(s, "!#else"))
		*skip ^= 1;
	else if (!strcmp(s, "!#endif")) {
		*skip >>= 1;
		*never >>= 1;
	}

	return (*s == '\0' || *s == '!' || *s == '[' || ((*skip | *never) & 1));
}

static void
al_line(struct al_out *l, char *s, int exceptions)
{
	GString			*shown;
	char			*p = s, *sel, *new, **sv;

	while ((p = strchr(p, '#')) != NULL) {
		sel = p + 1 + strspn(p + 1, "@$?%");
		if (*sel == '#' && sel[1] != '\0')
			break;
		p++;
	}
	if (p == NULL) {
		if (!al_bad(l, s, exceptions) && !exceptions)
			al_request(l, s);
		return;
	}
	*p++ = '\0';
	*sel++ = '\0';
	if (exceptions && !strcmp(p, "@")) {
		/* the domains get a "~": the rule does not apply there */
		sv = g_strsplit(s, ",", -1);
		new = g_strjoinv(",~", sv);
		g_strfreev(sv);
		shown = g_hash_table_lookup(l->shown, sel);
		if (*s == '\0' && shown)
			g_string_truncate(shown, 0);	/* on all sites */
		else if (shown && shown->len)
			g_string_append_printf(shown, ",~%s", new);
		else if (shown == NULL) {
			shown = g_string_new(*s ? "~" : NULL);
			g_string_append(shown, new);
			g_hash_table_insert(l->shown, g_strdup(sel), shown);
		}
		l->size += XT_AL_ENTRY + strlen(new) + strlen(sel);
		g_free(new);
	} else if (!exceptions && (*p == '\0' || !strcmp(p, "?")))
		al_element(l, s, sel);
}

/* a stranger must not fill the memory */
static int
al_full(struct al_out *l)
{
	return (l->n[0] > XT_AL_RULES || l->n[1] > XT_AL_RULES ||
	    l->size > XT_AL_SIZE);
}

static void
al_text(struct al_out *l, const char *text, int exceptions)
{
	unsigned int		skip = 0, never = 0;
	size_t			len;
	char			*line, *s;

	for (; *text && !al_full(l); text += len + (text[len] == '\n')) {
		len = strcspn(text, "\n");
		if (len > XT_AL_LINE)
			continue;
		line = g_strndup(text, len);
		s = g_strstrip(line);
		if (!al_if(s, &skip, &never) && g_utf8_validate(s, -1, NULL))
			al_line(l, s, exceptions);
		g_free(line);
	}
}

static void
al_free(gpointer s)
{
	g_string_free(s, TRUE);
}

/* returns the first list that is too much for WebKit, or n; -1 is more */
static int
al_convert(struct al_out *l, char **list, int n, const char *more)
{
	int			i, j;

	/* first the lines that change others */
	for (j = 1; j >= 0; j--) {
		al_text(l, more, j);
		if (al_full(l))
			return (-1);
		l->own = l->n[0] + l->n[1];
		for (i = 0; i < n; i++) {
			if (list[i])
				al_text(l, list[i], j);
			if (al_full(l))
				return (i);
		}
	}

	return (n);
}

/*
 * Convert n lists and more rules to one JSON list for elements and one for
 * requests.  A list that is too much for WebKit becomes empty and stays out; a
 * list can be NULL.  Returns the number of rules in the lists alone, or -1
 * without the JSON lists if the other rules are too much.
 */
int
adlist_convert(char **list, int n, const char *more, GString **hide,
    GString **block)
{
	struct al_out		l;
	int			i, full;

again:
	bzero(&l, sizeof l);
	l.shown = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
	    al_free);
	l.bad = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	for (i = 0; i < LENGTH(l.hide); i++)
		l.hide[i] = g_string_new(i ? NULL : "[");
	for (i = 0; i < LENGTH(l.block); i++)
		l.block[i] = g_string_new(i ? NULL : "[");
	full = al_convert(&l, list, n, more);
	g_hash_table_destroy(l.shown);
	g_hash_table_destroy(l.bad);

	/* only a rule that names this type applies to a page itself */
	g_string_append(l.block[1], "{\"trigger\":{\"url-filter\":\".*\","
	    "\"resource-type\":[\"top-document\",\"popup\"]}" XT_AL_ACTION
	    XT_AL_IGNORE);
	for (i = 1; i < LENGTH(l.hide); i++) {
		g_string_append_len(l.hide[0], l.hide[i]->str, l.hide[i]->len);
		g_string_free(l.hide[i], TRUE);
	}
	for (i = 1; i < LENGTH(l.block); i++) {
		g_string_append_len(l.block[0], l.block[i]->str,
		    l.block[i]->len);
		g_string_free(l.block[i], TRUE);
	}
	/* a list can't be empty, and has no comma at its end */
	g_string_append(l.hide[0], "{\"trigger\":{\"url-filter\":\".*\"}"
	    XT_AL_ACTION "\"css-display-none\",\"selector\":\"xt-ad\"}}]");
	g_string_append(l.block[0], "{\"trigger\":{\"url-filter\":\"^xt-ad:\"}"
	    XT_AL_ACTION "\"block\"}}]");
	*hide = l.hide[0];
	*block = l.block[0];
	if (full != n) {
		al_free(*hide);
		al_free(*block);
		*hide = *block = NULL;
		if (full == -1)
			return (-1);
		*list[full] = '\0';
		goto again;		/* a smaller one can fit */
	}

	return (l.n[0] + l.n[1] - l.own);
}
