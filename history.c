/*
 * Copyright (c) 2010, 2011 Marco Peereboom <marco@peereboom.us>
 * Copyright (c) 2011 Stevan Andjelkovic <stevan@student.chalmers.se>
 * Copyright (c) 2010, 2011 Edd Barrett <vext01@gmail.com>
 * Copyright (c) 2011 Todd T. Fries <todd@fries.net>
 * Copyright (c) 2011 Raphael Graf <r@undefined.ch>
 * Copyright (c) 2011 Michal Mazurek <akfaew@jasminek.net>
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

#define XT_HISTORY_FILE		("history")
#define XT_MAX_HL_PURGE_COUNT	(1000) /* Purge the history for every
					* MAX_HL_PURGE_COUNT items inserted into
					* history and delete all items older
					* than MAX_HISTORY_AGE. */
#define XT_MAX_HISTORY_AGE	(60.0 * 60.0 * 24 * 14) /* 14 days */
#define XT_HISTORY_SAVE_DELAY	(10)	/* seconds */

static guint		history_save_id;

int
purge_history(void)
{
	struct history		*h, *next;
	double			age = 0.0;

	DNPRINTF(XT_D_HISTORY, "%s: hl_purge_count = %d (%d is max)\n",
	    __func__, hl_purge_count, XT_MAX_HL_PURGE_COUNT);

	if (hl_purge_count == XT_MAX_HL_PURGE_COUNT) {
		hl_purge_count = 0;

		for (h = RB_MIN(history_list, &hl); h != NULL; h = next) {

			next = RB_NEXT(history_list, &hl, h);

			age = difftime(time(NULL), h->time);

			if (age > XT_MAX_HISTORY_AGE) {
				DNPRINTF(XT_D_HISTORY, "%s: removing %s (age %.1f)\n",
				    __func__, h->uri, age);

				RB_REMOVE(history_list, &hl, h);
				g_free(h->uri);
				g_free(h->title);
				g_free(h);
			} else {
				DNPRINTF(XT_D_HISTORY, "%s: keeping %s (age %.1f)\n",
				    __func__, h->uri, age);
			}
		}
	}

	return (0);
}

static gboolean
history_save_cb(gpointer data)
{
	history_save_id = 0;
	save_global_history_to_disk(NULL);

	return (FALSE);
}

/* a crash must not lose the history: save all changes of some seconds once */
void
history_changed(void)
{
	if (save_global_history && history_save_id == 0)
		history_save_id = g_timeout_add_seconds(XT_HISTORY_SAVE_DELAY,
		    history_save_cb, NULL);
}

/* the title can come after the load, until then the address is the title */
void
set_history_title(const gchar *uri, const gchar *title)
{
	struct history		*h, find;

	find.uri = (gchar *)uri;
	h = RB_FIND(history_list, &hl, &find);
	if (h == NULL || strcmp(h->title, uri) || !strcmp(title, uri))
		return;

	g_free(h->title);
	h->title = g_strdup(title);
	history_changed();
	update_history_tabs(NULL);
}

int
insert_history_item(const gchar *uri, const gchar *title, time_t time)
{
	struct history		*h;

	if (!(uri && strlen(uri) && title && strlen(title)))
		return (1);

	h = g_malloc(sizeof(struct history));
	h->uri = g_strdup(uri);
	h->title = g_strdup(title);
	h->time = time;

	DNPRINTF(XT_D_HISTORY, "%s: adding %s\n", __func__, h->uri);

	RB_INSERT(history_list, &hl, h);
	completion_add_uri(h->uri);
	hl_purge_count++;

	purge_history();
	update_history_tabs(NULL);

	return (0);
}

/*
 * Read a time line of the history file.  ctime() always writes English names,
 * but strptime() reads the names of the locale.  Use it only for the numbers.
 * The seconds since the epoch follow the date, except in old files.
 */
static time_t
parse_history_time(const char *s)
{
	static const char	*months[] = { "Jan", "Feb", "Mar", "Apr", "May",
				    "Jun", "Jul", "Aug", "Sep", "Oct", "Nov",
				    "Dec" };
	const char		*p, *errstr;
	struct tm		tm;
	time_t			date;
	long long		sec;
	int			i;

	if (strlen(s) < strlen("Thu Jan  1 00:00:00 1970"))
		return (-1);
	for (i = 0; i < 12; i++)
		if (!strncmp(s + 4, months[i], 3))
			break;
	memset(&tm, 0, sizeof tm);
	if (i == 12 || (p = strptime(s + 8, " %d %H:%M:%S %Y", &tm)) == NULL)
		return (-1);
	tm.tm_mon = i;
	tm.tm_isdst = -1;
	if ((date = mktime(&tm)) == -1)
		return (-1);

	/* time zones differ by less than two days */
	sec = strtonum(p, (long long)date - 2 * 86400,
	    (long long)date + 2 * 86400, &errstr);

	return (errstr ? date : (time_t)sec);
}

