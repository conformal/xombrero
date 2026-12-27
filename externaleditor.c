/*
 * Copyright (c) 2012 Elias Norberg <xyzzy@kudzu.se>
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

/* the page can be gone when the editor returns, so find the tab again */
struct edit_cb_args {
	WebKitWebView		*wv;	/* only to compare */
	char			*uri;
};

struct external_editor_args {
		GPid		child_pid;
		char		*path;
		struct timespec	mtime;
		struct tab	*tab;
		int		(*callback)(const char *,gpointer);
		gpointer	cb_data;	/* struct edit_cb_args */
		guint		timer;
};

int
update_contents(struct external_editor_args *args)
{
	struct stat		st;
	int			fd = -1;
	int			rv, nb;
	GString			*contents = NULL;
	char			buf[XT_EE_BUFSZ + 1];

	rv = stat(args->path, &st);
	if (rv == -1 && errno == ENOENT)
		return (1);
	else if (rv == 0 && (st.st_mtim.tv_sec != args->mtime.tv_sec ||
	    st.st_mtim.tv_nsec != args->mtime.tv_nsec)) {
		DPRINTF("File %s has been modified\n", args->path);
		args->mtime = st.st_mtim;

		contents = g_string_sized_new(XT_EE_BUFSZ);
		fd = open(args->path, O_RDONLY);
		if (fd == -1) {
			DPRINTF("open_external_editor_cb, open error, %s\n",
			    strerror(errno));
			goto done;
		}

		for (;;) {
			nb = read(fd, buf, XT_EE_BUFSZ);
			if (nb < 0) {
				g_string_free(contents, TRUE);
				show_oops(args->tab, "%s", strerror(errno));
				goto done;
			}

			buf[nb] = '\0';
			contents = g_string_append(contents, buf);

			if (nb < XT_EE_BUFSZ)
				break;
		}
		close(fd);

		DPRINTF("external_editor_cb: contents updated\n");
		if (args->callback)
			args->callback(contents->str, args->cb_data);

		g_string_free(contents, TRUE);

		return (0);
	}

done:
	if (fd != -1)
		close(fd);
	return (0);
}

static void
edit_args_free(struct edit_cb_args *args)
{
	g_free(args->uri);
	g_free(args);
}

static int
editor_tab_exists(struct external_editor_args *args)
{
	struct tab			*t;

	TAILQ_FOREACH(t, &tabs, entry)
		if (t == args->tab)
			return (1);
	return (0);
}

/* the child watch owns args, so only this function frees them */
void
external_editor_closed(GPid pid, gint status, gpointer data)
{
	struct external_editor_args	*args = data;

	if (args->timer)
		g_source_remove(args->timer);

	/*
	 * unfortunately we can't check the exit status in glib < 2.34,
	 * otherwise a check and warning would be nice here
	 */
	if (editor_tab_exists(args))
		update_contents(args);

	unlink(args->path);
	g_spawn_close_pid(pid);
	g_free(args->path);
	edit_args_free(args->cb_data);
	g_free(args);
}

int
open_external_editor_cb(gpointer data)
{
	struct external_editor_args	*args = data;

	if (editor_tab_exists(args) && update_contents(args) == 0)
		return (1);

	/* the tab or the file is gone; remove from event loop */
	args->timer = 0;
	return (0);
}

/* takes ownership of cb_data */
int
open_external_editor(struct tab *t, const char *contents,
    int (*callback)(const char *, gpointer), gpointer cb_data)
{
	struct stat			st;
	struct external_editor_args	*a;
	GPid				pid;
	char				*cmdstr;
	char				filename[PATH_MAX];
	char				**sv;
	int				fd;
	int				nb, rv;
	int				cnt;

	if (external_editor == NULL) {
		edit_args_free(cb_data);
		return (0);
	}

	snprintf(filename, sizeof filename, "%s" PS "xombreroXXXXXX", temp_dir);

	/* Create a temporary file */
	fd = g_mkstemp(filename);
	if (fd == -1) {
		show_oops(t, "Cannot create temporary file");
		edit_args_free(cb_data);
		return (1);
	}

	nb = 0;
	while (contents && nb < strlen(contents)) {
		if (strlen(contents) - nb > XT_EE_BUFSZ)
			cnt = XT_EE_BUFSZ;
		else
			cnt = strlen(contents) - nb;

		rv = write(fd, contents+nb, cnt);
		if (rv < 0) {
			show_oops(t, "%s", strerror(errno));
			close(fd);
			goto fail;
		}

		nb += rv;
	}

	rv = fstat(fd, &st);
	if (rv == -1) {
		show_oops(t, "Cannot stat file: %s", strerror(errno));
		close(fd);
		goto fail;
	}
	close(fd);

	DPRINTF("edit_src: external_editor: %s\n", external_editor);

	sv = g_strsplit(external_editor, "<file>", -1);
	cmdstr = g_strjoinv(filename, sv);
	g_strfreev(sv);
	sv = g_strsplit_set(cmdstr, " \t", -1);
	if (!g_spawn_async(NULL, sv, NULL,
	    (G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD), NULL, NULL, &pid,
	    NULL)) {
		show_oops(t, "%s: could not spawn process", __func__);
		g_strfreev(sv);
		g_free(cmdstr);
		goto fail;
	}

	g_strfreev(sv);
	g_free(cmdstr);

	a = g_malloc(sizeof(struct external_editor_args));
	a->child_pid = pid;
	a->path = g_strdup(filename);
	a->tab = t;
	a->mtime = st.st_mtim;
	a->callback = callback;
	a->cb_data = cb_data;

	/* Check every 100 ms if file has changed */
	a->timer = g_timeout_add(100, (GSourceFunc)open_external_editor_cb,
	    (gpointer)a);

	/* Stop loop  child has terminated */
	g_child_watch_add(pid, external_editor_closed, (gpointer)a);

	return (0);

fail:
	unlink(filename);
	edit_args_free(cb_data);
	return (1);
}

static struct tab *
edit_find_tab(struct edit_cb_args *args)
{
	struct tab		*t;

	if ((t = wk2_find_tab(args->wv)) == NULL)
		return (NULL);
	if (g_strcmp0(webkit_web_view_get_uri(t->wv), args->uri)) {
		show_oops(t, "the page changed, can't use the edited text");
		return (NULL);
	}
	return (t);
}

static struct edit_cb_args *
edit_args_new(struct tab *t)
{
	struct edit_cb_args	*args;

	args = g_malloc(sizeof *args);
	args->wv = t->wv;
	args->uri = g_strdup(webkit_web_view_get_uri(t->wv));
	return (args);
}

int
edit_src_cb(const char *contents, gpointer data)
{
	struct edit_cb_args	*args = data;
	struct tab		*t;

	if ((t = edit_find_tab(args)) != NULL)
		webkit_web_view_load_alternate_html(t->wv, contents, args->uri,
		    args->uri);
	return (0);
}

static void
edit_src_data_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct edit_cb_args	*args = data;
	struct tab		*t;
	guchar			*buf;
	gsize			len;
	char			*s;

	buf = webkit_web_resource_get_data_finish(WEBKIT_WEB_RESOURCE(o), res,
	    &len, NULL);
	if ((t = edit_find_tab(args)) == NULL) {
		g_free(buf);
		edit_args_free(args);
		return;
	}
	if (buf == NULL)
		show_oops(t, "No contents - opening empty file");
	s = buf ? g_strndup((char *)buf, len) : g_strdup("");
	open_external_editor(t, s, &edit_src_cb, args);
	g_free(s);
	g_free(buf);
}

int
edit_src(struct tab *t, struct karg *args)
{
	WebKitWebResource	*r;

	if (external_editor == NULL || *external_editor == '\0') {
		show_oops(t, "Setting external_editor not set");
		return (1);
	}
	if (webkit_web_view_is_loading(t->wv)) {
		show_oops(t, "Webpage is still loading.");
		return (1);
	}
	if ((r = webkit_web_view_get_main_resource(t->wv)) == NULL) {
		show_oops(t, "no page source");
		return (1);
	}
	webkit_web_resource_get_data(r, NULL, edit_src_data_cb,
	    edit_args_new(t));

	return (0);
}

int
edit_element_cb(const char *contents, gpointer data)
{
	struct tab		*t;
	char			*q, *js;

	if ((t = edit_find_tab(data)) == NULL)
		return (0);

	q = js_quote(contents);
	js = g_strdup_printf("xt.editSet(%s);", q);
	run_script(t, js);
	g_free(js);
	g_free(q);

	return (0);
}

/* script_result() calls this with the text of the focused entry */
void
edit_element_start(struct tab *t, const char *text)
{
	open_external_editor(t, text, &edit_element_cb, edit_args_new(t));
}

int
edit_element(struct tab *t, struct karg *a)
{
	if (external_editor == NULL || *external_editor == '\0') {
		show_oops(t, "Setting external_editor not set");
		return (0);
	}
	run_script(t, "xt.editGet();");

	return (0);
}