int
restore_global_history(void)
{
	char			file[PATH_MAX];
	FILE			*f;
	char			*uri = NULL, *title = NULL, *stime;
	time_t			time;
	int			broken = 0;
	const char		delim[3] = { '\0', '\0', '\0' };

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_HISTORY_FILE);

	if ((f = fopen(file, "r")) == NULL) {
		warnx("%s: fopen", __func__);
		return (1);
	}

	while ((stime = fparseln(f, NULL, NULL, delim, 0)) != NULL) {
		if (uri && strstr(uri, "://") &&
		    (time = parse_history_time(stime)) != -1 &&
		    insert_history_item(uri, title, time) == 0) {
			free(uri);
			free(title);
			free(stime);
			uri = title = NULL;
			continue;
		}

		/* not a complete record, drop the first of the three lines */
		if (uri)
			broken = 1;
		free(uri);
		uri = title;
		title = stime;
	}
	if (title)
		broken = 1;
	free(uri);
	free(title);
	fclose(f);

	if (broken)
		warnx("%s: skipped broken records", __func__);

	return (broken);
}

int
save_global_history_to_disk(struct tab *t)
{
	char			file[PATH_MAX], tmp[PATH_MAX];
	FILE			*f;
	struct history		*h;
	int			failed;

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_HISTORY_FILE);
	snprintf(tmp, sizeof tmp, "%s" PS "%s.tmp", work_dir, XT_HISTORY_FILE);

	if ((f = fopen(tmp, "w")) == NULL) {
		show_oops(t, "%s: global history file: %s",
		    __func__, strerror(errno));
		return (1);
	}

	RB_FOREACH_REVERSE(h, history_list, &hl) {
		if (h->uri && h->title && h->time)
			fprintf(f, "%s\n%s\n%.24s %lld\n", h->uri,
			    h->title, ctime(&h->time), (long long)h->time);
	}

	/* keep the old file if the new one is not complete */
	failed = ferror(f);
	if (fclose(f) || failed || rename(tmp, file)) {
		show_oops(t, "%s: global history file: %s",
		    __func__, strerror(errno));
		unlink(tmp);
		return (1);
	}

	return (0);
}

/* make a Javascript hash table with one URI */
char *
color_visited_one(const char *uri)
{
	char			*q, *s;

	q = js_quote(uri);
	s = g_strdup_printf("{%s:1}", q);
	g_free(q);

	return (s);
}

/*
 * Marshall the internal record of visited URIs into a Javascript hash table in
 * string form.
 */
char *
color_visited_helper(void)
{
	GString			*s;
	char			*q;
	struct history		*h;

	s = g_string_new("{");
	RB_FOREACH_REVERSE(h, history_list, &hl) {
		q = js_quote(h->uri);
		g_string_append_printf(s, "%s:1,", q);
		g_free(q);
	}
	g_string_append_c(s, '}');

	return (g_string_free(s, FALSE));
}

int
color_visited(struct tab *t, char *visited)
{
	char		*s, *v;

	if (t == NULL || visited == NULL) {
		show_oops(NULL, "%s: invalid parameters", __func__);
		return (1);
	}

	/*
	 * Create a string representing an annonymous Javascript function, which
	 * takes a hash table of visited URIs as an argument, goes through the
	 * links at the current web page and colors them if they indeed been
	 * visited.
	 */
	v = g_strdup_printf("(%s);", visited),
	s = g_strconcat(
	    "(function(visitedUris) {",
	    "    var a = [], i, l, c;",
	    "    for (i = 0; i < document.links.length; i++) {",
	    "        l = document.links[i];",
	    /* the history has no user names and passwords */
	    "        if (!visitedUris[l.href.replace(/^(https?:..)[^/]*@/,",
	    "            '$1')]) continue;",
	    /* light text around the link means a dark page */
	    "        c = getComputedStyle(l.parentNode).color.match(/[0-9.]+/g);",
	    "        a.push([l, c && c.length >= 3 && +c[0] * 0.3 + c[1] * 0.59",
	    "            + c[2] * 0.11 > 128 ? '#c9a0ff' : 'purple']);",
	    "    }",
	    "    for (i = 0; i < a.length; i++)",
	    "        a[i][0].style.color = a[i][1];",
	    "})",
	    v, NULL);

	run_script(t, s);
	g_free(s);
	g_free(v);
	g_free(visited);

	return (0);
}
