/*
 * Copyright (c) 2010, 2011 Marco Peereboom <marco@peereboom.us>
 * Copyright (c) 2011 Stevan Andjelkovic <stevan@student.chalmers.se>
 * Copyright (c) 2010, 2011, 2012 Edd Barrett <vext01@gmail.com>
 * Copyright (c) 2011 Todd T. Fries <todd@fries.net>
 * Copyright (c) 2011 Raphael Graf <r@undefined.ch>
 * Copyright (c) 2011 Michal Mazurek <akfaew@jasminek.net>
 * Copyright (c) 2012, 2013 Josh Rickmar <jrick@devio.us>
 * Copyright (c) 2013 David Hill <dhill@mindcry.org>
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
#include "version.h"

#ifndef __MINGW32__
#include <signal.h>
#include <glib-unix.h>
#endif

char		*version = XOMBRERO_VERSION;

#ifdef XT_DEBUG
uint32_t		swm_debug = 0
			    | XT_D_MOVE
			    | XT_D_KEY
			    | XT_D_TAB
			    | XT_D_URL
			    | XT_D_CMD
			    | XT_D_NAV
			    | XT_D_DOWNLOAD
			    | XT_D_CONFIG
			    | XT_D_JS
			    | XT_D_FAVORITE
			    | XT_D_PRINTING
			    | XT_D_COOKIE
			    | XT_D_KEYBINDING
			    | XT_D_CLIP
			    | XT_D_BUFFERCMD
			    | XT_D_INSPECTOR
			    | XT_D_VISITED
			    | XT_D_HISTORY
			    ;
#endif

char		*icons[] = {
	"xombreroicon16.png",
	"xombreroicon32.png",
	"xombreroicon48.png",
	"xombreroicon64.png",
	"xombreroicon128.png"
};

struct session {
	TAILQ_ENTRY(session)	entry;
	const gchar		*name;
};
TAILQ_HEAD(session_list, session);

struct undo {
	TAILQ_ENTRY(undo)	entry;
	gchar			*uri;
	WebKitWebViewSessionState *state;
};
TAILQ_HEAD(undo_tailq, undo);

struct command_entry {
	char				*line;
	TAILQ_ENTRY(command_entry)	entry;
};
TAILQ_HEAD(command_list, command_entry);

/* defines */
#define XT_CACHE_DIR		("cache")
#define XT_CERT_DIR		("certs")
#define XT_CERT_CACHE_DIR	("certs_cache")
#define XT_JS_DIR		("js")
#define XT_SESSIONS_DIR		("sessions")
#define XT_TEMP_DIR		("tmp")
#define XT_QMARKS_FILE		("quickmarks")
#define XT_SAVED_TABS_FILE	("main_session")
#define XT_RESTART_TABS_FILE	("restart_tabs")
#define XT_SOCKET_FILE		("socket")
#define XT_SAVE_SESSION_ID	("SESSION_NAME=")
#define XT_SEARCH_FILE		("search_history")
#define XT_COMMAND_FILE		("command_history")
#define XT_DLMAN_REFRESH	"10"
#define XT_MAX_UNDO_CLOSE_TAB	(32)
#define XT_PRINT_EXTRA_MARGIN	10
#define XT_URL_REGEX		("^[[:blank:]]*[^[:blank:]]*([[:alnum:]-]+\\.)+[[:alnum:]-][^[:blank:]]*[[:blank:]]*$")
#define XT_INVALID_MARK		(-1) /* XXX this is a double, maybe use something else, like a nan */
#define XT_MAX_CERTS		(32)

/* colors */
#define XT_COLOR_RED		"#cc0000"
#define XT_COLOR_YELLOW		"#ffff66"
#define XT_COLOR_BLUE		"lightblue"
#define XT_COLOR_GREEN		"#99ff66"
#define XT_COLOR_WHITE		"white"
#define XT_COLOR_BLACK		"black"

#define XT_COLOR_CT_BACKGROUND	"#000000"
#define XT_COLOR_CT_INACTIVE	"#dddddd"
#define XT_COLOR_CT_ACTIVE	"#bbbb00"
#define XT_COLOR_CT_SEPARATOR	"#555555"

#define XT_COLOR_SB_SEPARATOR	"#555555"

/* CSS element names */
#define XT_CSS_NORMAL		""
#define XT_CSS_RED		"red"
#define XT_CSS_YELLOW		"yellow"
#define XT_CSS_GREEN		"green"
#define XT_CSS_BLUE		"blue"
#define XT_CSS_HIDDEN		"hidden"
#define XT_CSS_ACTIVE		"active"

#define XT_PROTO_DELIM		"://"

/* actions */
#define XT_MOVE_INVALID		(0)
#define XT_MOVE_DOWN		(1)
#define XT_MOVE_UP		(2)
#define XT_MOVE_BOTTOM		(3)
#define XT_MOVE_TOP		(4)
#define XT_MOVE_PAGEDOWN	(5)
#define XT_MOVE_PAGEUP		(6)
#define XT_MOVE_HALFDOWN	(7)
#define XT_MOVE_HALFUP		(8)
#define XT_MOVE_LEFT		(9)
#define XT_MOVE_FARLEFT		(10)
#define XT_MOVE_RIGHT		(11)
#define XT_MOVE_FARRIGHT	(12)
#define XT_MOVE_PERCENT		(13)
#define XT_MOVE_CENTER		(14)

#define XT_QMARK_SET		(0)
#define XT_QMARK_OPEN		(1)
#define XT_QMARK_TAB		(2)

#define XT_MARK_SET		(0)
#define XT_MARK_GOTO		(1)

#define XT_GO_UP_ROOT		(999)

#define XT_NAV_INVALID		(0)
#define XT_NAV_BACK		(1)
#define XT_NAV_FORWARD		(2)
#define XT_NAV_RELOAD		(3)
#define XT_NAV_STOP		(4)

#define XT_FOCUS_INVALID	(0)
#define XT_FOCUS_URI		(1)
#define XT_FOCUS_SEARCH		(2)

#define XT_SEARCH_INVALID	(0)
#define XT_SEARCH_NEXT		(1)
#define XT_SEARCH_PREV		(2)

#define XT_PASTE_CURRENT_TAB	(0)
#define XT_PASTE_NEW_TAB	(1)

#define XT_SES_DONOTHING	(0)
#define XT_SES_CLOSETABS	(1)

#define XT_PREFIX		(1<<0)
#define XT_USERARG		(1<<1)
#define XT_URLARG		(1<<2)
#define XT_INTARG		(1<<3)
#define XT_SESSARG		(1<<4)
#define XT_SETARG		(1<<5)

#define XT_HINT_NEWTAB		(1<<0)

#define XT_BUFCMD_SZ		(8)

#define XT_EJS_SHOW		(1<<0)

GtkWidget *	create_button(const char *, const char *, int);

void		recalc_tabs(void);
void		recolor_compact_tabs(void);
void		set_current_tab(int page_num);
gboolean	update_statusbar_position(GtkAdjustment*, gpointer);
void		marks_clear(struct tab *t);

/* globals */
extern char		*__progname;
char * const		*start_argv;
struct passwd		*pwd;
GtkWidget		*main_window;
GtkNotebook		*notebook;
GtkWidget		*tab_bar;
GtkWidget		*tab_bar_box;
GtkWidget		*arrow, *abtn;
GdkEvent		*fevent = NULL;
struct tab_list		tabs;
struct history_list	hl;
struct history_list	favs;	/* the addresses for the completion */
int			hl_purge_count = 0;
struct session_list	sessions;
struct wl_list		c_wl;
struct wl_list		js_wl;
struct wl_list		js_host_wl;
struct wl_list		pl_wl;
struct wl_list		force_https;
struct wl_list		adblock_wl;	/* sites that can show ads */
struct wl_list		svil;
struct undo_tailq	undos;
struct keybinding_list	kbl;
struct sp_list		spl;
int			show_welcome = 0;	/* first start of a version */
struct user_agent_list	ua_list;
struct http_accept_list	ha_list;
struct cmd_alias_list	cal;
struct custom_uri_list	cul;
struct command_list	chl;
struct command_list	shl;
struct command_entry	*history_at;
struct command_entry	*search_at;
struct secviolation_list	svl;
struct set_reject_list	srl;
int			undo_count;
int			cmd_history_count = 0;
int			search_history_count = 0;
char			*global_search;
uint64_t		blocked_cookies = 0;
char			named_session[PATH_MAX];
GtkListStore		*completion_model;
GtkListStore		*buffers_store;
char			*stylesheet;

char			*qmarks[XT_NOQMARKS];
int			btn_down;	/* M1 down in any wv */
regex_t			url_re;		/* guess_search regex */

/* starts from 1 to catch atoi() failures when calling xtp_handle_dl() */
int			next_download_id = 1;

void			xxx_dir(char *);
int			icon_size_map(int);
void			activate_uri_entry_cb(GtkWidget*, struct tab *);
void			activate_search_entry_cb(GtkWidget*, struct tab *);
void			find_text(struct tab *, const char *, gboolean);
void			found_text_cb(WebKitFindController *, guint,
			    struct tab *);
void			find_failed_cb(WebKitFindController *, struct tab *);
int			run_mimehandler(struct tab *, char *, const char *,
			    int);
void			hide_cmd(struct tab *);
void			hide_oops(struct tab *);

void
history_delete(struct command_list *l, int *counter)
{
	struct command_entry	*c;

	if (l == NULL || counter == NULL)
		return;

	c = TAILQ_LAST(l, command_list);
	if (c == NULL)
		return;

	TAILQ_REMOVE(l, c, entry);
	*counter -= 1;
	g_free(c->line);
	g_free(c);
}

void
history_add(struct command_list *list, char *file, char *l, int *counter)
{
	struct command_entry	*c;
	FILE			*f;

	if (list == NULL || l == NULL || counter == NULL)
		return;

	/* don't add the same line */
	c = TAILQ_FIRST(list);
	if (c)
		if (!strcmp(c->line + 1 /* skip space */, l))
			return;

	c = g_malloc0(sizeof *c);
	c->line = g_strdup_printf(" %s", l);

	*counter += 1;
	TAILQ_INSERT_HEAD(list, c, entry);

	if (*counter > 1000)
		history_delete(list, counter);

	if (history_autosave && file) {
		f = fopen(file, "w");
		if (f == NULL) {
			show_oops(NULL, "couldn't write history %s", file);
			return;
		}

		TAILQ_FOREACH_REVERSE(c, list, command_list, entry) {
			c->line[0] = ' ';
			fprintf(f, "%s\n", c->line);
		}

		fclose(f);
	}
}

int
history_read(struct command_list *list, char *file, int *counter)
{
	FILE			*f;
	char			*s, line[65536];

	if (list == NULL || file == NULL)
		return (1);

	f = fopen(file, "r");
	if (f == NULL) {
		startpage_add("couldn't open history file %s", file);
		return (1);
	}

	for (;;) {
		s = fgets(line, sizeof line, f);
		if (s == NULL || feof(f) || ferror(f))
			break;
		if ((s = strchr(line, '\n')) == NULL) {
			startpage_add("invalid history file %s", file);
			fclose(f);
			return (1);
		}
		*s = '\0';

		history_add(list, NULL, line + 1, counter);
	}

	fclose(f);

	return (0);
}

/* marks array storage. */
char
indextomark(int i)
{
	if (i < 0 || i >= XT_NOMARKS)
		return (0);

	return XT_MARKS[i];
}

int
marktoindex(char m)
{
	char *ret;

	if ((ret = strchr(XT_MARKS, m)) != NULL)
		return ret - XT_MARKS;

	return (-1);
}

/* quickmarks array storage. */
char
indextoqmark(int i)
{
	if (i < 0 || i >= XT_NOQMARKS)
		return (0);

	return XT_QMARKS[i];
}

int
qmarktoindex(char m)
{
	char *ret;

	if ((ret = strchr(XT_QMARKS, m)) != NULL)
		return ret - XT_QMARKS;

	return (-1);
}

struct tab *
get_current_tab(void)
{
	struct tab		*t;

	TAILQ_FOREACH(t, &tabs, entry) {
		if (t->tab_id == gtk_notebook_get_current_page(notebook))
			return (t);
	}

	warnx("%s: no current tab", __func__);

	return (NULL);
}

int
set_ssl_ca_file(struct settings *s, char *file)
{
	struct stat		sb;
	char			path[PATH_MAX];

	if (file == NULL || strlen(file) == 0)
		file = XT_DS_SSL_CA_FILE;
	expand_tilde(path, sizeof path, file);
	if (strlen(path) && stat(path, &sb)) {
		warnx("no CA file: %s", path);
		return (-1);
	}
	strlcpy(ssl_ca_file, path, sizeof ssl_ca_file);
	return (0);
}

void
set_status(struct tab *t, gchar *fmt, ...)
{
	va_list	ap;
	gchar	*status;

	/* the plugin writes there */
	if (plugin_controls())
		return;

	va_start(ap, fmt);

	status = g_strdup_vprintf(fmt, ap);

	gtk_entry_set_text(GTK_ENTRY(t->sbe.uri), status);

	if (!t->status)
		t->status = status;
	else if (strcmp(t->status, status)) {
		/* set new status */
		g_free(t->status);
		t->status = status;
	} else
		g_free(status);

	va_end(ap);
}

void
hide_cmd(struct tab *t)
{
	DNPRINTF(XT_D_CMD, "%s: tab %d\n", __func__, t->tab_id);

	history_at = NULL; /* just in case */
	search_at = NULL; /* just in case */
	gtk_widget_set_can_focus(t->cmd, FALSE);
	gtk_widget_hide(t->cmd);
}

void
show_cmd(struct tab *t, const char *s)
{
	DNPRINTF(XT_D_CMD, "%s: tab %d\n", __func__, t->tab_id);

	/* without this you can't middle click in t->cmd to paste */
	gtk_entry_set_text(GTK_ENTRY(t->cmd), "");

	history_at = NULL;
	search_at = NULL;
	hide_oops(t);
	gtk_widget_set_can_focus(t->cmd, TRUE);
	gtk_widget_show(t->cmd);

	gtk_widget_grab_focus(GTK_WIDGET(t->cmd));
#if GTK_CHECK_VERSION(3, 0, 0)
	gtk_widget_set_name(t->cmd, XT_CSS_NORMAL);
#else
	gtk_widget_modify_base(t->cmd, GTK_STATE_NORMAL,
	    &t->default_style->base[GTK_STATE_NORMAL]);
#endif
	gtk_entry_set_text(GTK_ENTRY(t->cmd), s);
	gtk_editable_set_position(GTK_EDITABLE(t->cmd), -1);
}

void
hide_buffers(struct tab *t)
{
	gtk_widget_hide(t->buffers);
	gtk_widget_set_can_focus(t->buffers, FALSE);
	gtk_list_store_clear(buffers_store);
}

enum {
	COL_ID		= 0,
	COL_FAVICON,
	COL_TITLE,
	NUM_COLS
};

int
sort_tabs_by_page_num(struct tab ***stabs)
{
	int			num_tabs = 0;
	struct tab		*t;

	num_tabs = gtk_notebook_get_n_pages(notebook);

	*stabs = g_malloc0(num_tabs * sizeof(struct tab *));

	TAILQ_FOREACH(t, &tabs, entry)
		(*stabs)[gtk_notebook_page_num(notebook, t->vbox)] = t;

	return (num_tabs);
}

void
buffers_make_list(void)
{
	GtkTreeIter		iter;
	const gchar		*title = NULL;
	struct tab		**stabs = NULL;
	int			i, num_tabs;

	num_tabs = sort_tabs_by_page_num(&stabs);

	for (i = 0; i < num_tabs; i++)
		if (stabs[i]) {
			gtk_list_store_append(buffers_store, &iter);
			title = get_title(stabs[i], FALSE);
			gtk_list_store_set(buffers_store, &iter,
			    COL_ID, i + 1, /* Enumerate the tabs starting from 1
					    * rather than 0. */
			    COL_FAVICON, gtk_image_get_pixbuf
			        (GTK_IMAGE(stabs[i]->tab_elems.favicon)),
			    COL_TITLE, title,
			    -1);
		}

	g_free(stabs);
}

void
show_buffers(struct tab *t)
{
	GtkTreeIter		iter;
	GtkTreeSelection	*sel;
	GtkTreePath		*path;
	int			index;

	if (gtk_widget_get_visible(GTK_WIDGET(t->buffers)))
		return;

	buffers_make_list();

	sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(t->buffers));
	index = gtk_notebook_get_current_page(notebook);
	path = gtk_tree_path_new_from_indices(index, -1);
	if (gtk_tree_model_get_iter(GTK_TREE_MODEL(buffers_store), &iter, path))
		gtk_tree_selection_select_iter(sel, &iter);
	gtk_tree_path_free(path);

	gtk_widget_show(t->buffers);
	gtk_widget_set_can_focus(t->buffers, TRUE);
	gtk_widget_grab_focus(GTK_WIDGET(t->buffers));
}

void
toggle_buffers(struct tab *t)
{
	if (gtk_widget_get_visible(t->buffers))
		hide_buffers(t);
	else
		show_buffers(t);
}

int
buffers(struct tab *t, struct karg *args)
{
	show_buffers(t);

	return (0);
}

int
set_scrollbar_visibility(struct tab *t, int visible)
{
	t->hide_scrollbars = !visible;
	wk2_update_styles(t);

	return (0);
}

void
hide_oops(struct tab *t)
{
	/* a question stays until the user answers it */
	if (t->mode_cb == NULL)
		gtk_widget_hide(t->oops);
}

void
show_oops(struct tab *at, const char *fmt, ...)
{
	va_list			ap;
	char			*msg = NULL;
	struct tab		*t = NULL;

	if (fmt == NULL)
		return;

	if (at == NULL) {
		if ((t = get_current_tab()) == NULL)
			return;
	} else
		t = at;

	va_start(ap, fmt);
	if ((msg = g_strdup_vprintf(fmt, ap)) == NULL)
		errx(1, "show_oops failed");
	va_end(ap);

	if (plugin && plugin->message) {
		plugin->message(msg);
		g_free(msg);
		return;
	}

	/* the message replaces a question, so no key is the answer now */
	t->mode_cb = NULL;
	t->mode_cb_data = NULL;

	/* the command bar stays: the user can type a command at this time */
	gtk_entry_set_text(GTK_ENTRY(t->oops), msg);
	gtk_widget_show(t->oops);

	if (msg)
		g_free(msg);
}

char			work_dir[PATH_MAX];
char			certs_dir[PATH_MAX];
char			certs_cache_dir[PATH_MAX];
char			js_dir[PATH_MAX];
char			cache_dir[PATH_MAX];
char			sessions_dir[PATH_MAX];
char			temp_dir[PATH_MAX];
char			cookie_file[PATH_MAX];
WebKitWebView		*related_wv;	/* opener of the next new tab */
char			rc_fname[PATH_MAX];

struct mime_type_list	mtl;
struct alias_list	aliases;

/* protos */
struct tab		*create_new_tab(const char *, struct undo *, int, int);
void			setzoom_webkit(struct tab *, int);
int			download_rb_cmp(struct download *, struct download *);
gboolean		cmd_execute(struct tab *t, char *str);

int
history_rb_cmp(struct history *h1, struct history *h2)
{
	return (strcmp(h1->uri, h2->uri));
}
RB_GENERATE(history_list, history, entry, history_rb_cmp);

int
download_rb_cmp(struct download *e1, struct download *e2)
{
	return (e1->id < e2->id ? -1 : e1->id > e2->id);
}
RB_GENERATE(download_list, download, entry, download_rb_cmp);

int
secviolation_rb_cmp(struct secviolation *s1, struct secviolation *s2)
{
	return (s1->xtp_arg < s2->xtp_arg ? -1 : s1->xtp_arg > s2->xtp_arg);
}
RB_GENERATE(secviolation_list, secviolation, entry, secviolation_rb_cmp);

int
user_agent_rb_cmp(struct user_agent *ua1, struct user_agent *ua2)
{
	return (ua1->id < ua2->id ? -1 : ua1->id > ua2->id);
}
RB_GENERATE(user_agent_list, user_agent, entry, user_agent_rb_cmp);

int
http_accept_rb_cmp(struct http_accept *ha1, struct http_accept *ha2)
{
	return (ha1->id < ha2->id ? -1 : ha1->id > ha2->id);
}
RB_GENERATE(http_accept_list, http_accept, entry, http_accept_rb_cmp);


struct valid_url_types {
	char		*type;
} vut[] = {
	{ "http://" },
	{ "https://" },
	{ "ftp://" },
	{ "file://" },
	{ XT_URI_ABOUT },
	{ XT_XTP_STR },
};

int
valid_url_type(const char *url)
{
	int			i;

	for (i = 0; i < LENGTH(vut); i++)
		if (!strncasecmp(vut[i].type, url, strlen(vut[i].type)))
			return (0);

	return (1);
}

char *
match_alias(const char *url_in)
{
	struct alias		*a;
	char			*arg;
	char			*url_out = NULL, *search, *enc_arg;
	char			**sv;

	search = g_strdup(url_in);
	arg = search;
	if (strsep(&arg, " \t") == NULL) {
		show_oops(NULL, "match_alias: NULL URL");
		goto done;
	}

	TAILQ_FOREACH(a, &aliases, entry) {
		if (!strcmp(search, a->a_name))
			break;
	}

	if (a != NULL) {
		DNPRINTF(XT_D_URL, "match_alias: matched alias %s\n",
		    a->a_name);
		if (arg == NULL)
			arg = "";
		enc_arg = xt_uri_encode(arg);
		sv = g_strsplit(a->a_uri, "%s", 2);
		if (arg != NULL)
			url_out = g_strjoinv(enc_arg, sv);
		else
			url_out = g_strjoinv("", sv);
		g_free(enc_arg);
		g_strfreev(sv);
	}
done:
	g_free(search);
	return (url_out);
}

char *
guess_url_type(const char *url_in)
{
	struct stat		sb;
	char			cwd[PATH_MAX] = {0};
	char			*url_out = NULL, *enc_search = NULL;
	char			*path = NULL;
	char			**sv = NULL;
	int			i;


	/* substitute aliases */
	url_out = match_alias(url_in);
	if (url_out != NULL)
		return (url_out);

	/* see if we are an about page */
	if (!strncmp(url_in, XT_URI_ABOUT, XT_URI_ABOUT_LEN))
		for (i = 0; i < about_list_size(); i++)
			if (!strcmp(&url_in[XT_URI_ABOUT_LEN],
			    about_list[i].name)) {
				url_out = g_strdup(url_in);
				goto done;
			}

	if (guess_search && url_regex &&
	    !(g_str_has_prefix(url_in, "http://") ||
	    g_str_has_prefix(url_in, "https://"))) {
		if (regexec(&url_re, url_in, 0, NULL, 0)) {
			/* invalid URI so search instead */
			enc_search = xt_uri_encode(url_in);
			sv = g_strsplit(search_string, "%s", 2);
			url_out = g_strjoinv(enc_search, sv);
			g_free(enc_search);
			g_strfreev(sv);
			goto done;
		}
	}

	/* XXX not sure about this heuristic */
	if (stat(url_in, &sb) == 0) {
		if (url_in[0] == '/')
			url_out = g_filename_to_uri(url_in, NULL, NULL);
		else {
			if (getcwd(cwd, PATH_MAX) != NULL) {
				path = g_strdup_printf("%s" PS "%s", cwd,
				    url_in);
				url_out = g_filename_to_uri(path, NULL, NULL);
				g_free(path);
			}
		}
	} else
		url_out = g_strdup_printf("http://%s", url_in); /* guess http */
done:
	DNPRINTF(XT_D_URL, "guess_url_type: guessed %s\n", url_out);

	return (url_out);
}

/* the text of a new tab: what the user typed, but without a login */
static char *
new_tab_label(const char *title)
{
	const char		*uri = title;
	char			*guess = NULL, *shown;

	/* load_uri() finds the address in the same way */
	while (isspace((unsigned char)*uri))
		uri++;
	if (valid_url_type(uri))
		uri = guess = guess_url_type(uri);
	shown = uri_hide_login(uri);
	if (g_strcmp0(shown, uri) == 0) {
		g_free(shown);
		shown = g_strdup(title);
	}
	g_free(guess);

	return (shown);
}

void
set_normal_tab_meaning(struct tab *t)
{
	if (t == NULL)
		return;

	set_xtp_meaning(t, XT_XTP_TAB_MEANING_NORMAL);
}

/*
 * The user asked for this load.  Only its address has the right to start a
 * program: the old page can still ask for others until the load starts.
 */
void
user_load_set(struct tab *t, const char *uri)
{
	char			*s = g_strdup(uri);

	g_free(t->user_load);
	t->user_load = s;
	t->user_state = XT_UL_NONE;
}

/* the address comes from a page or a file, not from the user */
static void
user_load_drop(struct tab *t)
{
	if (t == NULL)
		return;
	user_load_set(t, NULL);
	t->user_act = 0;
}

void
load_uri(struct tab *t, const gchar *uri)
{
	struct karg	args;
	gchar		*newuri = NULL;
	char		*shown;
	int		i;

	if (uri == NULL)
		return;

	/* Strip leading spaces. */
	while (*uri && isspace((unsigned char)*uri))
		uri++;

	if (strlen(uri) == 0) {
		blank(t, NULL);
		return;
	}

	set_normal_tab_meaning(t);

	if (valid_url_type(uri)) {
		if ((newuri = guess_url_type(uri)) != NULL)
			uri = newuri;
		else
			uri = "";
	}

	/* clear :cert show host */
	if (t->about_cert_host) {
		g_free(t->about_cert_host);
		t->about_cert_host = NULL;
	}

	if (!strncmp(uri, XT_URI_ABOUT, XT_URI_ABOUT_LEN)) {
		for (i = 0; i < about_list_size(); i++)
			if (!strcmp(&uri[XT_URI_ABOUT_LEN], about_list[i].name) &&
			    about_list[i].func != NULL) {
				bzero(&args, sizeof args);
				about_list[i].func(t, &args);
				gtk_widget_set_sensitive(GTK_WIDGET(t->stop),
				    FALSE);
				goto done;
			}
		show_oops(t, "invalid about page");
		goto done;
	}

	/* remove old HTTPS cert chain (if any) */
	if (t->pem) {
		g_free(t->pem);
		t->pem = NULL;
	}

	shown = uri_hide_login(uri);
	set_status(t, "Loading: %s", shown);
	marks_clear(t);
	t->load_next = XT_LO_USER;
	t->user_act = 1;
	webkit_web_view_load_uri(t->wv, uri);
	/* webkit writes the address in its own way */
	user_load_set(t, webkit_web_view_get_uri(t->wv));
	/* last, because uri can be the text of the entry */
	if (strcmp(shown, uri))
		gtk_entry_set_text(GTK_ENTRY(t->uri_entry), shown);
	g_free(shown);
done:
	if (newuri)
		g_free(newuri);
}

/* load an address that the user did not choose */
void
load_uri_page(struct tab *t, const gchar *uri)
{
	load_uri(t, uri);
	t->load_next = XT_LO_PAGE;
	user_load_drop(t);
}

/* for the screen, for files and for programs; webkit knows the login */
const gchar *
get_uri(struct tab *t)
{
	char			*uri;

	if (t->load_status == XT_LOAD_FAILED &&
	    !t->download_requested)
		return (NULL);
	if (t->xtp_meaning != XT_XTP_TAB_MEANING_NORMAL)
		return (t->tmp_uri);

	/* keep the text while it is the same, because callers use it */
	uri = uri_hide_login(webkit_web_view_get_uri(t->wv));
	if (g_strcmp0(uri, t->shown_uri)) {
		g_free(t->shown_uri);
		t->shown_uri = uri;
	} else
		g_free(uri);

	return (t->shown_uri);
}

void
set_xtp_meaning(struct tab *t, int tab_meaning)
{
	t->xtp_meaning = tab_meaning;
	if (tab_meaning == XT_XTP_TAB_MEANING_NORMAL) {
		if (t->session_key != NULL) {
			g_free(t->session_key);
			t->session_key = NULL;
		}
	} else {
		/* the page itself comes next */
		t->load_next = XT_LO_ABOUT;

		/* use tmp_uri to make sure it is g_freed */
		if (t->tmp_uri)
			g_free(t->tmp_uri);
		t->tmp_uri = g_strdup_printf("%s%s", XT_URI_ABOUT,
			 about_list[t->xtp_meaning].name);
	}
}

const gchar *
get_title(struct tab *t, bool window)
{
	const gchar		*set = NULL, *title = NULL;

	if (t->load_status == XT_LOAD_PROVISIONAL ||
	    (t->load_status == XT_LOAD_FAILED && !t->download_requested) ||
	    t->xtp_meaning == XT_XTP_TAB_MEANING_BL)
		goto notitle;

	/* webkit gives an empty title until it knows the title */
	title = webkit_web_view_get_title(t->wv);
	if ((set = title && *title ? title : get_uri(t)))
		return set;

notitle:
	set = window ? XT_NAME : "(untitled)";

	return set;
}

struct mime_type *
find_mime_type(char *mime_type)
{
	struct mime_type	*m, *def = NULL, *rv = NULL;

	TAILQ_FOREACH(m, &mtl, entry) {
		if (m->mt_default &&
		    !strncmp(mime_type, m->mt_type, strlen(m->mt_type)))
			def = m;

		if (m->mt_default == 0 && !strcmp(mime_type, m->mt_type)) {
			rv = m;
			break;
		}
	}

	if (rv == NULL)
		rv = def;

	return (rv);
}

/* the result is safe as text and as the value of a quoted attribute */
gchar *
html_escape(const char *val)
{
	if (val == NULL)
		return (NULL);

	return (g_markup_escape_text(val, -1));
}

struct wl_entry *
wl_find_uri(const gchar *s, struct wl_list *wl)
{
	struct xt_uri		*u;
	char			*ss;
	struct wl_entry		*w;

	if (s == NULL || wl == NULL)
		return (NULL);

	/* a bare host is also fine */
	ss = g_strdup_printf("%s%s", strstr(s, "://") ? "" : "http://", s);
	u = xt_uri_new(ss);
	g_free(ss);
	w = u ? wl_find(strcmp(u->scheme, "file") ? u->host : XT_WL_LOCAL,
	    wl) : NULL;
	xt_uri_free(u);

	return (w);
}

#define XT_JS_DONE		("done;")
#define XT_JS_DONE_LEN		(strlen(XT_JS_DONE))
#define XT_JS_INSERT		("insert;")
#define XT_JS_INSERT_LEN	(strlen(XT_JS_INSERT))

/* like webkit: only a local page or one of our pages can open a local file */
static int
local_uri_denied(struct tab *t, const char *uri)
{
	if (g_ascii_strncasecmp(uri, "file:", strlen("file:")))
		return (0);
	if (t->page_uri && (g_str_has_prefix(t->page_uri, "file:") ||
	    g_str_has_prefix(t->page_uri, XT_XTP_STR)))
		return (0);
	show_oops(t, "a web page can't open a local file");

	return (1);
}

/* handle the return value of a script that ran in our script world */
void
script_result(struct tab *t, const char *s)
{
	if (g_str_has_prefix(s, "insert;")) {
		/* a hint or :insert found a text entry */
		if (gtk_widget_get_visible(t->cmd))
			hide_cmd(t);
		focus_webview(t);
		t->mode = XT_MODE_INSERT;
		t->dom_input = 1;
	} else if (g_str_has_prefix(s, "none;")) {
		/* the page has no text entry */
		if (t->mode == XT_MODE_INSERT)
			t->mode = XT_MODE_COMMAND;
	} else if (g_str_has_prefix(s, "done;")) {
		if (gtk_widget_get_visible(t->cmd))
			hide_cmd(t);
	} else if (g_str_has_prefix(s, "newtab;")) {
		if (gtk_widget_get_visible(t->cmd))
			hide_cmd(t);
		if (local_uri_denied(t, s + strlen("newtab;")))
			return;
		create_new_tab(s + strlen("newtab;"), NULL, ctrl_click_focus,
		    -1);
	} else if (g_str_has_prefix(s, "edit;"))
		edit_element_start(t, s + strlen("edit;"));
	else if (g_str_has_prefix(s, "noedit;"))
		show_oops(t, "No active text element!");
}

void
enable_hints(struct tab *t)
{
	char			*s;

	DNPRINTF(XT_D_JS, "%s: tab %d\n", __func__, t->tab_id);

	s = g_strdup_printf("hints.createHints('', '%c', %d);",
	    t->new_tab ? 'F' : 'f', hinting_font_size);
	run_script(t, s);
	g_free(s);
	t->mode = XT_MODE_HINT;
}

void
disable_hints(struct tab *t)
{
	DNPRINTF(XT_D_JS, "%s: tab %d\n", __func__, t->tab_id);

	run_script(t, "hints.clearHints();");
	t->mode = XT_MODE_COMMAND;
	t->new_tab = 0;
}

int
passthrough(struct tab *t, struct karg *args)
{
	t->mode = XT_MODE_PASSTHROUGH;
	return (0);
}

int
modurl(struct tab *t, struct karg *args)
{
	const gchar		*uri = NULL;
	char			*u = NULL;

	/* XXX kind of a bad hack, but oh well */
	if (gtk_widget_has_focus(t->uri_entry)) {
		if ((uri = gtk_entry_get_text(GTK_ENTRY(t->uri_entry))) &&
		    (strlen(uri))) {
			u = g_strdup_printf("www.%s.com", uri);
			gtk_entry_set_text(GTK_ENTRY(t->uri_entry), u);
			g_free(u);
			activate_uri_entry_cb(t->uri_entry, t);
		}
	}
	return (0);
}

int
modsearchentry(struct tab *t, struct karg *args)
{
	const gchar		*s = NULL;
	struct tab		*tt;

	/* XXX kind of a bad hack (in honor of the modurl hack) */
	if (gtk_widget_has_focus(t->search_entry)) {
		if ((s = gtk_entry_get_text(GTK_ENTRY(t->search_entry))) &&
		    (strlen(s))) {
			tt = create_new_tab(NULL, NULL, 1, -1);
			if (tt == NULL)
				return (0);
			gtk_entry_set_text(GTK_ENTRY(tt->search_entry), s);
			activate_search_entry_cb(t->search_entry,tt);
			gtk_entry_set_text(GTK_ENTRY(t->search_entry), "");
		}
	}
	return (0);
}

/* one key can do the work for the entry that has the focus */
int
modentry(struct tab *t, struct karg *args)
{
	if (gtk_widget_has_focus(t->uri_entry))
		return (modurl(t, args));
	return (modsearchentry(t, args));
}

int
hint(struct tab *t, struct karg *args)
{

	DNPRINTF(XT_D_JS, "hint: tab %d args %d\n", t->tab_id, args->i);

	if (t->mode == XT_MODE_HINT) {
		if (args->i == XT_HINT_NEWTAB)
			t->new_tab = 1;
		enable_hints(t);
	} else
		disable_hints(t);

	return (0);
}

void
apply_style(struct tab *t)
{
	t->styled = 1;
	wk2_update_styles(t);
}

void
remove_style(struct tab *t)
{
	t->styled = 0;
	wk2_update_styles(t);
}

int
userstyle_cmd(struct tab *t, struct karg *args)
{
	char			script[PATH_MAX] = {'\0'};
	char			*script_uri;
	struct tab		*tt;

	DNPRINTF(XT_D_JS, "userstyle_cmd: tab %d\n", t->tab_id);

	if (args->s != NULL && strlen(args->s)) {
		expand_tilde(script, sizeof script, args->s);
		script_uri = g_filename_to_uri(script, NULL, NULL);
	} else
		script_uri = g_strdup(userstyle);

	if (script_uri == NULL)
		return (1);

	switch (args->i) {
	case XT_STYLE_CURRENT_TAB:
		if (t->styled && !strcmp(script_uri, t->stylesheet))
			remove_style(t);
		else {
			if (t->stylesheet)
				g_free(t->stylesheet);
			t->stylesheet = g_strdup(script_uri);
			apply_style(t);
		}
		break;
	case XT_STYLE_GLOBAL:
		if (userstyle_global && !strcmp(script_uri, t->stylesheet)) {
			userstyle_global = 0;
			TAILQ_FOREACH(tt, &tabs, entry)
				remove_style(tt);
		} else {
			userstyle_global = 1;

			/* need to save this stylesheet for new tabs */
			if (stylesheet)
				g_free(stylesheet);
			stylesheet = g_strdup(script_uri);

			TAILQ_FOREACH(tt, &tabs, entry) {
				if (tt->stylesheet)
					g_free(tt->stylesheet);
				tt->stylesheet = g_strdup(script_uri);
				apply_style(tt);
			}
		}
		break;
	}

	g_free(script_uri);

	return (0);
}

int
quit(struct tab *t, struct karg *args)
{
	if (save_global_history)
		save_global_history_to_disk(t);

	cookies_quit();

	return (1);
}

#ifndef __MINGW32__
#define XT_QUIT_SIGNAL_DELAY	(2)	/* seconds */

static int		quit_pipe[2];

static void
quit_signal(int sig)
{
	static volatile sig_atomic_t	first;
	struct timespec			now;
	int				saved_errno = errno;

	/*
	 * A shell and the kernel can both send a signal when a terminal closes.
	 * Only a signal that comes later means that quit() does not work.
	 */
	clock_gettime(CLOCK_MONOTONIC, &now);
	if (first == 0) {
		first = now.tv_sec;
		if (write(quit_pipe[1], "", 1) == -1)
			_exit(1);
	} else if (now.tv_sec - first > XT_QUIT_SIGNAL_DELAY) {
		signal(sig, SIG_DFL);
		raise(sig);
	}
	errno = saved_errno;
}

static gboolean
quit_pipe_cb(gint fd, GIOCondition cond, gpointer data)
{
	quit(NULL, NULL);

	return (FALSE);
}

static void
quit_signals_init(void)
{
	int			i, sigs[] = { SIGHUP, SIGINT, SIGTERM };
	struct sigaction	sa, old;

	if (!g_unix_open_pipe(quit_pipe, FD_CLOEXEC, NULL)) {
		warnx("%s: no pipe", __func__);
		return;
	}
	g_unix_fd_add(quit_pipe[0], G_IO_IN, quit_pipe_cb, NULL);

	bzero(&sa, sizeof sa);
	sigemptyset(&sa.sa_mask);
	sa.sa_handler = quit_signal;
	sa.sa_flags = SA_RESTART;

	/* nohup and the shell can ignore a signal, that must not change */
	for (i = 0; i < LENGTH(sigs); i++)
		if (sigaction(sigs[i], NULL, &old) == 0 &&
		    old.sa_handler != SIG_IGN)
			sigaction(sigs[i], &sa, NULL);
}
#endif

void
restore_sessions_list(void)
{
	DIR		*sdir = NULL;
	struct dirent	*dp = NULL;
	struct session	*s;
	int		reg;

	sdir = opendir(sessions_dir);
	if (sdir) {
		while ((dp = readdir(sdir)) != NULL) {
#if defined __MINGW32__
			reg = 1; /* windows only has regular files */
#else
			reg = dp->d_type == DT_REG;
#endif
			if (dp && reg) {
				s = g_malloc(sizeof(struct session));
				s->name = g_strdup(dp->d_name);
				TAILQ_INSERT_TAIL(&sessions, s, entry);
			}
		}
		closedir(sdir);
	}
}

int
open_tabs(struct tab *t, struct karg *a)
{
	char		file[PATH_MAX];
	FILE		*f = NULL;
	char		*uri = NULL;
	int		rv = 1;
	struct tab	*ti, *tt;

	if (a == NULL)
		goto done;

	ti = TAILQ_LAST(&tabs, tab_list);

	snprintf(file, sizeof file, "%s" PS "%s", sessions_dir, a->s);
	if ((f = fopen(file, "r")) == NULL)
		goto done;

	for (;;) {
		if ((uri = fparseln(f, NULL, NULL, "\0\0\0", 0)) == NULL) {
			if (feof(f) || ferror(f))
				break;
		} else {
			/* retrieve session name */
			if (g_str_has_prefix(uri, XT_SAVE_SESSION_ID)) {
				strlcpy(named_session,
				    &uri[strlen(XT_SAVE_SESSION_ID)],
				    sizeof named_session);
				continue;
			}

			if (strlen(uri))
				user_load_drop(create_new_tab(uri, NULL, 1,
				    -1));

			free(uri);
		}
	}

	/* close open tabs */
	if (a->i == XT_SES_CLOSETABS && ti != NULL) {
		for (;;) {
			tt = TAILQ_FIRST(&tabs);
			if (tt == NULL)
				break;
			if (tt != ti) {
				delete_tab(tt);
				continue;
			}
			delete_tab(tt);
			break;
		}
	}

	rv = 0;
done:
	if (f)
		fclose(f);

	return (rv);
}

int
restore_saved_tabs(void)
{
	char		file[PATH_MAX];
	int		unlink_file = 0;
	struct stat	sb;
	struct karg	a;
	int		rv = 0;

	snprintf(file, sizeof file, "%s" PS "%s",
	    sessions_dir, XT_RESTART_TABS_FILE);
	if (stat(file, &sb) == -1)
		a.s = XT_SAVED_TABS_FILE;
	else {
		unlink_file = 1;
		a.s = XT_RESTART_TABS_FILE;
	}

	a.i = XT_SES_DONOTHING;
	rv = open_tabs(NULL, &a);

	if (unlink_file)
		unlink(file);

	return (rv);
}

int
save_tabs(struct tab *t, struct karg *a)
{
	char			file[PATH_MAX];
	FILE			*f;
	int			num_tabs = 0, i;
	struct tab		**stabs = NULL;

	/* tab may be null here */

	if (a == NULL)
		return (1);
	if (a->s == NULL)
		snprintf(file, sizeof file, "%s" PS "%s",
		    sessions_dir, named_session);
	else
		snprintf(file, sizeof file, "%s" PS "%s", sessions_dir, a->s);

	if ((f = fopen(file, "w")) == NULL) {
		show_oops(t, "Can't open save_tabs file: %s", strerror(errno));
		return (1);
	}

	/* save session name */
	fprintf(f, "%s%s\n", XT_SAVE_SESSION_ID, named_session);

	/* Save tabs, in the order they are arranged in the notebook. */
	num_tabs = sort_tabs_by_page_num(&stabs);

	for (i = 0; i < num_tabs; i++)
		if (stabs[i]) {
			if (get_uri(stabs[i]) != NULL)
				fprintf(f, "%s\n", get_uri(stabs[i]));
			else if (gtk_entry_get_text(GTK_ENTRY(
			    stabs[i]->uri_entry)))
				fprintf(f, "%s\n", gtk_entry_get_text(GTK_ENTRY(
				    stabs[i]->uri_entry)));
		}

	g_free(stabs);

	/* try and make sure this gets to disk NOW. XXX Backup first? */
	if (fflush(f) != 0 || fsync(fileno(f)) != 0) {
		show_oops(t, "May not have managed to save session: %s",
		    strerror(errno));
	}

	fclose(f);

	return (0);
}

int
save_tabs_and_quit(struct tab *t, struct karg *args)
{
	struct karg		a;

	a.s = NULL;
	save_tabs(t, &a);
	quit(t, NULL);

	return (1);
}

void
expand_tilde(char *path, size_t len, const char *s)
{
	struct passwd		*pwd;
	int			i;
	char			user[LOGIN_NAME_MAX];
	const char		*sc = s;

	if (path == NULL || s == NULL)
		errx(1, "expand_tilde");

	if (s[0] != '~') {
		strlcpy(path, sc, len);
		return;
	}

	++s;
	for (i = 0; s[i] != PSC && s[i] != '\0'; ++i) {
		/* too long for a user name */
		if (i == sizeof user - 1) {
			strlcpy(path, sc, len);
			return;
		}
		user[i] = s[i];
	}
	user[i] = '\0';
	s = &s[i];

	pwd = strlen(user) == 0 ? getpwuid(getuid()) : getpwnam(user);
	if (pwd == NULL)
		strlcpy(path, sc, len);
	else
		snprintf(path, len, "%s%s", pwd->pw_dir, s);
}

int
run_page_script(struct tab *t, struct karg *args)
{
	const gchar		*uri;
	char			*tmp, script[PATH_MAX];
	char			*sv[3];

	tmp = args->s != NULL && strlen(args->s) > 0 ? args->s : default_script;
	if (tmp[0] == '\0') {
		show_oops(t, "no script specified");
		return (1);
	}

	if ((uri = get_uri(t)) == NULL) {
		show_oops(t, "tab is empty, not running script");
		return (1);
	}

	expand_tilde(script, sizeof script, tmp);

	sv[0] = script;
	sv[1] = (char *)uri;
	sv[2] = NULL;
	if (!spawn_program(sv, 0, NULL, NULL)) {
		show_oops(t, "%s: could not spawn process: %s %s", __func__,
		    sv[0], sv[1]);
		return (1);
	} else
		show_oops(t, "running: %s %s", sv[0], sv[1]);

	return (0);
}

int
yank_uri(struct tab *t, struct karg *args)
{
	const gchar		*uri;
	GtkClipboard		*clipboard, *primary;

	if ((uri = get_uri(t)) == NULL)
		return (1);

	primary = gtk_clipboard_get(GDK_SELECTION_PRIMARY);
	clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
	gtk_clipboard_set_text(primary, uri, -1);
	gtk_clipboard_set_text(clipboard, uri, -1);

	return (0);
}

int
paste_uri(struct tab *t, struct karg *args)
{
	GtkClipboard		*clipboard, *primary;
	gchar			*c = NULL, *p = NULL, *uri;
	int			i;

	clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
	primary = gtk_clipboard_get(GDK_SELECTION_PRIMARY);
	c = gtk_clipboard_wait_for_text(clipboard);
	p = gtk_clipboard_wait_for_text(primary);

	if (c || p) {
#ifdef __MINGW32__
		/* Windows try clipboard first */
		uri = c ? c : p;
#else
		/* UNIX try primary first */
		uri = p ? p : c;
#endif
		/* replace all newlines with spaces */
		for (i = 0; uri[i] != '\0'; ++i)
			if (uri[i] == '\n')
				uri[i] = ' ';

		while (*uri && isspace((unsigned char)*uri))
			uri++;
		if (strlen(uri) == 0) {
			show_oops(t, "empty paste buffer");
			goto done;
		}
		if (guess_search == 0 && valid_url_type(uri)) {
			/* we can be clever and paste this in search box */
			show_oops(t, "not a valid URL");
			goto done;
		}

		if (args->i == XT_PASTE_CURRENT_TAB)
			load_uri(t, uri);
		else if (args->i == XT_PASTE_NEW_TAB)
			create_new_tab(uri, NULL, 1, -1);
	}

done:
	if (c)
		g_free(c);
	if (p)
		g_free(p);

	return (0);
}

void
js_toggle_cb(GtkWidget *w, struct tab *t)
{
	struct karg		a;
	int			es, set;

	g_object_get(G_OBJECT(t->settings),
	    "enable-javascript-markup", &es, (char *)NULL);
	es = !es;
	if (es)
		set = XT_WL_ENABLE;
	else
		set = XT_WL_DISABLE;

	a.i = set | XT_WL_TOPLEVEL;
	toggle_pl(t, &a);

	a.i = set | XT_WL_TOPLEVEL;
	toggle_cwl(t, &a);

	a.i = XT_WL_TOGGLE | XT_WL_TOPLEVEL | XT_WL_RELOAD;
	toggle_js(t, &a);
}

void
proxy_toggle_cb(GtkWidget *w, struct tab *t)
{
	struct karg		args = {0};

	args.i = XT_PRXY_TOGGLE;
	proxy_cmd(t, &args);
}

struct src_args {
	WebKitWebView		*wv;
	char			*uri;
};

static void
toggle_src_cb(GObject *o, GAsyncResult *res, gpointer data)
{
	struct src_args		*a = data;
	struct tab		*t;
	guchar			*buf;
	gsize			len;
	char			*s, *esc, *html;

	buf = webkit_web_resource_get_data_finish(WEBKIT_WEB_RESOURCE(o), res,
	    &len, NULL);
	t = wk2_find_tab(a->wv);
	if (buf == NULL) {
		if (t)
			show_oops(t, "can't read the page source");
		goto done;
	}
	/* the tab can show a different page by now */
	if (t && !g_strcmp0(get_uri(t), a->uri)) {
		s = g_utf8_make_valid((char *)buf, len);
		esc = g_markup_escape_text(s, -1);
		html = g_strdup_printf("<html><head><title>Source</title>"
		    XT_SCHEME_STYLE
		    "</head><body><pre style='white-space: pre-wrap'>%s</pre>"
		    "</body></html>", esc);
		t->load_next = XT_LO_SOURCE;
		webkit_web_view_load_alternate_html(a->wv, html,
		    webkit_web_view_get_uri(a->wv), NULL);
		g_free(html);
		g_free(esc);
		g_free(s);
	}
	g_free(buf);
done:
	g_object_unref(a->wv);
	g_free(a->uri);
	g_free(a);
}

int
toggle_src(struct tab *t, struct karg *args)
{
	WebKitWebResource	*r;
	struct src_args		*a;
	const gchar		*uri;

	if (t == NULL)
		return (0);

	uri = get_uri(t);
	if (t->src_mode) {
		load_uri(t, uri);
		return (0);
	}

	if (uri == NULL ||
	    (r = webkit_web_view_get_main_resource(t->wv)) == NULL) {
		show_oops(t, "no page source");
		return (0);
	}
	a = g_malloc(sizeof *a);
	a->wv = g_object_ref(t->wv);
	a->uri = g_strdup(uri);
	webkit_web_resource_get_data(r, NULL, toggle_src_cb, a);

	return (0);
}

void
focus_webview(struct tab *t)
{
	if (t == NULL)
		return;

	/* only grab focus if we are visible */
	if (gtk_notebook_get_current_page(notebook) == t->tab_id)
		gtk_widget_grab_focus(GTK_WIDGET(t->wv));
}

int
focus(struct tab *t, struct karg *args)
{
	if (t == NULL || args == NULL)
		return (1);

	if (show_url == 0)
		return (0);

	if (args->i == XT_FOCUS_URI)
		gtk_widget_grab_focus(GTK_WIDGET(t->uri_entry));
	else if (args->i == XT_FOCUS_SEARCH)
		gtk_widget_grab_focus(GTK_WIDGET(t->search_entry));

	return (0);
}

void
free_connection_certs(gnutls_x509_crt_t *certs, size_t cert_count)
{
	int			i;

	for (i = 0; i < cert_count; i++)
		gnutls_x509_crt_deinit(certs[i]);
	gnutls_free(certs);
}

#if GTK_CHECK_VERSION(3, 0, 0)
void
statusbar_modify_attr(struct tab *t, const char *css_name)
{
	gtk_widget_set_name(t->sbe.ebox, css_name);
}
#else
void
statusbar_modify_attr(struct tab *t, const char *text, const char *base)
{
	GdkColor                c_text, c_base;

	gdk_color_parse(text, &c_text);
	gdk_color_parse(base, &c_base);

	gtk_widget_modify_bg(t->sbe.ebox, GTK_STATE_NORMAL, &c_base);
	gtk_widget_modify_base(t->sbe.uri, GTK_STATE_NORMAL, &c_base);
	gtk_widget_modify_text(t->sbe.uri, GTK_STATE_NORMAL, &c_text);
}
#endif

void
save_certs(struct tab *t, gnutls_x509_crt_t *certs,
    size_t cert_count, const char *domain, const char *dir)
{
	size_t			cert_buf_sz;
	char			file[PATH_MAX];
	char			*cert_buf = NULL;
	int			rv;
	int			i;
	FILE			*f;

	if (t == NULL || certs == NULL || cert_count <= 0 || domain == NULL)
		return;

	snprintf(file, sizeof file, "%s" PS "%s", dir, domain);
	if ((f = fopen(file, "w")) == NULL) {
		show_oops(t, "Can't create cert file %s %s",
		    file, strerror(errno));
		return;
	}

	for (i = 0; i < cert_count; i++) {
		/*
		 * Because we support old crap and can't use 
		 * gnutls_x509_crt_export2(), we intentionally use an empty
		 * buffer and then make a second call with the known size
		 * needed.
		 */
		cert_buf_sz = 0;
		gnutls_x509_crt_export(certs[i], GNUTLS_X509_FMT_PEM,
		    NULL, &cert_buf_sz);
		if (cert_buf_sz == 0) {
			show_oops(t, "no certs found");
			goto done;
		}
		cert_buf = gnutls_malloc(cert_buf_sz * sizeof(char));
		if (cert_buf == NULL) {
			show_oops(t, "gnutls_x509_crt_export failed");
			goto done;
		}
		rv = gnutls_x509_crt_export(certs[i],
		    GNUTLS_X509_FMT_PEM, cert_buf, &cert_buf_sz);
		if (rv != 0) {
			show_oops(t, "gnutls_x509_crt_export failure: %s",
			    gnutls_strerror(rv));
			goto done;
		}
		cert_buf[cert_buf_sz] = '\0';
		if (fwrite(cert_buf, cert_buf_sz, 1, f) != 1) {
			show_oops(t, "Can't write certs: %s", strerror(errno));
			goto done;
		}
		gnutls_free(cert_buf);
		cert_buf = NULL;
	}

done:
	if (cert_buf)
		gnutls_free(cert_buf);
	fclose(f);
}

enum cert_trust {
	CERT_LOCAL,
	CERT_TRUSTED,
	CERT_UNTRUSTED,
	CERT_BAD
};

gnutls_x509_crt_t *
get_local_cert_chain(const char *uri, size_t *ncerts, const char **error_str,
    const char *dir)
{
	struct xt_uri			*su;
	unsigned char		cert_buf[64 * 1024] = {0};
	gnutls_datum_t		data;
	unsigned int		max_certs = XT_MAX_CERTS;
	int			bytes_read;
	char			file[PATH_MAX];
	FILE			*f;
	gnutls_x509_crt_t	*certs;

	if ((su = xt_uri_new(uri)) == NULL) {
		*error_str = "Invalid URI";
		return (NULL);
	}

	snprintf(file, sizeof file, "%s" PS "%s", dir, su->host);
	xt_uri_free(su);
	if ((f = fopen(file, "r")) == NULL) {
		*error_str = "Could not read local cert";
		return (NULL);
	}

	bytes_read = fread(cert_buf, sizeof *cert_buf, sizeof cert_buf, f);
	if (bytes_read == 0) {
		*error_str = "Could not read local cert";
		return (NULL);
	}

	certs = gnutls_malloc(sizeof(*certs) * max_certs);
	if (certs == NULL) {
		*error_str = "Error allocating memory";
		return (NULL);
	}
	data.data = cert_buf;
	data.size = bytes_read;
	if (gnutls_x509_crt_list_import(certs, &max_certs, &data,
	    GNUTLS_X509_FMT_PEM, 0) < 0) {
		gnutls_free(certs);
		*error_str = "Error reading local cert chain";
		return (NULL);
	}

	*ncerts = max_certs;
	return (certs);
}

/*
 * This uses the pem-encoded cert chain saved in t->pem instead of
 * grabbing the remote cert.  We save it beforehand and read it here
 * so as to not open a side channel that ignores proxy settings.
 */
gnutls_x509_crt_t *
get_chain_for_pem(char *pem, size_t *ncerts, const char **error_str)
{
	gnutls_datum_t		data;
	unsigned int		max_certs = XT_MAX_CERTS;
	gnutls_x509_crt_t	*certs;

	if (pem == NULL) {
		*error_str = "Error reading remote cert chain";
		return (NULL);
	}

	certs = gnutls_malloc(sizeof(*certs) * max_certs);
	if (certs == NULL) {
		*error_str = "Error allocating memory";
		return (NULL);
	}
	data.data = (unsigned char *)pem;
	data.size = strlen(pem);
	if (gnutls_x509_crt_list_import(certs, &max_certs, &data,
	    GNUTLS_X509_FMT_PEM, 0) < 0) {
		gnutls_free(certs);
		*error_str = "Error reading remote cert chain";
		return (NULL);
	}

	*ncerts = max_certs;
	return (certs);
}


int
cert_cmd(struct tab *t, struct karg *args)
{
	const gchar		*uri, *error_str = NULL;
	size_t			cert_count;
	gnutls_x509_crt_t	*certs;
	struct xt_uri			*su;
	char			*host;
#if !GTK_CHECK_VERSION(3, 0, 0)
	GdkColor		color;
#endif

	if (t == NULL)
		return (1);

	if (args->s != NULL) {
		uri = args->s;
	} else if ((uri = get_uri(t)) == NULL) {
		show_oops(t, "Invalid URI");
		return (1);
	}
	if ((su = xt_uri_new(uri)) == NULL) {
		show_oops(t, "Invalid URI");
		return (1);
	}

	/*
	 * if we're only showing the local certs, don't open a socket and get
	 * the remote certs
	 */
	if (args->i & XT_SHOW && args->i & XT_CACHE) {
		certs = get_local_cert_chain(uri, &cert_count, &error_str,
		    certs_cache_dir);
		if (error_str == NULL) {
			g_free(t->about_cert_host);
			t->about_cert_host = g_strdup(su->host);
			show_certs(t, certs, cert_count, "Certificate Chain");
			free_connection_certs(certs, cert_count);
		} else {
			show_oops(t, "%s", error_str);
			xt_uri_free(su);
			return (1);
		}
		xt_uri_free(su);
		return (0);
	}

	certs = get_chain_for_pem(t->pem, &cert_count, &error_str);
	if (error_str)
		goto done;

	if (args->i & XT_SHOW) {
		g_free(t->about_cert_host);
		t->about_cert_host = g_strdup(su->host);
		show_certs(t, certs, cert_count, "Certificate Chain");
	} else if (args->i & XT_SAVE) {
		host = t->about_cert_host ? t->about_cert_host : su->host;
		save_certs(t, certs, cert_count, host, certs_dir);
#if GTK_CHECK_VERSION(3, 0, 0)
		gtk_widget_set_name(t->uri_entry, XT_CSS_BLUE);
		statusbar_modify_attr(t, XT_CSS_BLUE);
#else
		gdk_color_parse(XT_COLOR_BLUE, &color);
		gtk_widget_modify_base(t->uri_entry, GTK_STATE_NORMAL, &color);
		statusbar_modify_attr(t, XT_COLOR_BLACK, XT_COLOR_BLUE);
#endif
	} else if (args->i & XT_CACHE)
		save_certs(t, certs, cert_count, su->host, certs_cache_dir);

	free_connection_certs(certs, cert_count);

done:
	xt_uri_free(su);

	if (error_str && strlen(error_str)) {
		show_oops(t, "%s", error_str);
		return (1);
	}
	return (0);
}

/*
 * Checks whether the remote cert is identical to the local saved
 * cert.  Returns CERT_LOCAL if unchanged, CERT_UNTRUSTED if local
 * cert does not exist, and CERT_BAD if different.
 *
 * Saves entire cert chain in pem encoding to chain for it to be
 * cached later, if needed.
 */
enum cert_trust
check_local_certs(const char *file, GTlsCertificate *cert, char **chain)
{
	char			*r_cert_buf;
	size_t			len;
	FILE			*f;
	GTlsCertificate		*tmpcert = NULL;
	GTlsCertificate		*issuer = NULL;
	char			*pem = NULL;
	char			*tmp = NULL;
	enum cert_trust		rv = CERT_LOCAL;
	int			i;

	if ((f = fopen(file, "r")) == NULL) {
		/* no local cert to check */
		rv = CERT_UNTRUSTED;
	}

	for (i = 0;;) {
		if (i == 0) {
			g_object_get(G_OBJECT(cert), "certificate-pem", &pem,
			    NULL);
			g_object_get(G_OBJECT(cert), "issuer", &issuer, NULL);
		} else {
			if (issuer == NULL)
				break;
			g_object_get(G_OBJECT(tmpcert), "issuer", &issuer,
			    NULL);
			if (issuer == NULL)
				break;

			g_object_get(G_OBJECT(tmpcert), "certificate-pem", &pem,
			    NULL);
		}
		i++;

		if (tmpcert != NULL)
			g_object_unref(G_OBJECT(tmpcert));
		tmpcert = issuer;
		if (f) {
			len = strlen(pem);
			r_cert_buf = g_malloc(len);
			if (fread(r_cert_buf, len, 1, f) != 1 ||
			    bcmp(r_cert_buf, pem, len))
				rv = CERT_BAD;
			g_free(r_cert_buf);
		}
		tmp = g_strdup_printf("%s%s", *chain, pem);
		g_free(pem);
		g_free(*chain);
		*chain = tmp;
	}

	if (issuer != NULL)
		g_object_unref(G_OBJECT(issuer));
	if (f != NULL)
		fclose(f);
	return (rv);
}

int
check_cert_changes(struct tab *t, GTlsCertificate *cert, const char *file, const char *uri)
{
	struct xt_uri			*soupuri = NULL;
	struct karg		args = {0};
	struct wl_entry		*w = NULL;
	char			*chain = NULL;
	int			ret = 0;

	chain = g_strdup("");
	switch(check_local_certs(file, cert, &chain)) {
	case CERT_LOCAL:
		/* The cached certificate is identical */
		break;
	case CERT_TRUSTED:	/* FALLTHROUGH */
	case CERT_UNTRUSTED:
		/* cache new certificate */
		args.i = XT_CACHE;
		cert_cmd(t, &args);
		break;
	case CERT_BAD:
		if ((soupuri = xt_uri_new(uri)) == NULL ||
		    soupuri->host == NULL)
			break;
		if ((w = wl_find(soupuri->host, &svil)) != NULL)
			break;
		set_xtp_meaning(t, XT_XTP_TAB_MEANING_SV);
		args.s = g_strdup((char *)uri);
		xtp_page_sv(t, &args);
		ret = 1;
		break;
	}

	if (soupuri)
		xt_uri_free(soupuri);
	if (chain)
		g_free(chain);
	return (ret);
}

int
toplevel_cmd(struct tab *t, struct karg *args)
{
	js_toggle_cb(t->js_toggle, t);

	return (0);
}

int
can_go_back_for_real(struct tab *t)
{
	if (t == NULL)
		return (FALSE);
	if (t->item != NULL)
		return (TRUE);

	return (webkit_web_view_can_go_back(t->wv));
}

int
can_go_forward_for_real(struct tab *t)
{
	if (t == NULL)
		return (FALSE);

	return (webkit_web_view_can_go_forward(t->wv));
}

void
go_back_for_real(struct tab *t)
{
	if (t != NULL)
		webkit_web_view_go_back(t->wv);
}

void
go_forward_for_real(struct tab *t)
{
	if (t != NULL)
		webkit_web_view_go_forward(t->wv);
}

/* the user wants to load the page again */
void
reload_page(struct tab *t)
{
	t->load_next = XT_LO_USER;
	webkit_web_view_reload(t->wv);
	user_load_set(t, webkit_web_view_get_uri(t->wv));
}

int
navaction(struct tab *t, struct karg *args)
{
	WebKitBackForwardListItem	*item = NULL;
	const gchar			*uri;

	DNPRINTF(XT_D_NAV, "navaction: tab %d opcode %d\n",
	    t->tab_id, args->i);

	hide_oops(t);

	/* an about page is not in the list; make it again */
	if (args->i == XT_NAV_RELOAD &&
	    t->xtp_meaning != XT_XTP_TAB_MEANING_NORMAL &&
	    (uri = get_uri(t)) != NULL) {
		load_uri(t, uri);
		return (XT_CB_PASSTHROUGH);
	}

	switch (args->i) {
	case XT_NAV_BACK:
	case XT_NAV_FORWARD:
		if (t->item) {
			if (args->i == XT_NAV_BACK)
				item = webkit_back_forward_list_get_current_item(
				    t->bfl);
			else
				item = webkit_back_forward_list_get_forward_item(
				    t->bfl);
			if (item == NULL)
				return (XT_CB_PASSTHROUGH);
			set_normal_tab_meaning(t);
			focus_webview(t);
			webkit_web_view_go_to_back_forward_list_item(t->wv, item);
			g_object_unref(t->item);
			t->item = NULL;
			return (XT_CB_PASSTHROUGH);
		}
		if (args->i == XT_NAV_BACK ? !can_go_back_for_real(t) :
		    !can_go_forward_for_real(t))
			break;
		set_normal_tab_meaning(t);
		focus_webview(t);
		marks_clear(t);
		if (args->i == XT_NAV_BACK)
			go_back_for_real(t);
		else
			go_forward_for_real(t);
		break;
	case XT_NAV_RELOAD:
		reload_page(t);
		break;
	case XT_NAV_STOP:
		webkit_web_view_stop_loading(t->wv);
		break;
	}
	return (XT_CB_PASSTHROUGH);
}

int
move(struct tab *t, struct karg *args)
{
	GtkAdjustment		*adjust;
	double			pi, si, pos, ps, upper, lower, max;
	double			percent;

	switch (args->i) {
	case XT_MOVE_DOWN:
	case XT_MOVE_UP:
	case XT_MOVE_BOTTOM:
	case XT_MOVE_TOP:
	case XT_MOVE_PAGEDOWN:
	case XT_MOVE_PAGEUP:
	case XT_MOVE_HALFDOWN:
	case XT_MOVE_HALFUP:
	case XT_MOVE_PERCENT:
	case XT_MOVE_CENTER:
		adjust = t->adjust_v;
		break;
	default:
		adjust = t->adjust_h;
		break;
	}

	pos = gtk_adjustment_get_value(adjust);
	ps = gtk_adjustment_get_page_size(adjust);
	upper = gtk_adjustment_get_upper(adjust);
	lower = gtk_adjustment_get_lower(adjust);
	si = gtk_adjustment_get_step_increment(adjust);
	pi = gtk_adjustment_get_page_increment(adjust);
	max = upper - ps;

	DNPRINTF(XT_D_MOVE, "move: opcode %d %s pos %f ps %f upper %f lower %f "
	    "max %f si %f pi %f\n",
	    args->i, adjust == t->adjust_h ? "horizontal" : "vertical",
	    pos, ps, upper, lower, max, si, pi);

	switch (args->i) {
	case XT_MOVE_DOWN:
	case XT_MOVE_RIGHT:
		pos += si;
		gtk_adjustment_set_value(adjust, MIN(pos, max));
		break;
	case XT_MOVE_UP:
	case XT_MOVE_LEFT:
		pos -= si;
		gtk_adjustment_set_value(adjust, MAX(pos, lower));
		break;
	case XT_MOVE_BOTTOM:
	case XT_MOVE_FARRIGHT:
		t->mark[marktoindex('\'')] = gtk_adjustment_get_value(t->adjust_v);
		gtk_adjustment_set_value(adjust, max);
		break;
	case XT_MOVE_TOP:
	case XT_MOVE_FARLEFT:
		t->mark[marktoindex('\'')] = gtk_adjustment_get_value(t->adjust_v);
		gtk_adjustment_set_value(adjust, lower);
		break;
	case XT_MOVE_PAGEDOWN:
		pos += pi;
		gtk_adjustment_set_value(adjust, MIN(pos, max));
		break;
	case XT_MOVE_PAGEUP:
		pos -= pi;
		gtk_adjustment_set_value(adjust, MAX(pos, lower));
		break;
	case XT_MOVE_HALFDOWN:
		pos += pi / 2;
		gtk_adjustment_set_value(adjust, MIN(pos, max));
		break;
	case XT_MOVE_HALFUP:
		pos -= pi / 2;
		gtk_adjustment_set_value(adjust, MAX(pos, lower));
		break;
	case XT_MOVE_CENTER:
		t->mark[marktoindex('\'')] = gtk_adjustment_get_value(t->adjust_v);
		args->s = g_strdup("50.0");
		/* FALLTHROUGH */
	case XT_MOVE_PERCENT:
		t->mark[marktoindex('\'')] = gtk_adjustment_get_value(t->adjust_v);
		percent = atoi(args->s) / 100.0;
		pos = max * percent;
		if (pos < 0.0 || pos > max)
			break;
		gtk_adjustment_set_value(adjust, pos);
		break;
	default:
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_MOVE, "move: new pos %f %f\n", pos, MIN(pos, max));

	return (XT_CB_HANDLED);
}

void
url_set_visibility(void)
{
	struct tab		*t;

	TAILQ_FOREACH(t, &tabs, entry)
		if (show_url == 0) {
			gtk_widget_hide(t->toolbar);
			focus_webview(t);
		} else
			gtk_widget_show(t->toolbar);
}

void
notebook_tab_set_visibility(void)
{
	if (show_tabs == 0) {
		gtk_widget_hide(tab_bar);
		gtk_notebook_set_show_tabs(notebook, FALSE);
	} else {
		if (tab_style == XT_TABS_NORMAL) {
			gtk_widget_hide(tab_bar);
			gtk_notebook_set_show_tabs(notebook, TRUE);
		} else if (tab_style == XT_TABS_COMPACT) {
			gtk_widget_show(tab_bar);
			gtk_notebook_set_show_tabs(notebook, FALSE);
		}
	}
}

void
statusbar_set_visibility(void)
{
	struct tab		*t;

	TAILQ_FOREACH(t, &tabs, entry){
		if (show_statusbar == 0)
			gtk_widget_hide(t->statusbar);
		else
			gtk_widget_show(t->statusbar);

		focus_webview(t);
	}
}

void
url_set(struct tab *t, int enable_url_entry)
{
	GdkPixbuf	*pixbuf;
	int		progress;

	show_url = enable_url_entry;

	if (enable_url_entry) {
		gtk_entry_set_icon_from_icon_name(GTK_ENTRY(t->sbe.uri),
		    GTK_ENTRY_ICON_PRIMARY, NULL);
		gtk_entry_set_progress_fraction(GTK_ENTRY(t->sbe.uri), 0);
	} else {
		pixbuf = gtk_entry_get_icon_pixbuf(GTK_ENTRY(t->uri_entry),
		    GTK_ENTRY_ICON_PRIMARY);
		progress =
		    gtk_entry_get_progress_fraction(GTK_ENTRY(t->uri_entry));
		gtk_entry_set_icon_from_pixbuf(GTK_ENTRY(t->sbe.uri),
		    GTK_ENTRY_ICON_PRIMARY, pixbuf);
		gtk_entry_set_progress_fraction(GTK_ENTRY(t->sbe.uri),
		    progress);
	}
}

int
fullscreen(struct tab *t, struct karg *args)
{
	DNPRINTF(XT_D_TAB, "%s: %p %d\n", __func__, t, args->i);

	if (t == NULL)
		return (XT_CB_PASSTHROUGH);

	if (show_url == 0) {
		url_set(t, 1);
		show_tabs = 1;
	} else {
		url_set(t, 0);
		show_tabs = 0;
	}

	url_set_visibility();
	notebook_tab_set_visibility();

	return (XT_CB_HANDLED);
}

int
statustoggle(struct tab *t, struct karg *args)
{
	DNPRINTF(XT_D_TAB, "%s: %p %d\n", __func__, t, args->i);

	if (show_statusbar == 1) {
		show_statusbar = 0;
		statusbar_set_visibility();
	} else if (show_statusbar == 0) {
		show_statusbar = 1;
		statusbar_set_visibility();
	}
	return (XT_CB_HANDLED);
}

int
urlaction(struct tab *t, struct karg *args)
{
	int			rv = XT_CB_HANDLED;

	DNPRINTF(XT_D_TAB, "%s: %p %d\n", __func__, t, args->i);

	if (t == NULL)
		return (XT_CB_PASSTHROUGH);

	switch (args->i) {
	case XT_URL_SHOW:
		if (show_url == 0) {
			url_set(t, 1);
			url_set_visibility();
		}
		break;
	case XT_URL_HIDE:
		if (show_url == 1) {
			url_set(t, 0);
			url_set_visibility();
		}
		break;
	}
	return (rv);
}

int
tabaction(struct tab *t, struct karg *args)
{
	int			rv = XT_CB_HANDLED;
	char			*url = args->s;
	struct undo		*u;
	struct tab		*tt, *tv;

	DNPRINTF(XT_D_TAB, "tabaction: %p %d\n", t, args->i);

	if (t == NULL)
		return (XT_CB_PASSTHROUGH);

	switch (args->i) {
	case XT_TAB_NEW:
		if (strlen(url) > 0)
			create_new_tab(url, NULL, 1, args->precount);
		else
			create_new_tab(NULL, NULL, 1, args->precount);
		break;
	case XT_TAB_DELETE:
		if (args->precount < 0)
			delete_tab(t);
		else
			TAILQ_FOREACH(tt, &tabs, entry)
				if (tt->tab_id == args->precount - 1) {
					delete_tab(tt);
					break;
				}
		break;
	case XT_TAB_DELQUIT:
		if (gtk_notebook_get_n_pages(notebook) > 1)
			delete_tab(t);
		else
			quit(t, args);
		break;
	case XT_TAB_ONLY:
		TAILQ_FOREACH_SAFE(tt, &tabs, entry, tv)
			if (t != tt)
				delete_tab(tt);
		break;
	case XT_TAB_OPEN:
		if (strlen(url) > 0)
			;
		else {
			rv = XT_CB_PASSTHROUGH;
			goto done;
		}
		load_uri(t, url);
		break;
	case XT_TAB_SHOW:
		if (show_tabs == 0) {
			show_tabs = 1;
			notebook_tab_set_visibility();
		}
		break;
	case XT_TAB_HIDE:
		if (show_tabs == 1) {
			show_tabs = 0;
			notebook_tab_set_visibility();
		}
		break;
	case XT_TAB_NEXTSTYLE:
		if (tab_style == XT_TABS_NORMAL) {
			tab_style = XT_TABS_COMPACT;
			recolor_compact_tabs();
		}
		else
			tab_style = XT_TABS_NORMAL;
		notebook_tab_set_visibility();
		break;
	case XT_TAB_UNDO_CLOSE:
		if (undo_count == 0) {
			DNPRINTF(XT_D_TAB, "%s: no tabs to undo close",
			    __func__);
			goto done;
		} else {
			undo_count--;
			u = TAILQ_FIRST(&undos);
			user_load_drop(create_new_tab(u->uri, u, 1, -1));

			TAILQ_REMOVE(&undos, u, entry);
			g_free(u->uri);
			/* create_new_tab() frees u->state */
			g_free(u);
		}
		break;
	case XT_TAB_LOAD_IMAGES:

		if (!auto_load_images) {

			/* Enable auto-load images (this will load all
			 * previously unloaded images). */
			g_object_set(G_OBJECT(t->settings),
			    "auto-load-images", TRUE, (char *)NULL);
			webkit_web_view_set_settings(t->wv, t->settings);

			reload_page(t);

			/* Webkit triggers an event when we change the setting,
			 * so we can't disable the auto-loading at once.
			 *
			 * Unfortunately, webkit does not tell us when it's done.
			 * Instead, we wait until the next request, and then
			 * disable autoloading again.
			 */
			t->load_images = TRUE;
		}
		break;
	default:
		rv = XT_CB_PASSTHROUGH;
		goto done;
	}

done:
	if (args->s) {
		g_free(args->s);
		args->s = NULL;
	}

	return (rv);
}

int
resizetab(struct tab *t, struct karg *args)
{
	if (t == NULL || args == NULL) {
		show_oops(NULL, "resizetab invalid parameters");
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_TAB, "resizetab: tab %d %d\n",
	    t->tab_id, args->i);

	setzoom_webkit(t, args->i);

	return (XT_CB_HANDLED);
}

int
movetab(struct tab *t, struct karg *args)
{
	int			n, dest;

	if (t == NULL || args == NULL) {
		show_oops(NULL, "movetab invalid parameters");
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_TAB, "movetab: tab %d opcode %d\n",
	    t->tab_id, args->i);

	if (args->i >= XT_TAB_INVALID)
		return (XT_CB_PASSTHROUGH);

	if (TAILQ_EMPTY(&tabs))
		return (XT_CB_PASSTHROUGH);

	n = gtk_notebook_get_n_pages(notebook);
	dest = gtk_notebook_get_current_page(notebook);

	switch (args->i) {
	case XT_TAB_NEXT:
		if (args->precount < 0)
			dest = dest == n - 1 ? 0 : dest + 1;
		else
			dest = args->precount - 1;

		break;
	case XT_TAB_PREV:
		if (args->precount < 0)
			dest -= 1;
		else
			dest -= args->precount % n;

		if (dest < 0)
			dest += n;

		break;
	case XT_TAB_FIRST:
		dest = 0;
		break;
	case XT_TAB_LAST:
		dest = n - 1;
		break;
	default:
		return (XT_CB_PASSTHROUGH);
	}

	if (dest < 0 || dest >= n)
		return (XT_CB_PASSTHROUGH);
	if (t->tab_id == dest) {
		DNPRINTF(XT_D_TAB, "movetab: do nothing\n");
		return (XT_CB_HANDLED);
	}

	set_current_tab(dest);

	return (XT_CB_HANDLED);
}

int cmd_prefix = 0;

struct prompt_sub {
	const char		*s;
	const char		*(*f)(struct tab *);
} subs[] = {
	{ "<uri>",	get_uri },
};

int
command(struct tab *t, struct karg *args)
{
	struct karg		a = {0};
	int			i, cmd_setup = 0;
	char			*s = NULL, *sp = NULL, *sl = NULL;
	gchar			**sv;

	if (t == NULL || args == NULL) {
		show_oops(NULL, "command invalid parameters");
		return (XT_CB_PASSTHROUGH);
	}

	switch (args->i) {
	case '/':
		s = "/";
		break;
	case '?':
		s = "?";
		break;
	case ':':
		if (cmd_prefix == 0) {
			if (args->s != NULL && strlen(args->s) != 0) {
				sp = g_strdup_printf(":%s", args->s);
				s = sp;
			} else
				s = ":";
		} else {
			sp = g_strdup_printf(":%d", cmd_prefix);
			s = sp;
			cmd_prefix = 0;
		}
		sl = g_strdup(s);
		if (sp) {
			g_free(sp);
			sp = NULL;
		}
		s = sl;
		for (i = 0; i < LENGTH(subs); ++i) {
			sv = g_strsplit(sl, subs[i].s, -1);
			if (sl)
				g_free(sl);
			sl = g_strjoinv(subs[i].f(t), sv);
			g_strfreev(sv);
			s = sl;
		}
		break;
	case '.':
		t->mode = XT_MODE_HINT;
		a.i = 0;
		s = ".";
		/*
		 * js code will auto fire() if a single link is visible,
		 * causing the focus-out-event cb function to be called. Setup
		 * the cmd _before_ triggering hinting code so the cmd can get
		 * killed by the cb in this case.
		 */
		show_cmd(t, s);
		cmd_setup = 1;
		hint(t, &a);
		break;
	case ',':
		t->mode = XT_MODE_HINT;
		a.i = XT_HINT_NEWTAB;
		s = ",";
		show_cmd(t, s);
		cmd_setup = 1;
		hint(t, &a);
		break;
	default:
		show_oops(t, "command: invalid opcode %d", args->i);
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_CMD, "%s: tab %d type %s\n", __func__, t->tab_id, s);

	if (!cmd_setup)
		show_cmd(t, s);

	if (sp)
		g_free(sp);
	if (sl)
		g_free(sl);

	return (XT_CB_HANDLED);
}

void
find_text(struct tab *t, const char *s, gboolean forward)
{
	webkit_find_controller_search(
	    webkit_web_view_get_find_controller(t->wv), s,
	    WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE |
	    WEBKIT_FIND_OPTIONS_WRAP_AROUND |
	    (forward ? 0 : WEBKIT_FIND_OPTIONS_BACKWARDS), G_MAXUINT);
}

void
found_text_cb(WebKitFindController *fc, guint count, struct tab *t)
{
	gtk_widget_set_name(t->cmd, XT_CSS_NORMAL);
}

void
find_failed_cb(WebKitFindController *fc, struct tab *t)
{
	/* not found, mark red */
	gtk_widget_set_name(t->cmd, XT_CSS_RED);
}

int
search(struct tab *t, struct karg *args)
{
	gboolean		d;
	WebKitFindController	*fc;

	if (t == NULL || args == NULL) {
		show_oops(NULL, "search invalid parameters");
		return (1);
	}

	switch (args->i) {
	case  XT_SEARCH_NEXT:
		d = t->search_forward;
		break;
	case  XT_SEARCH_PREV:
		d = !t->search_forward;
		break;
	default:
		return (XT_CB_PASSTHROUGH);
	}

	if (t->search_text == NULL) {
		if (global_search == NULL)
			return (XT_CB_PASSTHROUGH);
		d = t->search_forward = TRUE;
		t->search_text = g_strdup(global_search);
	}

	DNPRINTF(XT_D_CMD, "search: tab %d opc %d forw %d text %s\n",
	    t->tab_id, args->i, t->search_forward, t->search_text);

	fc = webkit_web_view_get_find_controller(t->wv);
	if (g_strcmp0(webkit_find_controller_get_search_text(fc),
	    t->search_text))
		find_text(t, t->search_text, d);
	else if (d)
		webkit_find_controller_search_next(fc);
	else
		webkit_find_controller_search_previous(fc);

	return (XT_CB_HANDLED);
}

int
session_save(struct tab *t, char *filename)
{
	struct karg		a;
	int			rv = 1;
	struct session		*s;

	if (strlen(filename) == 0)
		goto done;

	if (filename[0] == '.' || filename[0] == '/')
		goto done;

	a.s = filename;
	if (save_tabs(t, &a))
		goto done;
	strlcpy(named_session, filename, sizeof named_session);

	/* add the new session to the list of sessions */
	s = g_malloc(sizeof(struct session));
	s->name = g_strdup(filename);
	TAILQ_INSERT_TAIL(&sessions, s, entry);

	rv = 0;
done:
	return (rv);
}

int
session_open(struct tab *t, char *filename)
{
	struct karg		a;
	int			rv = 1;

	if (strlen(filename) == 0)
		goto done;

	if (filename[0] == '.' || filename[0] == '/')
		goto done;

	a.s = filename;
	a.i = XT_SES_CLOSETABS;
	if (open_tabs(t, &a))
		goto done;

	strlcpy(named_session, filename, sizeof named_session);

	rv = 0;
done:
	return (rv);
}

int
session_delete(struct tab *t, char *filename)
{
	char			file[PATH_MAX];
	int			rv = 1;
	struct session		*s;

	if (strlen(filename) == 0)
		goto done;

	if (filename[0] == '.' || filename[0] == '/')
		goto done;

	snprintf(file, sizeof file, "%s" PS "%s", sessions_dir, filename);
	if (unlink(file))
		goto done;

	if (!strcmp(filename, named_session))
		strlcpy(named_session, XT_SAVED_TABS_FILE,
		    sizeof named_session);

	/* remove session from sessions list */
	TAILQ_FOREACH(s, &sessions, entry) {
		if (!strcmp(s->name, filename))
			break;
	}
	if (s == NULL)
		goto done;
	TAILQ_REMOVE(&sessions, s, entry);
	g_free((gpointer) s->name);
	g_free(s);

	rv = 0;
done:
	return (rv);
}

int
session_cmd(struct tab *t, struct karg *args)
{
	char			*filename = args->s;

	if (t == NULL)
		return (1);

	if (args->i & XT_SHOW)
		show_oops(t, "Current session: %s", named_session[0] == '\0' ?
		    XT_SAVED_TABS_FILE : named_session);
	else if (args->i & XT_SAVE) {
		if (session_save(t, filename)) {
			show_oops(t, "Can't save session: %s",
			    filename ? filename : "INVALID");
			goto done;
		}
	} else if (args->i & XT_OPEN) {
		if (session_open(t, filename)) {
			show_oops(t, "Can't open session: %s",
			    filename ? filename : "INVALID");
			goto done;
		}
	} else if (args->i & XT_DELETE) {
		if (session_delete(t, filename)) {
			show_oops(t, "Can't delete session: %s",
			    filename ? filename : "INVALID");
			goto done;
		}
	}
done:
	return (XT_CB_PASSTHROUGH);
}

int
script_cmd(struct tab *t, struct karg *args)
{
	struct stat		sb;
	FILE			*f = NULL;
	char			*buf = NULL, path[PATH_MAX];

	if (t == NULL)
		goto done;

	expand_tilde(path, sizeof path, args->s);
	if ((f = fopen(path, "r")) == NULL) {
		show_oops(t, "Can't open script file: %s", args->s);
		goto done;
	}

	if (fstat(fileno(f), &sb) == -1) {
		show_oops(t, "Can't stat script file: %s", args->s);
		goto done;
	}

	buf = g_malloc0(sb.st_size + 1);
	if (fread(buf, 1, sb.st_size, f) != sb.st_size) {
		show_oops(t, "Can't read script file: %s", args->s);
		goto done;
	}

	DNPRINTF(XT_D_JS, "%s: about to run script\n", __func__);
	run_page_js(t, buf);

done:
	if (f)
		fclose(f);
	if (buf)
		g_free(buf);

	return (XT_CB_PASSTHROUGH);
}

static void
print_failed_cb(WebKitPrintOperation *op, GError *err, gpointer data)
{
	show_oops(NULL, "can't print: %s", err->message);
}

/*
 * Make a hardcopy of the page
 */
int
print_page(struct tab *t, struct karg *args)
{
	WebKitPrintOperation		*op;
	GtkPageSetup			*ps;

	DNPRINTF(XT_D_PRINTING, "%s:", __func__);

	ps = gtk_page_setup_new();
	op = webkit_print_operation_new(t->wv);

	/* the default margins are too small, so we will bump them */
	gtk_page_setup_set_left_margin(ps, XT_PRINT_EXTRA_MARGIN +
	    gtk_page_setup_get_left_margin(ps, GTK_UNIT_MM), GTK_UNIT_MM);
	gtk_page_setup_set_right_margin(ps, XT_PRINT_EXTRA_MARGIN +
	    gtk_page_setup_get_right_margin(ps, GTK_UNIT_MM), GTK_UNIT_MM);
	gtk_page_setup_set_top_margin(ps, XT_PRINT_EXTRA_MARGIN +
	    gtk_page_setup_get_top_margin(ps, GTK_UNIT_MM), GTK_UNIT_MM);
	gtk_page_setup_set_bottom_margin(ps, XT_PRINT_EXTRA_MARGIN +
	    gtk_page_setup_get_bottom_margin(ps, GTK_UNIT_MM), GTK_UNIT_MM);

	webkit_print_operation_set_page_setup(op, ps);
	g_signal_connect(op, "failed", G_CALLBACK(print_failed_cb), NULL);
	webkit_print_operation_run_dialog(op, GTK_WINDOW(main_window));

	g_object_unref(G_OBJECT(ps));
	g_object_unref(G_OBJECT(op));
	return (0);
}

int
go_home(struct tab *t, struct karg *args)
{
	load_uri(t, home);
	return (0);
}

int
set_encoding(struct tab *t, struct karg *args)
{
	const gchar	*e;

	if (args->s && strlen(g_strstrip(args->s)) == 0) {
		e = webkit_web_view_get_custom_charset(t->wv);
		show_oops(t, "encoding: %s", e ? e : encoding);
	} else
		webkit_web_view_set_custom_charset(t->wv, args->s);

	return (0);
}

int
restart(struct tab *t, struct karg *args)
{
	struct karg		a;

	a.s = XT_RESTART_TABS_FILE;
	save_tabs(t, &a);
	if (save_global_history)
		save_global_history_to_disk(t);
	execvp(start_argv[0], start_argv);
	/* NOTREACHED */

	return (0);
}

char		*http_proxy_save; /* not a setting, used to toggle */

int
proxy_cmd(struct tab *t, struct karg *args)
{
	struct tab		*tt;

	DNPRINTF(XT_D_CMD, "%s: tab %d\n", __func__, t->tab_id);

	if (t == NULL)
		return (1);

	/* setup */
	if (http_proxy) {
		TAILQ_FOREACH(tt, &tabs, entry)
			gtk_widget_show(t->proxy_toggle);
		if (http_proxy_save)
			g_free(http_proxy_save);
		http_proxy_save = g_strdup(http_proxy);
	}

	if (args->i & XT_PRXY_SHOW) {
		if (http_proxy)
			show_oops(t, "http_proxy = %s", http_proxy);
		else
			show_oops(t, "proxy is currently disabled");
	} else if (args->i & XT_PRXY_TOGGLE) {
		if (http_proxy_save == NULL && http_proxy == NULL) {
			show_oops(t, "can't toggle proxy");
			goto done;
		}
		TAILQ_FOREACH(tt, &tabs, entry)
			gtk_widget_show(t->proxy_toggle);
		if (http_proxy) {
			if (setup_proxy(NULL) == 0)
				button_set_file(t->proxy_toggle,
				    "tordisabled.ico");
			show_oops(t, "http proxy disabled");
		} else {
			if (setup_proxy(http_proxy_save) == 0 && http_proxy) {
				button_set_file(t->proxy_toggle,
				    "torenabled.ico");
				show_oops(t, "http_proxy = %s", http_proxy);
			} else
				show_oops(t, "invalid proxy: %s", http_proxy_save);
		}
	}
done:
	return (XT_CB_PASSTHROUGH);
}

/*
 * If you can read this functionthen you are a sick and twisted individual.
 * I hope we never meet, it'll be violent.
 */
gboolean
eval_cb(const GMatchInfo *info, GString *res, gpointer data)
{
	gchar			*match, *num;
	gint			start = -1, end = -1, i;
	struct karg		*args = data;

	/*
	 * match contains the string UP TO the match.
	 *
	 * res is what is returned, note that whatever remains in the sent in
	 * string is appended on the way out.
	 *
	 * for example /123/456/789/moo came in
	 * match contains /123/456/789/
	 * we assign that to res and replace /789/ with the replacement text
	 * then g_regex_replace_eval on the way out has /123/456/replacement/moo
	 *
	 */
	match = g_match_info_fetch(info, 0);
	if (match == NULL)
		goto done;

	if (g_match_info_fetch_pos(info, 1, &start, &end) == FALSE)
		goto freeit;

	g_string_assign(res, match);

	i = atoi(&match[start + 1]);
	if (args->i == XT_URL_PLUS)
		i++;
	else
		i--;

	/* preserve whitespace when likely */
	num = g_strdup_printf("%0*d",  end - start - 2, i);
	g_string_overwrite_len(res, start + 1, num, end - start - 2);
	g_free(num);

freeit:
	g_free(match);
done:
	return (FALSE); /* doesn't matter */
}

int
urlmod_cmd(struct tab *t, struct karg *args)
{
	const gchar		*uri;
	GRegex			*reg;
	gchar			*res;

	if (t == NULL)
		goto done;
	if ((uri = gtk_entry_get_text(GTK_ENTRY(t->uri_entry))) == NULL)
		goto done;
	if (strlen(uri) == 0)
		goto done;

	reg = g_regex_new(".*(/[0-9]+/)", 0, 0, NULL);
	if (reg == NULL)
		goto done;
	res = g_regex_replace_eval(reg, uri, -1, 0, 0, eval_cb, args, NULL);
	if (res == NULL)
		goto free_reg;

	if (!strcmp(res, uri))
		goto free_res;

	gtk_entry_set_text(GTK_ENTRY(t->uri_entry), res);
	activate_uri_entry_cb(t->uri_entry, t);

free_res:
	g_free(res);
free_reg:
	g_regex_unref(reg);
done:
	return (XT_CB_PASSTHROUGH);
}

struct cmd {
	char		*cmd;
	int		level;
	int		(*func)(struct tab *, struct karg *);
	int		arg;
	int		type;
} cmds[] = {
	{ "command_mode",	0,	command_mode,		XT_MODE_COMMAND,	0 },
	{ "insert_mode",	0,	command_mode,		XT_MODE_INSERT,		0 },
	{ "command",		0,	command,		':',			0 },
	{ "search",		0,	command,		'/',			0 },
	{ "searchb",		0,	command,		'?',			0 },
	{ "hinting",		0,	command,		'.',			0 },
	{ "hinting_newtab",	0,	command,		',',			0 },
	{ "togglesrc",		0,	toggle_src,		0,			0 },
	{ "editsrc",		0,	edit_src,		0,			0 },
	{ "editelement",	0,	edit_element,		0,			0 },
	{ "passthrough",	0,	passthrough,		0,			0 },
	{ "modentry",		0,	modentry,		0,			0 },
	{ "modurl",		0,	modurl,			0,			0 },
	{ "modsearchentry",	0,	modsearchentry,		0,			0 },

	/* yanking and pasting */
	{ "yankuri",		0,	yank_uri,		0,			0 },
	{ "pasteuricur",	0,	paste_uri,		XT_PASTE_CURRENT_TAB,	0 },
	{ "pasteurinew",	0,	paste_uri,		XT_PASTE_NEW_TAB,	0 },

	/* search */
	{ "searchnext",		0,	search,			XT_SEARCH_NEXT,		0 },
	{ "searchprevious",	0,	search,			XT_SEARCH_PREV,		0 },

	/* focus */
	{ "focusaddress",	0,	focus,			XT_FOCUS_URI,		0 },
	{ "focussearch",	0,	focus,			XT_FOCUS_SEARCH,	0 },

	/* hinting */
	{ "hinting",		0,	hint,			0,			0 },
	{ "hinting_newtab",	0,	hint,			XT_HINT_NEWTAB,		0 },

	/* custom stylesheet */
	{ "userstyle",		0,	userstyle_cmd,		XT_STYLE_CURRENT_TAB,	XT_USERARG },
	{ "userstyle_global",	0,	userstyle_cmd,		XT_STYLE_GLOBAL,	XT_USERARG },

	/* navigation */
	{ "goback",		0,	navaction,		XT_NAV_BACK,		0 },
	{ "goforward",		0,	navaction,		XT_NAV_FORWARD,		0 },
	{ "reload",		0,	navaction,		XT_NAV_RELOAD,		0 },
	{ "stop",		0,	navaction,		XT_NAV_STOP,		0 },

	/* vertical movement */
	{ "scrolldown",		0,	move,			XT_MOVE_DOWN,		0 },
	{ "scrollup",		0,	move,			XT_MOVE_UP,		0 },
	{ "scrollbottom",	0,	move,			XT_MOVE_BOTTOM,		0 },
	{ "scrolltop",		0,	move,			XT_MOVE_TOP,		0 },
	{ "1",			0,	move,			XT_MOVE_TOP,		0 },
	{ "scrollhalfdown",	0,	move,			XT_MOVE_HALFDOWN,	0 },
	{ "scrollhalfup",	0,	move,			XT_MOVE_HALFUP,		0 },
	{ "scrollpagedown",	0,	move,			XT_MOVE_PAGEDOWN,	0 },
	{ "scrollpageup",	0,	move,			XT_MOVE_PAGEUP,		0 },
	/* horizontal movement */
	{ "scrollright",	0,	move,			XT_MOVE_RIGHT,		0 },
	{ "scrollleft",		0,	move,			XT_MOVE_LEFT,		0 },
	{ "scrollfarright",	0,	move,			XT_MOVE_FARRIGHT,	0 },
	{ "scrollfarleft",	0,	move,			XT_MOVE_FARLEFT,	0 },

	{ "favorites",		0,	xtp_page_fl,		XT_SHOW,		0 },
	{ "fav",		0,	xtp_page_fl,		XT_SHOW,		0 },
	{ "favedit",		0,	xtp_page_fl,		XT_SHOW|XT_DELETE,	0 },
	{ "favadd",		0,	add_favorite,		0,			XT_USERARG },

	{ "qall",		0,	quit,			0,			0 },
	{ "quitall",		0,	quit,			0,			0 },
	{ "w",			0,	save_tabs,		0,			0 },
	{ "wq",			0,	save_tabs_and_quit,	0,			0 },
	{ "help",		0,	help,			0,			0 },
	{ "about",		0,	xtp_page_ab,		0,			0 },
	{ "stats",		0,	stats,			0,			0 },
	{ "version",		0,	xtp_page_ab,		0,			0 },

	/* js command */
	{ "js",			0,	js_cmd,			XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "hosts",		1,	xtp_page_jh,		0,						0 },
	{ "show",		2,	js_host_show_wl,	0,						0 },
	{ "save",		1,	js_cmd,			XT_SAVE | XT_WL_FQDN,				0 },
	{ "domain",		2,	js_cmd,			XT_SAVE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	js_cmd,			XT_SAVE | XT_WL_FQDN,				0 },
	{ "show",		1,	js_cmd,			XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "all",		2,	js_cmd,			XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "persistent",		2,	js_cmd,			XT_SHOW | XT_WL_PERSISTENT,			0 },
	{ "session",		2,	js_cmd,			XT_SHOW | XT_WL_SESSION,			0 },
	{ "toggle",		1,	js_cmd,			XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "domain",		2,	js_cmd,			XT_WL_TOGGLE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	js_cmd,			XT_WL_TOGGLE | XT_WL_FQDN,			0 },

	/* cookie command */
	{ "cookie",		0,	cookie_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "save",		1,	cookie_cmd,		XT_SAVE | XT_WL_FQDN,				0 },
	{ "domain",		2,	cookie_cmd,		XT_SAVE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	cookie_cmd,		XT_SAVE | XT_WL_FQDN,				0 },
	{ "show",		1,	cookie_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "all",		2,	cookie_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "persistent",		2,	cookie_cmd,		XT_SHOW | XT_WL_PERSISTENT,			0 },
	{ "session",		2,	cookie_cmd,		XT_SHOW | XT_WL_SESSION,			0 },
	{ "toggle",		1,	cookie_cmd,		XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "domain",		2,	cookie_cmd,		XT_WL_TOGGLE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	cookie_cmd,		XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "purge",		1,	cookie_cmd,		XT_DELETE,					0 },

	/* plugin command */
	{ "plugin",		0,	pl_cmd,			XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "save",		1,	pl_cmd,			XT_SAVE | XT_WL_FQDN,				0 },
	{ "domain",		2,	pl_cmd,			XT_SAVE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	pl_cmd,			XT_SAVE | XT_WL_FQDN,				0 },
	{ "show",		1,	pl_cmd,			XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "all",		2,	pl_cmd,			XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "persistent",		2,	pl_cmd,			XT_SHOW | XT_WL_PERSISTENT,			0 },
	{ "session",		2,	pl_cmd,			XT_SHOW | XT_WL_SESSION,			0 },
	{ "toggle",		1,	pl_cmd,			XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "domain",		2,	pl_cmd,			XT_WL_TOGGLE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	pl_cmd,			XT_WL_TOGGLE | XT_WL_FQDN,			0 },

	/* https command */
	{ "https",		0,	https_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "save",		1,	https_cmd,		XT_SAVE | XT_WL_FQDN,				0 },
	{ "domain",		2,	https_cmd,		XT_SAVE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	https_cmd,		XT_SAVE | XT_WL_FQDN,				0 },
	{ "show",		1,	https_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "all",		2,	https_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "persistent",		2,	https_cmd,		XT_SHOW | XT_WL_PERSISTENT,			0 },
	{ "session",		2,	https_cmd,		XT_SHOW | XT_WL_SESSION,			0 },
	{ "toggle",		1,	https_cmd,		XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "domain",		2,	https_cmd,		XT_WL_TOGGLE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	https_cmd,		XT_WL_TOGGLE | XT_WL_FQDN,			0 },

	/* adblock command */
	{ "adblock",		0,	adblock_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "save",		1,	adblock_cmd,		XT_SAVE | XT_WL_FQDN,				0 },
	{ "domain",		2,	adblock_cmd,		XT_SAVE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	adblock_cmd,		XT_SAVE | XT_WL_FQDN,				0 },
	{ "show",		1,	adblock_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "all",		2,	adblock_cmd,		XT_SHOW | XT_WL_PERSISTENT | XT_WL_SESSION,	0 },
	{ "persistent",		2,	adblock_cmd,		XT_SHOW | XT_WL_PERSISTENT,			0 },
	{ "session",		2,	adblock_cmd,		XT_SHOW | XT_WL_SESSION,			0 },
	{ "toggle",		1,	adblock_cmd,		XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "domain",		2,	adblock_cmd,		XT_WL_TOGGLE | XT_WL_TOPLEVEL,			0 },
	{ "fqdn",		2,	adblock_cmd,		XT_WL_TOGGLE | XT_WL_FQDN,			0 },
	{ "update",		1,	adblock_cmd,		XT_CACHE,					0 },

	/* toplevel (domain) command */
	{ "toplevel",		0,	toplevel_cmd,		XT_WL_TOGGLE | XT_WL_TOPLEVEL | XT_WL_RELOAD,	0 },
	{ "toggle",		1,	toplevel_cmd,		XT_WL_TOGGLE | XT_WL_TOPLEVEL | XT_WL_RELOAD,	0 },

	/* cookie jar */
	{ "cookiejar",		0,	xtp_page_cl,		0,			0 },

	/* cert command */
	{ "cert",		0,	cert_cmd,		XT_SHOW,		0 },
	{ "save",		1,	cert_cmd,		XT_SAVE,		0 },
	{ "show",		1,	cert_cmd,		XT_SHOW,		0 },

	{ "ca",			0,	ca_cmd,			0,			0 },
	{ "downloadmgr",	0,	xtp_page_dl,		0,			0 },
	{ "dl",			0,	xtp_page_dl,		0,			0 },
	{ "h",			0,	xtp_page_hl,		0,			0 },
	{ "history",		0,	xtp_page_hl,		0,			0 },
	{ "home",		0,	go_home,		0,			0 },
	{ "restart",		0,	restart,		0,			0 },
	{ "urlhide",		0,	urlaction,		XT_URL_HIDE,		0 },
	{ "urlshow",		0,	urlaction,		XT_URL_SHOW,		0 },
	{ "statustoggle",	0,	statustoggle,		0,			0 },
	{ "run_script",		0,	run_page_script,	0,			XT_USERARG },

	{ "print",		0,	print_page,		0,			0 },

	/* tabs */
	{ "focusin",		0,	resizetab,		XT_ZOOM_IN,		0 },
	{ "focusout",		0,	resizetab,		XT_ZOOM_OUT,		0 },
	{ "focusreset",		0,	resizetab,		XT_ZOOM_NORMAL,		0 },
	{ "q",			0,	tabaction,		XT_TAB_DELQUIT,		0 },
	{ "quit",		0,	tabaction,		XT_TAB_DELQUIT,		0 },
	{ "open",		0,	tabaction,		XT_TAB_OPEN,		XT_URLARG },
	{ "tabclose",		0,	tabaction,		XT_TAB_DELETE,		XT_PREFIX | XT_INTARG},
	{ "tabedit",		0,	tabaction,		XT_TAB_NEW,		XT_PREFIX | XT_URLARG },
	{ "tabfirst",		0,	movetab,		XT_TAB_FIRST,		0 },
	{ "tabhide",		0,	tabaction,		XT_TAB_HIDE,		0 },
	{ "tablast",		0,	movetab,		XT_TAB_LAST,		0 },
	{ "tabnew",		0,	tabaction,		XT_TAB_NEW,		XT_PREFIX | XT_URLARG },
	{ "tabnext",		0,	movetab,		XT_TAB_NEXT,		XT_PREFIX | XT_INTARG},
	{ "tabnextstyle",	0,	tabaction,		XT_TAB_NEXTSTYLE,	0 },
	{ "tabonly",		0,	tabaction,		XT_TAB_ONLY,		0 },
	{ "tabprevious",	0,	movetab,		XT_TAB_PREV,		XT_PREFIX | XT_INTARG},
	{ "tabrewind",		0,	movetab,		XT_TAB_FIRST,		0 },
	{ "tabshow",		0,	tabaction,		XT_TAB_SHOW,		0 },
	{ "tabs",		0,	buffers,		0,			0 },
	{ "tabundoclose",	0,	tabaction,		XT_TAB_UNDO_CLOSE,	0 },
	{ "buffers",		0,	buffers,		0,			0 },
	{ "ls",			0,	buffers,		0,			0 },
	{ "encoding",		0,	set_encoding,		0,			XT_USERARG },
	{ "loadimages",		0,	tabaction,		XT_TAB_LOAD_IMAGES,	0 },

	/* settings */
	{ "set",		0,	set,			0,			XT_SETARG },
	{ "runtime",		0,	xtp_page_rt,		0,			0 },

	{ "fullscreen",		0,	fullscreen,		0,			0 },
	{ "f",			0,	fullscreen,		0,			0 },

	/* sessions */
	{ "session",		0,	session_cmd,		XT_SHOW,		0 },
	{ "delete",		1,	session_cmd,		XT_DELETE,		XT_SESSARG },
	{ "open",		1,	session_cmd,		XT_OPEN,		XT_SESSARG },
	{ "save",		1,	session_cmd,		XT_SAVE,		XT_USERARG },
	{ "show",		1,	session_cmd,		XT_SHOW,		0 },

	/* external javascript */
	{ "script",		0,	script_cmd,		XT_EJS_SHOW,		XT_USERARG },

	/* inspector */
	{ "inspector",		0,	inspector_cmd,		XT_INS_SHOW,		0 },
	{ "show",		1,	inspector_cmd,		XT_INS_SHOW,		0 },
	{ "hide",		1,	inspector_cmd,		XT_INS_HIDE,		0 },

	/* proxy */
	{ "proxy",		0,	proxy_cmd,		XT_PRXY_SHOW,		0 },
	{ "show",		1,	proxy_cmd,		XT_PRXY_SHOW,		0 },
	{ "toggle",		1,	proxy_cmd,		XT_PRXY_TOGGLE,		0 },

	/* url mod */
	{ "urlmod",		0,	urlmod_cmd,		XT_URL,			0 },
	{ "plus",		1,	urlmod_cmd,		XT_URL_PLUS,		0 },
	{ "min",		1,	urlmod_cmd,		XT_URL_MIN,		0 },
};

struct {
	int			index;
	int			len;
	gchar			*list[256];
} cmd_status = {-1, 0};

gboolean
wv_release_button_cb(GtkWidget *btn, GdkEventButton *e, struct tab *t)
{

	if (e->type == GDK_BUTTON_RELEASE && e->button == 1)
		btn_down = 0;

	return (FALSE);
}

gboolean
wv_button_cb(GtkWidget *btn, GdkEventButton *e, struct tab *t)
{
	struct karg		a;

	hide_oops(t);
	hide_buffers(t);

	/* mouse_target_cb() keeps track of what is under the pointer */
	if (t->mode == XT_MODE_PASSTHROUGH)
		;	/* only Escape ends this mode */
	else if (t->hit_context & WEBKIT_HIT_TEST_RESULT_CONTEXT_EDITABLE)
		t->mode = XT_MODE_INSERT;
	else
		t->mode = XT_MODE_COMMAND;

	if (e->type == GDK_BUTTON_PRESS && e->button == 1)
		btn_down = 1;
	else if (e->type == GDK_BUTTON_PRESS && e->button == 8 /* btn 4 */) {
		/* go backward */
		a.i = XT_NAV_BACK;
		navaction(t, &a);

		return (TRUE);
	} else if (e->type == GDK_BUTTON_PRESS && e->button == 9 /* btn 5 */) {
		/* go forward */
		a.i = XT_NAV_FORWARD;
		navaction(t, &a);

		return (TRUE);
	}

	return (FALSE);
}

void
tab_close_cb(GtkWidget *btn, struct tab *t)
{
	DNPRINTF(XT_D_TAB, "tab_close_cb: tab %d\n", t->tab_id);

	delete_tab(t);
}

/* an action of the user can start one external program */
gboolean
user_event_cb(GtkWidget *w, GdkEvent *e, struct tab *t)
{
	if (e->type == GDK_BUTTON_PRESS || e->type == GDK_KEY_PRESS ||
	    e->type == GDK_TOUCH_BEGIN)
		t->user_act = 1;

	return (FALSE);
}

static int
user_act_take(struct tab *t)
{
	int			act = plugin_controls() ? 0 : t->user_act;

	t->user_act = 0;
	return (act);
}

/* forget an address; returns the tab where the user asked for it */
static struct tab *
user_uri_drop(const char *uri)
{
	struct tab		*t, *rv = NULL;
	int			i;

	if (uri == NULL)
		return (NULL);
	TAILQ_FOREACH(t, &tabs, entry)
		for (i = 0; i < LENGTH(t->user_uri); i++)
			if (!g_strcmp0(t->user_uri[i], uri)) {
				g_free(t->user_uri[i]);
				t->user_uri[i] = NULL;
				rv = t;
			}
	return (rv);
}

/*
 * Remember an address that the user asked for.  WebKit tells about a download
 * only after it starts, and can name a different tab, so the address must
 * match.  A request of a page for the same address drops it.
 */
static void
user_uri_set(struct tab *t, int which, const char *uri)
{
	user_uri_drop(uri);
	g_free(t->user_uri[which]);
	t->user_uri[which] = g_strdup(uri);
}

int
parse_custom_uri(struct tab *t, const char *uri)
{
	struct custom_uri	*u;
	char			*sv[3];

	TAILQ_FOREACH(u, &cul, entry) {
		if (strncmp(uri, u->uri, strlen(u->uri)))
			continue;

		if (!user_act_take(t))
			return (0);
		sv[0] = u->cmd;
		sv[1] = (char *)uri;
		sv[2] = NULL;
		if (!spawn_program(sv, 0, NULL, NULL))
			show_oops(t, "%s: could not spawn process", __func__);
		return (1);
	}

	return (0);
}

void
activate_uri_entry_cb(GtkWidget* entry, struct tab *t)
{
	const gchar		*uri = gtk_entry_get_text(GTK_ENTRY(entry));

	DNPRINTF(XT_D_URL, "activate_uri_entry_cb: %s\n", uri);

	if (t == NULL) {
		show_oops(NULL, "activate_uri_entry_cb invalid parameters");
		return;
	}

	if (uri == NULL) {
		show_oops(t, "activate_uri_entry_cb no uri");
		return;
	}

	uri += strspn(uri, "\t ");

	t->user_act = 1;
	if (parse_custom_uri(t, uri))
		return;

	/* otherwise continue to load page normally */
	load_uri(t, (gchar *)uri);
	focus_webview(t);
}

void
activate_search_entry_cb(GtkWidget* entry, struct tab *t)
{
	const gchar		*search = gtk_entry_get_text(GTK_ENTRY(entry));
	char			*newuri = NULL;
	gchar			*enc_search;
	char			**sv;

	DNPRINTF(XT_D_URL, "activate_search_entry_cb: %s\n", search);

	if (t == NULL) {
		show_oops(NULL, "activate_search_entry_cb invalid parameters");
		return;
	}

	if (search_string == NULL || strlen(search_string) == 0) {
		show_oops(t, "no search_string");
		return;
	}

	set_normal_tab_meaning(t);

	enc_search = xt_uri_encode(search);
	sv = g_strsplit(search_string, "%s", 2);
	newuri = g_strjoinv(enc_search, sv);
	g_free(enc_search);
	g_strfreev(sv);

	marks_clear(t);
	load_uri(t, newuri);
	focus_webview(t);

	if (newuri)
		g_free(newuri);
}

/*
 * WebKit reads these settings for each new document, also for a frame of the
 * page that is on the screen.  So they must always belong to that page.  Only
 * change them for a new page when webkit is about to show it.
 */
void
apply_page_state(struct tab *t, const gchar *uri)
{
	int			js, storage;

	if (uri && g_str_has_prefix(uri, XT_XTP_STR))
		js = 0;		/* our own pages have no scripts */
	else if (enable_js_whitelist)
		js = wl_find_uri(uri, &js_wl) != NULL;
	else
		js = t->scripts;

	if (enable_cookie_whitelist)
		storage = wl_find_uri(uri, &c_wl) != NULL;
	else
		storage = enable_localstorage;

	DNPRINTF(XT_D_JS, "%s: js %d storage %d %s\n", __func__, js, storage,
	    uri ? uri : "(none)");

	/*
	 * enable-javascript-markup drops all scripts of the page at parse
	 * time.  Our own scripts for hints, focus and scroll still work.
	 */
	g_object_set(G_OBJECT(t->settings),
	    "enable-javascript-markup", js,
	    "enable-html5-local-storage", storage,
	    (char *)NULL);

	button_set_icon_name(t->js_toggle,
	    js ? "media-playback-start" : "media-playback-pause");
	adblock_apply(t, uri);
}

#if GTK_CHECK_VERSION(3, 0, 0)
/* A lot of this can be removed when gtk2 is dropped on the floor */
char *
get_css_name(const char *col_str)
{
	char			*name = NULL;

	if (!strcmp(col_str, XT_COLOR_WHITE))
		name = g_strdup(XT_CSS_NORMAL);
	else if (!strcmp(col_str, XT_COLOR_RED))
		name = g_strdup(XT_CSS_RED);
	else if (!strcmp(col_str, XT_COLOR_YELLOW))
		name = g_strdup(XT_CSS_YELLOW);
	else if (!strcmp(col_str, XT_COLOR_GREEN))
		name = g_strdup(XT_CSS_GREEN);
	else if (!strcmp(col_str, XT_COLOR_BLUE))
		name = g_strdup(XT_CSS_BLUE);
	return (name);
}
#endif

void
show_ca_status(struct tab *t, const char *uri)
{
	char			domain[8182], file[PATH_MAX];
	GTlsCertificate		*cert = NULL;
	GTlsCertificateFlags	flags = 0;
	gchar			*col_str = XT_COLOR_RED;
	char			*chain;
#if GTK_CHECK_VERSION(3, 0, 0)
	char			*name;
#else
	GdkColor		color;
	gchar			*text, *base;
#endif
	enum cert_trust		trust;
	struct xt_uri		*su;
	int			nocolor = 0;

	DNPRINTF(XT_D_URL, "show_ca_status: %d %s %s\n",
	    ssl_strict_certs, ssl_ca_file, uri);

	if (t == NULL)
		return;

	if (uri == NULL || g_str_has_prefix(uri, "http://") ||
	    !g_str_has_prefix(uri, "https://"))
		return;

	/* webkit keeps the certificate of the page that it loaded */
	if (!webkit_web_view_get_tls_info(t->wv, &cert, &flags) ||
	    cert == NULL) {
		DNPRINTF(XT_D_URL, "%s: no cert\n", uri);
		goto done;
	}

	/* ssl_ca_file decides the colour, not the trust store of the system */
	if (strlen(ssl_ca_file) ? !wk2_ca_check(cert, uri) : flags == 0)
		col_str = XT_COLOR_GREEN;
	else
		col_str = XT_COLOR_YELLOW;

	/* the saved certificates have the name of the host without a port */
	if ((su = xt_uri_new(uri)) == NULL || su->host == NULL) {
		xt_uri_free(su);
		goto done;
	}
	strlcpy(domain, su->host, sizeof domain);
	xt_uri_free(su);

	snprintf(file, sizeof file, "%s" PS "%s", certs_dir, domain);
	chain = g_strdup("");
	if ((trust = check_local_certs(file, cert, &chain)) == CERT_LOCAL)
		col_str = XT_COLOR_BLUE;
	else if (trust == CERT_BAD) {
		col_str = XT_COLOR_RED;
		show_oops(t, "the certificate is not the saved certificate");
	}
	if (t->pem)
		g_free(t->pem);
	t->pem = chain;

	snprintf(file, sizeof file, "%s" PS "%s", certs_cache_dir, domain);
	if (warn_cert_changes) {
		if (check_cert_changes(t, cert, file, uri))
			nocolor = 1;
	}

done:
	if (!strcmp(col_str, XT_COLOR_WHITE) || nocolor) {
#if GTK_CHECK_VERSION(3, 0, 0)
		gtk_widget_set_name(t->uri_entry, XT_CSS_NORMAL);
		statusbar_modify_attr(t, XT_CSS_NORMAL);
#else
		text = gdk_color_to_string(
		    &t->default_style->text[GTK_STATE_NORMAL]);
		base = gdk_color_to_string(
		    &t->default_style->base[GTK_STATE_NORMAL]);
		gtk_widget_modify_base(t->uri_entry, GTK_STATE_NORMAL,
		    &t->default_style->base[GTK_STATE_NORMAL]);
		statusbar_modify_attr(t, text, base);
		g_free(text);
		g_free(base);
#endif
	} else {
#if GTK_CHECK_VERSION(3, 0, 0)
		name = get_css_name(col_str);
		gtk_widget_set_name(t->uri_entry, name);
		statusbar_modify_attr(t, name);
		g_free(name);
#else
		gdk_color_parse(col_str, &color);
		gtk_widget_modify_base(t->uri_entry, GTK_STATE_NORMAL, &color);
		statusbar_modify_attr(t, XT_COLOR_BLACK, col_str);
#endif
	}
}

void
xt_icon_from_name(struct tab *t, gchar *name)
{
	gtk_image_set_from_icon_name(GTK_IMAGE(t->favicon), "text-html",
	    GTK_ICON_SIZE_MENU);
	if (!enable_favicon_entry)
		return;

	gtk_entry_set_icon_from_icon_name(GTK_ENTRY(t->uri_entry),
	    GTK_ENTRY_ICON_PRIMARY, "text-html");
	if (show_url == 0)
		gtk_entry_set_icon_from_icon_name(GTK_ENTRY(t->sbe.uri),
		    GTK_ENTRY_ICON_PRIMARY, "text-html");
	else
		gtk_entry_set_icon_from_icon_name(GTK_ENTRY(t->sbe.uri),
		    GTK_ENTRY_ICON_PRIMARY, NULL);
}

void
xt_icon_from_pixbuf(struct tab *t, GdkPixbuf *pb)
{
	GdkPixbuf		*pb_scaled;

	if (gdk_pixbuf_get_width(pb) > 16 || gdk_pixbuf_get_height(pb) > 16)
		pb_scaled = gdk_pixbuf_scale_simple(pb, 16, 16,
		    GDK_INTERP_BILINEAR);
	else
		pb_scaled = pb;

	if (enable_favicon_entry) {

		/* Classic tabs. */
		gtk_entry_set_icon_from_pixbuf(GTK_ENTRY(t->uri_entry),
		    GTK_ENTRY_ICON_PRIMARY, pb_scaled);

		/* Minimal tabs. */
		if (show_url == 0) {
			gtk_entry_set_icon_from_pixbuf(GTK_ENTRY(t->sbe.uri),
			    GTK_ENTRY_ICON_PRIMARY, pb_scaled);
		} else
			gtk_entry_set_icon_from_icon_name(GTK_ENTRY(t->sbe.uri),
			    GTK_ENTRY_ICON_PRIMARY, NULL);
	}

	gtk_image_set_from_pixbuf(GTK_IMAGE(t->favicon), pb_scaled);

	/* compact tabs */
	if (enable_favicon_tabs)
		gtk_image_set_from_pixbuf(GTK_IMAGE(t->tab_elems.favicon),
		    pb_scaled);

	if (pb_scaled != pb)
		g_object_unref(pb_scaled);
}

void
xt_icon_from_file(struct tab *t, char *uri)
{
	GdkPixbuf		*pb;
	char			*file;

	if (g_str_has_prefix(uri, "file://"))
		file = g_filename_from_uri(uri, NULL, NULL);
	else
		file = g_strdup(uri);

	if (file == NULL)
		return;

	pb = gdk_pixbuf_new_from_file(file, NULL);
	if (pb) {
		xt_icon_from_pixbuf(t, pb);
		g_object_unref(pb);
	} else
		xt_icon_from_name(t, "text-html");

	g_free(file);
}

void
abort_favicon_download(struct tab *t)
{
	xt_icon_from_name(t, "text-html");
}

void
notify_favicon_cb(WebKitWebView *wv, GParamSpec *pspec, struct tab *t)
{
	cairo_surface_t		*cs;
	GdkPixbuf		*pb = NULL;

	/* an about page has its own icon */
	if (t->xtp_meaning != XT_XTP_TAB_MEANING_NORMAL)
		return;

	if ((cs = webkit_web_view_get_favicon(wv)) != NULL)
		pb = gdk_pixbuf_get_from_surface(cs, 0, 0,
		    cairo_image_surface_get_width(cs),
		    cairo_image_surface_get_height(cs));
	if (pb) {
		xt_icon_from_pixbuf(t, pb);
		g_object_unref(pb);
	} else
		xt_icon_from_name(t, "text-html");
}

static void
load_done(struct tab *t)
{
	gtk_spinner_stop(GTK_SPINNER(t->spinner));
	gtk_widget_hide(t->spinner);
	gtk_widget_set_sensitive(GTK_WIDGET(t->stop), FALSE);

	/* webkit does not report a favicon that stays the same */
	notify_favicon_cb(t->wv, NULL, t);
}

static void
load_update_buttons(struct tab *t)
{
	gtk_widget_set_sensitive(GTK_WIDGET(t->backward),
	    can_go_back_for_real(t));
	gtk_widget_set_sensitive(GTK_WIDGET(t->forward),
	    can_go_forward_for_real(t));
}

gboolean
load_failed_cb(WebKitWebView *wv, WebKitLoadEvent ev, gchar *uri, GError *err,
    struct tab *t)
{
	const char		*why = err->message;
	char			*msg, *html;

	DNPRINTF(XT_D_URL, "%s: %s: %s\n", __func__, uri, why);

	/* the page is a media file and the player continues the load */
	if (g_error_matches(err, WEBKIT_PLUGIN_ERROR,
	    WEBKIT_PLUGIN_ERROR_WILL_HANDLE_LOAD))
		return (TRUE);

	if (adblock_failed(t, uri, err, &why))
		return (TRUE);

	/* the old page stays */
	t->load_used = 0;
	apply_page_state(t, t->page_uri);

	/* a download or a stopped load is not an error */
	if (g_error_matches(err, WEBKIT_NETWORK_ERROR,
	    WEBKIT_NETWORK_ERROR_CANCELLED) ||
	    g_error_matches(err, WEBKIT_POLICY_ERROR,
	    WEBKIT_POLICY_ERROR_FRAME_LOAD_INTERRUPTED_BY_POLICY_CHANGE)) {
		t->load_status = t->error_page ? XT_LOAD_FAILED :
		    XT_LOAD_FINISHED;
		t->load_skip = 1;
		load_done(t);
		return (TRUE);
	}

	t->load_status = XT_LOAD_FAILED;
	t->load_skip = 1;
	load_done(t);
	gtk_label_set_text(GTK_LABEL(t->label), get_title(t, FALSE));
	gtk_label_set_text(GTK_LABEL(t->tab_elems.label), get_title(t, FALSE));
	set_status(t, "%s", why);
	load_update_buttons(t);

	/* the error page of webkit is always white */
	msg = g_markup_escape_text(why, -1);
	html = g_strdup_printf("<html><head>" XT_SCHEME_STYLE "</head>"
	    "<body>%s</body></html>", msg);
	t->load_next = XT_LO_ERROR;
	webkit_web_view_load_alternate_html(wv, html, uri, NULL);
	g_free(html);
	g_free(msg);

	return (TRUE);
}

/* do not replace an address that the user types */
static void
uri_entry_set(struct tab *t, const gchar *uri)
{
	GtkEntry		*e = GTK_ENTRY(t->uri_entry);

	t->uri_late = gtk_widget_is_focus(t->uri_entry) &&
	    strcmp(gtk_entry_get_text(e), t->uri_shown ? t->uri_shown : "");
	g_free(t->uri_shown);
	t->uri_shown = g_strdup(uri);
	if (!t->uri_late)
		gtk_entry_set_text(e, uri);
}

/* there is no focus-out-event when the window does not have the focus */
static void
uri_entry_focus_cb(GtkWidget *w, GParamSpec *p, struct tab *t)
{
	if (t->uri_late && !gtk_widget_is_focus(w)) {
		t->uri_late = 0;
		gtk_entry_set_text(GTK_ENTRY(w), t->uri_shown);
	}
}

void
load_changed_cb(WebKitWebView *wview, WebKitLoadEvent ev, struct tab *t)
{
	const gchar		*uri = NULL;
	struct history		*h, find;
	struct karg		a;
	GtkWidget		*w;
	GTlsCertificate		*cert = NULL;
	GTlsCertificateFlags	flags = 0;
	GError			*gerr;
	char			*u;

	DNPRINTF(XT_D_URL, "load_changed_cb: %d  %s\n", ev,
	    get_uri(t) ? get_uri(t) : "NOTHING");

	switch (ev) {
	case WEBKIT_LOAD_STARTED:
		t->user_state = t->load_next == XT_LO_USER &&
		    t->user_state == XT_UL_ASKED &&
		    !g_strcmp0(t->user_load, webkit_web_view_get_uri(wview)) ?
		    XT_UL_STARTED : XT_UL_NONE;
		t->load_by = t->load_next;
		t->load_next = XT_LO_PAGE;
		t->load_status = t->load_by == XT_LO_ERROR ? XT_LOAD_FAILED :
		    XT_LOAD_PROVISIONAL;
		t->load_skip = 0;
		abort_favicon_download(t);
		if (strchr(normal_tab_elems, 'S'))
			gtk_widget_show(t->spinner);
		gtk_spinner_start(GTK_SPINNER(t->spinner));
		t->download_requested = 0;

		gtk_widget_set_sensitive(GTK_WIDGET(t->stop), TRUE);

		/* assume we are a new address */
		if (t->load_by != XT_LO_SOURCE) {
			gtk_widget_set_name(t->uri_entry, XT_CSS_NORMAL);
			statusbar_modify_attr(t, XT_CSS_NORMAL);
		}

		/*
		 * Take focus if we are visible, but not from a command.  A
		 * load that the user did not start also does not take it from
		 * the toolbar.
		 */
		w = gtk_window_get_focus(GTK_WINDOW(main_window));
		if (w != t->cmd && (!GTK_IS_ENTRY(w) || !t->focus_wv ||
		    t->load_by == XT_LO_USER || t->load_by == XT_LO_ABOUT ||
		    t->load_by == XT_LO_SOURCE))
			focus_webview(t);
		t->focus_wv = 1;

		marks_clear(t);
		break;

	case WEBKIT_LOAD_REDIRECTED:
		break;

	case WEBKIT_LOAD_COMMITTED:
		/* a page without a dark scheme expects a white canvas */
		wk2_set_canvas(t, 0);

		t->dom_input = 0;
		t->focus_frame[0] = '\0';
		t->load_used = 0;
		t->src_mode = t->load_by == XT_LO_SOURCE;
		t->error_page = t->load_by == XT_LO_ERROR;

		/* about:blank has the rights of the page that opened it */
		uri = webkit_web_view_get_uri(wview);
		if (t->error_page || (uri &&
		    !g_str_has_prefix(uri, XT_URI_ABOUT))) {
			g_free(t->page_uri);
			t->page_uri = t->error_page ? NULL : g_strdup(uri);
		}
		/* about:jshosts shows the hosts of the page before it */
		if (t->error_page || (uri &&
		    !g_str_has_prefix(uri, XT_URI_ABOUT) &&
		    !g_str_has_prefix(uri, XT_XTP_STR))) {
			g_ptr_array_set_size(t->js_seen, 0);
			g_free(t->js_page);
			t->js_page = g_strdup(t->page_uri);
		}
		apply_page_state(t, t->page_uri);

		/* keep the failed state when webkit shows the error page */
		if (t->error_page) {
			u = uri_hide_login(uri);
			uri_entry_set(t, u ? u : "");
			show_ca_status(t, u);
			g_free(u);
			break;
		}
		t->load_status = XT_LOAD_COMMITTED;

		/* this is not our about page, and none is on its way */
		if (uri && !g_str_has_prefix(uri, XT_XTP_STR) &&
		    t->load_next != XT_LO_ABOUT)
			set_normal_tab_meaning(t);

		uri = get_uri(t);
		if (uri == NULL)
			return;
		wk2_clear_hsts();
		if (ssl_strict_certs && g_str_has_prefix(uri, "https://") &&
		    webkit_web_view_get_tls_info(wview, &cert, &flags) &&
		    cert && wk2_ca_check(cert, uri)) {
			webkit_web_view_stop_loading(wview);
			gerr = g_error_new_literal(WEBKIT_NETWORK_ERROR,
			    WEBKIT_NETWORK_ERROR_FAILED,
			    "ssl_ca_file does not trust the certificate");
			u = g_strdup(webkit_web_view_get_uri(wview));
			load_failed_cb(wview, ev, u, gerr, t);
			g_free(u);
			g_error_free(gerr);
			break;
		}
		uri_entry_set(t, uri);

		if (t->status) {
			g_free(t->status);
			t->status = NULL;
		}
		set_status(t, "Loading: %s", (char *)uri);

		/* clear t->item, except if we're switching to an about: page */
		if (t->item && !g_str_has_prefix(uri, "xxxt://") &&
		    !g_str_has_prefix(uri, "about:")) {
			g_object_unref(t->item);
			t->item = NULL;
		}

		/* we know enough to autosave the session */
		if (session_autosave) {
			a.s = NULL;
			save_tabs(t, &a);
		}

		/* the source view keeps the colour of the page */
		if (t->load_by != XT_LO_SOURCE)
			show_ca_status(t, uri);
		break;

	case WEBKIT_LOAD_FINISHED:
		load_done(t);
		if (t->load_skip || t->load_status == XT_LOAD_FAILED) {
			/* the error page itself also finishes */
			t->load_skip = 0;
			break;
		}
		t->load_status = XT_LOAD_FINISHED;
		if ((uri = get_uri(t)) == NULL)
			return;

		if (color_visited_uris) {
			color_visited(t, color_visited_helper());

			/*
			 * This colors the links you middle-click (open in new
			 * tab) in the current tab.
			 */
			if (t->tab_id != gtk_notebook_get_current_page(notebook)
			    && get_current_tab() != NULL)
				color_visited(get_current_tab(),
				    color_visited_one(uri));
		}

		/* autorun some js if enabled */
		if (t->load_by != XT_LO_SOURCE)
			js_autorun(t);

		input_autofocus(t);

		if (t->load_by != XT_LO_SOURCE &&
		    (!strncmp(uri, "http://", strlen("http://")) ||
		    !strncmp(uri, "https://", strlen("https://")) ||
		    !strncmp(uri, "file://", strlen("file://")))) {
			find.uri = (gchar *)uri;
			h = RB_FIND(history_list, &hl, &find);
			if (!h)
				insert_history_item(uri,
				    get_title(t, FALSE), time(NULL));
			else
				h->time = time(NULL);
			history_changed();
		}

		if (statusbar_style == XT_STATUSBAR_URL)
			set_status(t, "%s", (char *)uri);
		else
			set_status(t, "%s", get_title(t, FALSE));
		adblock_note(t);
		break;
	}

	load_update_buttons(t);
}

void
notify_title_cb(WebKitWebView* wview, GParamSpec* pspec, struct tab *t)
{
	const gchar		*title = NULL, *win_title = NULL;

	title = get_title(t, FALSE);
	win_title = get_title(t, TRUE);
	if (title) {
		gtk_label_set_text(GTK_LABEL(t->label), title);
		gtk_label_set_text(GTK_LABEL(t->tab_elems.label), title);
	}

	/* a new load changes the address first, the title is still the old one */
	if (t->load_status == XT_LOAD_FINISHED && get_uri(t) &&
	    !webkit_web_view_is_loading(wview) && t->load_by != XT_LO_SOURCE)
		set_history_title(get_uri(t), title);

	if (win_title && t->tab_id == gtk_notebook_get_current_page(notebook))
		gtk_window_set_title(GTK_WINDOW(main_window), win_title);
}

char *
get_domain(const gchar *host)
{
	size_t		x;
	char		*p;

	/* handle silly domains like .co.uk */

	if ((x = strlen(host)) <= 6)
		return (g_strdup(host));

	if (host[x - 3] == '.' && host[x - 6] == '.') {
		x = x - 7;
		while (x > 0)
			if (host[x] != '.')
				x--;
			else
				return (g_strdup(&host[x + 1]));
	}

	/* find first . */
	p = g_strrstr(host, ".");
	if (p == NULL)
		return (g_strdup(""));
	p--;
	while (p > host)
		if (*p != '.')
			p--;
		else
			return (g_strdup(p + 1));

	return (g_strdup(host));
}

void
js_autorun(struct tab *t)
{
	struct xt_uri			*su = NULL;
	const gchar		*uri;
	size_t			got_default = 0, got_host = 0;
	struct stat		sb;
	char			deff[PATH_MAX], hostf[PATH_MAX];
	char			*js = NULL, *jsat, *domain = NULL;
	FILE			*deffile = NULL, *hostfile = NULL;

	if (enable_js_autorun == 0)
		return;

	uri = get_uri(t);
	if (uri &&
	    !(g_str_has_prefix(uri, "http://") ||
	    g_str_has_prefix(uri, "https://")))
		goto done;

	su = xt_uri_new(uri);
	if (su == NULL)
		goto done;
	if (!xt_uri_valid_for_http(su))
		goto done;

	DNPRINTF(XT_D_JS, "%s: host: %s domain: %s\n", __func__,
	    su->host, domain);
	domain = get_domain(su->host);

	snprintf(deff, sizeof deff, "%s" PS "default.js", js_dir);
	if ((deffile = fopen(deff, "r")) != NULL) {
		if (fstat(fileno(deffile), &sb) == -1) {
			show_oops(t, "can't stat default JS file");
			goto done;
		}
		got_default = sb.st_size;
	}

	/* try host first followed by domain */
	snprintf(hostf, sizeof hostf, "%s" PS "%s.js", js_dir, su->host);
	DNPRINTF(XT_D_JS, "trying file: %s\n", hostf);
	if ((hostfile = fopen(hostf, "r")) == NULL) {
		snprintf(hostf, sizeof hostf, "%s" PS "%s.js", js_dir, domain);
		DNPRINTF(XT_D_JS, "trying file: %s\n", hostf);
		if ((hostfile = fopen(hostf, "r")) == NULL)
			goto nofile;
	}
	DNPRINTF(XT_D_JS, "file: %s\n", hostf);
	if (fstat(fileno(hostfile), &sb) == -1) {
		show_oops(t, "can't stat %s JS file", hostf);
		goto done;
	}
	got_host = sb.st_size;

nofile:
	if (got_default + got_host == 0)
		goto done;

	js = g_malloc0(got_default + got_host + 1);
	jsat = js;

	if (got_default) {
		if (fread(js, got_default, 1, deffile) != 1) {
			show_oops(t, "default file read error");
			goto done;
		}
		jsat = js + got_default;
	}

	if (got_host) {
		if (fread(jsat, got_host, 1, hostfile) != 1) {
			show_oops(t, "host file read error");
			goto done;
		}
	}

	DNPRINTF(XT_D_JS, "%s: about to run script\n", __func__);
	run_page_js(t, js);

done:
	if (su)
		xt_uri_free(su);
	if (js)
		g_free(js);
	if (deffile)
		fclose(deffile);
	if (hostfile)
		fclose(hostfile);
	if (domain)
		g_free(domain);
}

void
webview_progress_changed_cb(WebKitWebView *wv, GParamSpec *pspec, struct tab *t)
{
	gdouble			progress;

	progress = webkit_web_view_get_estimated_load_progress(wv);
	gtk_entry_set_progress_fraction(GTK_ENTRY(t->sbe.uri),
	    progress > (1.0 - 0.0001) ? 0 : progress);
	gtk_entry_set_progress_fraction(GTK_ENTRY(t->uri_entry),
	    progress > (1.0 - 0.0001) ? 0 : progress);

	update_statusbar_position(NULL, NULL);
}

/*
 * Is this request the load of the user?  WebKit does not tell which frame asks,
 * so the address must match.  In a redirect, webkit first changes the address
 * of the view, but only for the main frame.
 */
static int
is_user_load(struct tab *t, const char *uri, int redirect)
{
	if (t->user_load == NULL)
		return (0);
	if (redirect) {
		if (t->user_state != XT_UL_STARTED ||
		    t->load_status != XT_LOAD_PROVISIONAL ||
		    g_strcmp0(webkit_web_view_get_uri(t->wv), uri))
			return (0);
		g_free(t->user_load);
		t->user_load = g_strdup(uri);
		return (1);
	}
	if (t->load_next != XT_LO_USER || g_strcmp0(t->user_load, uri)) {
		/* the page can replace a load that did not start */
		if (t->user_state == XT_UL_ASKED)
			t->user_state = XT_UL_NONE;
		return (0);
	}
	t->user_state = XT_UL_ASKED;
	return (1);
}

/* is this response for the load of the user?  TLS can replace http */
static int
is_user_response(struct tab *t, const char *uri)
{
	const char		*s = t->user_load;

	if (t->user_state != XT_UL_STARTED || s == NULL || uri == NULL)
		return (0);
	if (g_str_has_prefix(s, "http://") && g_str_has_prefix(uri, "https://"))
		return (!strcmp(s + strlen("http://"),
		    uri + strlen("https://")));
	return (!strcmp(s, uri));
}

/* schemes that a page can use but that a person can't type */
static int
is_page_scheme(const char *uri)
{
	return (g_str_has_prefix(uri, "data:") ||
	    g_str_has_prefix(uri, "blob:") ||
	    g_str_has_prefix(uri, "javascript:") ||
	    g_str_has_prefix(uri, "webkit:"));
}

/*
 * Does the user ask for this address?  This changes the state of the tab, so it
 * runs when webkit asks.  The answer can come after the next load starts.
 */
static int
navigation_user(struct tab *t, WebKitPolicyDecision *d)
{
	WebKitNavigationAction		*na;
	const char			*uri;
	int				gesture, redirect, again;

	na = webkit_navigation_policy_decision_get_navigation_action(
	    WEBKIT_NAVIGATION_POLICY_DECISION(d));
	uri = webkit_uri_request_get_uri(webkit_navigation_action_get_request(
	    na));

	/* a redirect belongs to the load that is in progress */
	gesture = webkit_navigation_action_is_user_gesture(na);
	redirect = webkit_navigation_action_is_redirect(na);
	/* navigation_policy() can repeat a load: is this the next request? */
	again = !redirect && t->click_load && !strcmp(t->click_load, uri);
	if (!redirect)
		g_clear_pointer(&t->click_load, g_free);
	if (!redirect && (t->load_next == XT_LO_PAGE ||
	    t->load_next == XT_LO_CLICK))
		t->load_next = gesture || again ? XT_LO_CLICK : XT_LO_PAGE;
	if (is_user_load(t, uri, redirect))
		gesture = 1;
	if (gesture)
		user_uri_set(t, XT_UU_LINK, uri);
	else
		user_uri_drop(uri);

	return (gesture);
}

/* user is the result of navigation_user() */
gboolean
navigation_policy(struct tab *t, WebKitPolicyDecision *d, int user)
{
	WebKitNavigationAction		*na;
	const char			*uri;
	guint				mods;

	na = webkit_navigation_policy_decision_get_navigation_action(
	    WEBKIT_NAVIGATION_POLICY_DECISION(d));
	uri = webkit_uri_request_get_uri(webkit_navigation_action_get_request(
	    na));
	DNPRINTF(XT_D_NAV, "%s: %s\n", __func__, uri);

	if (!auto_load_images && t->load_images) {
		/* Disable autoloading of images, now that we're done loading
		 * them. */
		g_object_set(G_OBJECT(t->settings),
		    "auto-load-images", FALSE, (char *)NULL);
		t->load_images = FALSE;
	}

	/* webkit does not ask again before it shows our own page */
	if (t->load_next == XT_LO_ABOUT && g_str_has_prefix(uri, XT_XTP_STR))
		apply_page_state(t, uri);

	/* If this is an xtp url, we don't load anything else. */
	if (parse_xtp_url(t, uri) || (user && parse_custom_uri(t, uri))) {
		/* a newer load of the user keeps its rights */
		if (t->load_next != XT_LO_ABOUT && (t->load_next != XT_LO_USER ||
		    !g_strcmp0(t->user_load, uri)))
			t->load_next = XT_LO_PAGE;
		webkit_policy_decision_ignore(d);
		return (TRUE);
	}

	/* our own about pages use the bare scheme as their address */
	if (valid_url_type(uri) && !is_page_scheme(uri)) {
		show_oops(t, "Stopping attempt to load an invalid URI (possible"
		    " bait and switch attack)");
		webkit_policy_decision_ignore(d);
		return (TRUE);
	}

	if (webkit_navigation_action_get_navigation_type(na) !=
	    WEBKIT_NAVIGATION_TYPE_LINK_CLICKED)
		goto done;

	mods = webkit_navigation_action_get_modifiers(na);
	if (webkit_navigation_action_get_mouse_button(na) == 2 ||
	    (webkit_navigation_action_get_mouse_button(na) == 1 &&
	    CLEAN(mods) == GDK_CONTROL_MASK)) {
		if (!local_uri_denied(t, uri))
			create_new_tab(uri, NULL, ctrl_click_focus, -1);
		webkit_policy_decision_ignore(d);
		return (TRUE); /* we made the decision */
	}
done:
	if (!adblock_request(t, na))
		return (FALSE);
	/* the same request again, as a new load */
	webkit_policy_decision_ignore(d);
	t->load_next = t->load_by;
	webkit_web_view_load_request(t->wv,
	    webkit_navigation_action_get_request(na));
	if (t->load_next == XT_LO_USER)
		user_load_set(t, webkit_web_view_get_uri(t->wv));
	else {
		g_free(t->click_load);
		t->click_load = g_strdup(uri);
	}
	return (TRUE);
}

static gboolean
response_policy(struct tab *t, WebKitPolicyDecision *d)
{
	WebKitResponsePolicyDecision	*rd = WEBKIT_RESPONSE_POLICY_DECISION(d);
	WebKitURIResponse		*r;
	SoupMessageHeaders		*h;
	struct mime_type		*m;
	const char			*mime, *uri, *asked, *cd = NULL;
	int				main_frame, status, user, first;

	r = webkit_response_policy_decision_get_response(rd);
	uri = webkit_uri_response_get_uri(r);
	mime = webkit_uri_response_get_mime_type(r);
	DNPRINTF(XT_D_DOWNLOAD, "%s: tab %d mime %s\n", __func__, t->tab_id,
	    mime);

	main_frame =
	    webkit_response_policy_decision_is_main_frame_main_resource(rd);

	/* there is no new document, so the old one stays */
	status = webkit_uri_response_get_status_code(r);
	if (status == SOUP_STATUS_NO_CONTENT ||
	    status == SOUP_STATUS_RESET_CONTENT) {
		webkit_policy_decision_ignore(d);
		return (TRUE);
	}

	asked = webkit_uri_request_get_uri(
	    webkit_response_policy_decision_get_request(rd));
	user = main_frame && (t->load_by == XT_LO_CLICK ||
	    is_user_response(t, asked));
	if (mime && run_mimehandler(t, (char *)mime, uri, user) == 0) {
		webkit_policy_decision_ignore(d);
		return (TRUE);
	}
	if (user)
		user_uri_set(t, XT_UU_LINK, asked);

	/* '@' also downloads a type that webkit can show, not our own pages */
	first = main_frame && mime && (m = find_mime_type((char *)mime)) &&
	    m->mt_download && t->load_by <= XT_LO_USER;

	if ((h = webkit_uri_response_get_http_headers(r)) != NULL)
		cd = soup_message_headers_get_one(h, "Content-Disposition");
	if (first ||
	    !webkit_response_policy_decision_is_mime_type_supported(rd) ||
	    (cd && !g_ascii_strncasecmp(cd + strspn(cd, " \t"), "attachment",
	    strlen("attachment")))) {
		webkit_policy_decision_download(d);
		return (TRUE);
	}

	if (main_frame) {
		t->load_used = 1;
		apply_page_state(t, uri);
	} else if (t->load_used) {
		/* a frame of the old page must not get the new rights */
		webkit_policy_decision_ignore(d);
		return (TRUE);
	} else
		adblock_apply(t, t->page_uri);
	webkit_policy_decision_use(d);

	return (TRUE);
}

gboolean
decide_policy_cb(WebKitWebView *wv, WebKitPolicyDecision *d,
    WebKitPolicyDecisionType type, struct tab *t)
{
	int			user;

	switch (type) {
	case WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION:
	case WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION:
		user = navigation_user(t, d);
		/* for a plugin that decides later */
		g_object_set_data(G_OBJECT(d), XT_PLUGIN_USER,
		    GINT_TO_POINTER(user));
		if (plugin && plugin->policy && plugin->policy(wv, d))
			return (TRUE);
		return (navigation_policy(t, d, user));
	case WEBKIT_POLICY_DECISION_TYPE_RESPONSE:
		return (response_policy(t, d));
	}
	return (FALSE);
}

GtkWidget *
webview_cwv_cb(WebKitWebView *wv, WebKitNavigationAction *na, struct tab *t)
{
	struct tab		*tt;
	const gchar		*uri;
	int			act;

	DNPRINTF(XT_D_NAV, "webview_cwv_cb: %s\n",
	    webkit_web_view_get_uri(wv));

	uri = webkit_uri_request_get_uri(
	    webkit_navigation_action_get_request(na));
	if (uri && local_uri_denied(t, uri))
		return (NULL);

	if (plugin && plugin->popup && !plugin->popup(wv, na))
		return (NULL);

	if (tabless) {
		/* open in current tab */
		if (uri && strlen(uri)) {
			if (webkit_navigation_action_is_user_gesture(na)) {
				act = user_act_take(t);
				load_uri(t, uri);
				t->user_act = act;
			} else
				load_uri_page(t, uri);
		}
		return (NULL);
	}

	if (enable_js_whitelist && enable_scripts == 0 &&
	    webkit_navigation_action_get_navigation_type(na) !=
	    WEBKIT_NAVIGATION_TYPE_LINK_CLICKED &&
	    wl_find_uri(t->page_uri, &js_wl) == NULL)
		return (NULL);

	/* webkit loads the address in the view that we return */
	related_wv = wv;
	tt = create_new_tab(NULL, NULL, 1, -1);
	related_wv = NULL;
	if (tt == NULL)
		return (NULL);
	if (webkit_navigation_action_is_user_gesture(na)) {
		/* webkit does not tell the new view about the click */
		tt->load_next = XT_LO_USER;
		user_load_set(tt, uri);
		tt->user_act = user_act_take(t);
	}

	return (GTK_WIDGET(tt->wv));
}

static gboolean
close_tab_idle(gpointer data)
{
	struct tab		*t;

	if ((t = wk2_find_tab(data)) != NULL)
		delete_tab(t);
	g_object_unref(data);

	return (G_SOURCE_REMOVE);
}

void
webview_closewv_cb(WebKitWebView *wv, struct tab *t)
{
	DNPRINTF(XT_D_NAV, "webview_close_cb: %d\n", t->tab_id);

	/* the view must live until the signal is done */
	g_idle_add(close_tab_idle, g_object_ref(wv));
}

void
web_process_cb(WebKitWebView *wv, WebKitWebProcessTerminationReason why,
    struct tab *t)
{
	t->dom_input = 0;
	load_done(t);
	show_oops(t, "the web process %s; reload the page",
	    why == WEBKIT_WEB_PROCESS_EXCEEDED_MEMORY_LIMIT ?
	    "used too much memory" : "crashed");
}

int
run_mimehandler(struct tab *t, char *mime_type, const char *uri, int user)
{
	struct mime_type	*m;
	char			*sv[3], *shown;
	GError			*gerr = NULL;

	m = find_mime_type(mime_type);
	if (m == NULL)
		return (1);
	if (m->mt_download)
		return (1);

	/* ignore donothing from example config */
	if (m->mt_action && !strcmp(m->mt_action, "donothing"))
		return (0);

	if (!user || !user_act_take(t)) {
		show_oops(t, "the page can't start %s without a user action",
		    m->mt_action);
		return (0);
	}

	shown = uri_hide_login(uri);
	sv[0] = m->mt_action;
	sv[1] = shown;
	sv[2] = NULL;
	if (!spawn_program(sv, 0, NULL, &gerr)) {
		show_oops(t, "%s: could not spawn process (%s)", __func__,
		    gerr ? gerr->message : "N/A");
		g_clear_error(&gerr);
	}
	g_free(shown);
	return (0);
}

char *
get_mime_type(const char *uri)
{
	GFileInfo		*fi;
	GFile			*gf;
	const gchar		*m;
	char			*mime_type = NULL;
	char			*file;

	if (uri == NULL) {
		show_oops(NULL, "%s: invalid parameters", __func__);
		return (NULL);
	}

	if (g_str_has_prefix(uri, "file://"))
		file = g_filename_from_uri(uri, NULL, NULL);
	else
		file = g_strdup(uri);

	if (file == NULL)
		return (NULL);

	gf = g_file_new_for_path(file);
	fi = g_file_query_info(gf, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE, 0,
	    NULL, NULL);
	if ((m = g_file_info_get_content_type(fi)) != NULL)
		mime_type = g_strdup(m);
	g_object_unref(fi);
	g_object_unref(gf);
	g_free(file);

	return (mime_type);
}

int
run_download_mimehandler(struct download *d)
{
	struct mime_type	*m = NULL;
	WebKitURIResponse	*r;
	char			*mime, *sv[3];

	/* the type of the server selected an entry with '@' */
	if ((r = webkit_download_get_response(d->download)) != NULL &&
	    (mime = (char *)webkit_uri_response_get_mime_type(r)) != NULL)
		m = find_mime_type(mime);
	if (m == NULL || !m->mt_download) {
		if ((mime = get_mime_type(d->path)) == NULL)
			return (1);
		m = find_mime_type(mime);
		g_free(mime);
	}
	if (m == NULL)
		return (1);

	if (m->mt_action && !strcmp(m->mt_action, "donothing"))
		return (0);

	if (!d->user) {
		show_oops(NULL, "a page can't start %s without a user action",
		    m->mt_action);
		return (0);
	}

	sv[0] = m->mt_action;
	sv[1] = d->path;
	sv[2] = NULL;
	if (!spawn_program(sv, 0, NULL, NULL)) {
		show_oops(NULL, "%s: could not spawn process: %s %s", __func__,
		    sv[0], sv[1]);
		return (1);
	}
	return (0);
}

static struct download *
download_find(WebKitDownload *wd)
{
	struct download		*d;

	RB_FOREACH(d, download_list, &downloads)
		if (d->download == wd)
			return (d);
	return (NULL);
}

void
download_free(struct download *d)
{
	RB_REMOVE(download_list, &downloads, d);
	g_object_unref(d->download);
	g_free(d->path);
	g_free(d->name);
	g_free(d);
}

void
download_finished_cb(WebKitDownload *wd, gpointer data)
{
	struct download		*d;
	char			*s;

	/* this also runs after an error or a cancel */
	if ((d = download_find(wd)) == NULL || d->status != XT_DLS_STARTED)
		return;
	d->status = XT_DLS_FINISHED;

	if (download_notifications) {
		s = g_path_get_basename(d->path);
		show_oops(NULL, "Download of '%s' finished", s);
		g_free(s);
	}
	run_download_mimehandler(d);
	update_download_tabs(NULL);
}

void
download_failed_cb(WebKitDownload *wd, GError *err, gpointer data)
{
	struct download		*d;

	if ((d = download_find(wd)) == NULL)
		return;
	if (g_error_matches(err, WEBKIT_DOWNLOAD_ERROR,
	    WEBKIT_DOWNLOAD_ERROR_CANCELLED_BY_USER))
		d->status = XT_DLS_CANCELLED;
	else {
		d->status = XT_DLS_ERROR;
		show_oops(NULL, "Download failed: %s", err->message);
	}
	update_download_tabs(NULL);
}

/* webkit makes the file later, so also ask the downloads that started */
static int
download_path_used(const char *path)
{
	struct download		*d;
	struct stat		sb;

	RB_FOREACH(d, download_list, &downloads)
		if (d->status == XT_DLS_STARTED && !strcmp(d->path, path))
			return (1);
	return (lstat(path, &sb) == 0);
}

int
download_start(struct tab *t, struct download *d, int flag)
{
	char			*path = NULL, *uri, *name;
	int			i;

	if (d == NULL || t == NULL) {
		show_oops(NULL, "%s invalid parameters", __func__);
		return (FALSE);
	}

	/* a download that ended can't start again, so get a new one */
	if (d->status != XT_DLS_CREATED) {
		uri = g_strdup(webkit_uri_request_get_uri(
		    webkit_download_get_request(d->download)));
		download_free(d);
		user_uri_set(t, XT_UU_LINK, uri);
		t->user_act = 1;
		webkit_web_view_download_uri(t->wv, uri);
		g_free(uri);
		return (TRUE);
	}

	/* the server picks the name, so do not trust it */
	name = g_path_get_basename(d->name ? d->name : "download");
	if (!strcmp(name, ".") || !strcmp(name, "..") || !strcmp(name, PS)) {
		g_free(name);
		name = g_strdup("download");
	}
	for (i = 0;; i++) {
		if (i)
			path = g_strdup_printf("%s" PS "%d%s", download_dir, i,
			    name);
		else
			path = g_strdup_printf("%s" PS "%s", download_dir,
			    name);
		if (!download_path_used(path))
			break;
		g_free(path);
	}
	g_free(name);

	if ((uri = g_filename_to_uri(path, NULL, NULL)) == NULL) {
		show_oops(t, "Download Failed");
		g_free(path);
		return (FALSE);
	}
	d->path = path;
	d->status = XT_DLS_STARTED;
	webkit_download_set_destination(d->download, uri);
	g_free(uri);

	name = g_path_get_basename(path);
	show_oops(t, "Download of '%s' started...", name);
	g_free(name);

	/* sync other download manager tabs */
	update_download_tabs(NULL);

	return (TRUE);
}

int
download_ask_cb(struct tab *t, GdkEventKey *e, gpointer data)
{
	struct download		find, *d;

	/* unset mode */
	t->mode_cb = NULL;
	t->mode_cb_data = NULL;
	hide_oops(t);

	/* the user can remove the download before they answer */
	find.id = GPOINTER_TO_INT(data);
	d = RB_FIND(download_list, &downloads, &find);
	if (d && d->status == XT_DLS_CREATED &&
	    (e->keyval == 'y' || e->keyval == 'Y' || e->keyval == GDK_Return))
		download_start(t, d, XT_DL_START);

	/* for all other keyvals, we just let the download be */
	e->keyval = GDK_Escape;
	return (XT_CB_HANDLED);
}

int
download_ask(struct tab *t, struct download *d)
{
	show_oops(t, "download file %s [y/n] ?", d->name);
	t->mode_cb = download_ask_cb;
	t->mode_cb_data = GINT_TO_POINTER(d->id);

	return (TRUE);
}

gboolean
download_destination_cb(WebKitDownload *wd, gchar *suggested, gpointer data)
{
	struct download		*d;
	struct tab		*t;

	if ((d = download_find(wd)) == NULL)
		return (FALSE);
	t = wk2_find_tab(webkit_download_get_web_view(wd));
	if (t == NULL && (t = get_current_tab()) == NULL)
		return (FALSE);

	g_free(d->name);
	d->name = g_strdup(suggested && strlen(suggested) ? suggested :
	    "download");

	/* the download waits until download_start() sets the destination */
	if (download_mode == XT_DM_START)
		download_start(t, d, XT_DL_START);
	else if (download_mode == XT_DM_ASK)
		download_ask(t, d);
	else if (download_mode == XT_DM_ADD)
		show_oops(t, "added %s to download manager", d->name);

	/* sync other download manager tabs */
	update_download_tabs(NULL);

	return (TRUE);
}

void
webview_download_cb(WebKitWebContext *c, WebKitDownload *wd, gpointer data)
{
	struct download		*d;
	struct tab		*t;

	if (plugin && plugin->download && plugin->download(wd))
		return;

	d = g_malloc0(sizeof *d);
	d->download = g_object_ref(wd);
	d->status = XT_DLS_CREATED;
	d->id = next_download_id++;
	/* each action counts one time */
	if ((t = user_uri_drop(webkit_uri_request_get_uri(
	    webkit_download_get_request(wd)))) != NULL)
		d->user = user_act_take(t);
	RB_INSERT(download_list, &downloads, d);

	if ((t = wk2_find_tab(webkit_download_get_web_view(wd))) != NULL)
		t->download_requested = 1;

	g_signal_connect(wd, "decide-destination",
	    G_CALLBACK(download_destination_cb), NULL);
	g_signal_connect(wd, "finished", G_CALLBACK(download_finished_cb),
	    NULL);
	g_signal_connect(wd, "failed", G_CALLBACK(download_failed_cb), NULL);
}

void
mouse_target_cb(WebKitWebView *wv, WebKitHitTestResult *hit, guint mods,
    struct tab *t)
{
	const gchar		*uri;
	char			*link;
	int			was_link;

	was_link = t->hit_context & WEBKIT_HIT_TEST_RESULT_CONTEXT_LINK;
	t->hit_context = webkit_hit_test_result_get_context(hit);

	if (webkit_hit_test_result_context_is_link(hit)) {
		link = uri_hide_login(webkit_hit_test_result_get_link_uri(
		    hit));
		set_status(t, "Link: %s", link);
		g_free(link);
	} else if (was_link) {
		if (statusbar_style == XT_STATUSBAR_URL) {
			if ((uri = get_uri(t)) != NULL)
				set_status(t, "%s", uri);
		} else
			set_status(t, "%s", (char *)get_title(t, FALSE));
	}
}

int
mark(struct tab *t, struct karg *arg)
{
	char                    mark;
	int                     index;
	double			pos;

	mark = arg->s[1];
	if ((index = marktoindex(mark)) == -1)
		return (-1);

	if (arg->i == XT_MARK_SET)
		t->mark[index] = gtk_adjustment_get_value(t->adjust_v);
	else if (arg->i == XT_MARK_GOTO) {
		if (t->mark[index] > (XT_INVALID_MARK - 0.001) &&
		    t->mark[index] < (XT_INVALID_MARK + 0.001)) {
			show_oops(t, "mark '%c' does not exist", mark);
			return (-1);
		}
		/* XXX t->mark[index] can be bigger than the maximum if ajax or
		   something changes the document size */
		pos = gtk_adjustment_get_value(t->adjust_v);
		gtk_adjustment_set_value(t->adjust_v, t->mark[index]);
		t->mark[marktoindex('\'')] = pos;
	}

	return (0);
}

void
marks_clear(struct tab *t)
{
	int			i;

	for (i = 0; i < LENGTH(t->mark); i++)
		t->mark[i] = XT_INVALID_MARK;
}

int
qmarks_load(void)
{
	char			file[PATH_MAX];
	char			*line = NULL, *p;
	int			index, i;
	FILE			*f;
	size_t			linelen;

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_QMARKS_FILE);
	if ((f = fopen(file, "r+")) == NULL) {
		show_oops(NULL, "Can't open quickmarks file: %s", strerror(errno));
		return (1);
	}

	for (i = 1; ; i++) {
		if ((line = fparseln(f, &linelen, NULL, NULL, 0)) == NULL)
			break;
		if (strlen(line) == 0 || line[0] == '#') {
			free(line);
			line = NULL;
			continue;
		}

		p = strtok(line, " \t");

		if (p == NULL || strlen(p) != 1 ||
		    (index = qmarktoindex(*p)) == -1) {
			warnx("corrupt quickmarks file, line %d", i);
			break;
		}

		p = strtok(NULL, " \t");
		if (qmarks[index] != NULL)
			g_free(qmarks[index]);
		qmarks[index] = g_strdup(p);
	}

	fclose(f);

	return (0);
}

int
qmarks_save(void)
{
	char			 file[PATH_MAX];
	int			 i;
	FILE			*f;

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_QMARKS_FILE);
	if ((f = fopen(file, "r+")) == NULL) {
		show_oops(NULL, "Can't open quickmarks file: %s", strerror(errno));
		return (1);
	}

	for (i = 0; i < XT_NOQMARKS; i++)
		if (qmarks[i] != NULL)
			fprintf(f, "%c %s\n", indextoqmark(i), qmarks[i]);

	fclose(f);

	return (0);
}

int
qmark(struct tab *t, struct karg *arg)
{
	char		mark;
	int		index;

	mark = arg->s[strlen(arg->s)-1];
	index = qmarktoindex(mark);
	if (index == -1)
		return (-1);

	switch (arg->i) {
	case XT_QMARK_SET:
		if (qmarks[index] != NULL) {
			g_free(qmarks[index]);
			qmarks[index] = NULL;
		}

		qmarks_load(); /* sync if multiple instances */
		qmarks[index] = g_strdup(get_uri(t));
		qmarks_save();
		break;
	case XT_QMARK_OPEN:
		if (qmarks[index] != NULL)
			load_uri(t, qmarks[index]);
		else {
			show_oops(t, "quickmark \"%c\" does not exist",
			    mark);
			return (-1);
		}
		break;
	case XT_QMARK_TAB:
		if (qmarks[index] != NULL)
			create_new_tab(qmarks[index], NULL, 1, -1);
		else {
			show_oops(t, "quickmark \"%c\" does not exist",
			    mark);
			return (-1);
		}
		break;
	}

	return (0);
}

int
go_up(struct tab *t, struct karg *args)
{
	int		levels;
	int		lastidx;
	char		*uri;
	char		*tmp;
	char		*p;

	if (args->i == XT_GO_UP_ROOT)
		levels = XT_GO_UP_ROOT;
	else if ((levels = atoi(args->s)) == 0)
		levels = 1;

	uri = g_strdup(get_uri(t));
	if (uri == NULL)
		return (1);

	if ((tmp = strstr(uri, XT_PROTO_DELIM)) == NULL)
		return (1);

	tmp += strlen(XT_PROTO_DELIM);

	/* it makes no sense to strip the last slash from ".../dir/", skip it */
	lastidx = strlen(tmp) - 1;
	if (lastidx > 0) {
		if (tmp[lastidx] == '/')
			tmp[lastidx] = '\0';
	}

	while (levels--) {
		p = strrchr(tmp, '/');
		if (p == tmp) { /* Are we at the root of a file://-path? */
			p[1] = '\0';
			break;
		} else if (p != NULL)
			*p = '\0';
		else
			break;
	}

	load_uri(t, uri);
	g_free(uri);

	return (0);
}

int
gototab(struct tab *t, struct karg *args)
{
	struct karg	arg = {0, NULL, -1};

	if (args->i == 0)
		arg.i = XT_TAB_NEXT;
	else
		arg.i = args->i;

	if (isdigit((unsigned char)args->s[0]))
		arg.precount = atoi(args->s);

	movetab(t, &arg);

	return (0);
}

int
zoom_amount(struct tab *t, struct karg *arg)
{
	struct karg	narg = {0, NULL, -1};

	narg.i = atoi(arg->s);
	resizetab(t, &narg);

	return (0);
}

int
flip_colon(struct tab *t, struct karg *arg)
{
	struct karg	narg = {0, NULL, -1};
	char		*p;

	if (t == NULL || arg == NULL)
		return (1);

	p = strstr(arg->s, ":");
	if (p == NULL)
		return (1);
	*p = '\0';

	narg.i = ':';
	narg.s = arg->s;
	command(t, &narg);

	return (0);
}

/* buffer commands receive the regex that triggered them in arg.s */
char bcmd[XT_BUFCMD_SZ];
struct buffercmd {
	char		*regex;
	int		precount;
#define XT_PRE_NO	(0)
#define XT_PRE_YES	(1)
#define XT_PRE_MAYBE	(2)
	char		*cmd;
	int		(*func)(struct tab *, struct karg *);
	int		arg;
	regex_t		cregex;
} buffercmds[] = {
	{ "^[0-9]*gu$",		XT_PRE_MAYBE,	"gu",	go_up,		0 },
	{ "^gU$",		XT_PRE_NO,	"gU",	go_up,		XT_GO_UP_ROOT },
	{ "^gg$",		XT_PRE_NO,	"gg",	move,		XT_MOVE_TOP },
	{ "^gG$",		XT_PRE_NO,	"gG",	move,		XT_MOVE_BOTTOM },
	{ "^[0-9]+%$",		XT_PRE_YES,	"%",	move,		XT_MOVE_PERCENT },
	{ "^zz$",		XT_PRE_NO,	"zz",	move,		XT_MOVE_CENTER },
	{ "^gh$",		XT_PRE_NO,	"gh",	go_home,	0 },
	{ "^m[a-zA-Z0-9]$",	XT_PRE_NO,	"m",	mark,		XT_MARK_SET },
	{ "^['][a-zA-Z0-9']$",	XT_PRE_NO,	"'",	mark,		XT_MARK_GOTO },
	{ "^[0-9]+t$",		XT_PRE_YES,	"t",	gototab,	0 },
	{ "^g0$",		XT_PRE_YES,	"g0",	movetab,	XT_TAB_FIRST },
	{ "^g[$]$",		XT_PRE_YES,	"g$",	movetab,	XT_TAB_LAST },
	{ "^[0-9]*gt$",		XT_PRE_YES,	"t",	gototab,	XT_TAB_NEXT },
	{ "^[0-9]*gT$",		XT_PRE_YES,	"T",	gototab,	XT_TAB_PREV },
	{ "^M[a-zA-Z0-9]$",	XT_PRE_NO,	"M",	qmark,		XT_QMARK_SET },
	{ "^go[a-zA-Z0-9]$",	XT_PRE_NO,	"go",	qmark,		XT_QMARK_OPEN },
	{ "^gn[a-zA-Z0-9]$",	XT_PRE_NO,	"gn",	qmark,		XT_QMARK_TAB },
	{ "^ZR$",		XT_PRE_NO,	"ZR",	restart,	0 },
	{ "^ZZ$",		XT_PRE_NO,	"ZZ",	quit,		0 },
	{ "^zi$",		XT_PRE_NO,	"zi",	resizetab,	XT_ZOOM_IN },
	{ "^zo$",		XT_PRE_NO,	"zo",	resizetab,	XT_ZOOM_OUT },
	{ "^z0$",		XT_PRE_NO,	"z0",	resizetab,	XT_ZOOM_NORMAL },
	{ "^[0-9]+Z$",		XT_PRE_YES,	"Z",	zoom_amount,	0 },
	{ "^[0-9]+:$",		XT_PRE_YES,	":",	flip_colon,	0 },
};

void
buffercmd_init(void)
{
	int			i;

	for (i = 0; i < LENGTH(buffercmds); i++)
		if (regcomp(&buffercmds[i].cregex, buffercmds[i].regex,
		    REG_EXTENDED | REG_NOSUB))
			startpage_add("invalid buffercmd regex %s",
			    buffercmds[i].regex);
}

void
buffercmd_abort(struct tab *t)
{
	int			i;

	if (t == NULL)
		return;

	DNPRINTF(XT_D_BUFFERCMD, "%s: clearing buffer\n", __func__);

	for (i = 0; i < LENGTH(bcmd); i++)
		bcmd[i] = '\0';

	cmd_prefix = 0; /* clear prefix for non-buffer commands */
	if (t->sbe.buffercmd)
		gtk_label_set_text(GTK_LABEL(t->sbe.buffercmd), bcmd);
}

void
buffercmd_execute(struct tab *t, struct buffercmd *cmd)
{
	struct karg		arg = {0, NULL, -1};

	arg.i = cmd->arg;
	arg.s = g_strdup(bcmd);

	DNPRINTF(XT_D_BUFFERCMD, "buffercmd_execute: buffer \"%s\" "
	    "matches regex \"%s\", executing\n", bcmd, cmd->regex);
	cmd->func(t, &arg);

	if (arg.s)
		g_free(arg.s);

	buffercmd_abort(t);
}

gboolean
buffercmd_addkey(struct tab *t, guint keyval)
{
	int			i, c, match ;
	char			s[XT_BUFCMD_SZ];

	if (gtk_widget_get_visible(GTK_WIDGET(t->buffers))) {
		buffercmd_abort(t);
		return (XT_CB_PASSTHROUGH);
	}

	if (keyval == GDK_Escape) {
		buffercmd_abort(t);
		return (XT_CB_HANDLED);
	}

	/* key with modifier or non-ascii character */
	if (!isascii(keyval)) {
		/*
		 * XXX this looks wrong but fixes some sites like
		 * http://www.seslisozluk.com/
		 * that eat a shift or ctrl and end putting default focus in js
		 * instead of ignoring the keystroke
		 * so instead of return (XT_CB_PASSTHROUGH); eat the key
		 */
		return (XT_CB_HANDLED);
	}

	DNPRINTF(XT_D_BUFFERCMD, "buffercmd_addkey: adding key \"%c\" "
	    "to buffer \"%s\"\n", keyval, bcmd);

	for (i = 0; i < LENGTH(bcmd); i++)
		if (bcmd[i] == '\0') {
			bcmd[i] = keyval;
			break;
		}

	/* buffer full, ignore input */
	if (i >= LENGTH(bcmd) -1) {
		DNPRINTF(XT_D_BUFFERCMD, "buffercmd_addkey: buffer full\n");
		buffercmd_abort(t);
		return (XT_CB_HANDLED);
	}

	if (t->sbe.buffercmd != NULL)
		gtk_label_set_text(GTK_LABEL(t->sbe.buffercmd), bcmd);

	/* find exact match */
	for (i = 0; i < LENGTH(buffercmds); i++)
		if (regexec(&buffercmds[i].cregex, bcmd,
		    (size_t) 0, NULL, 0) == 0) {
			buffercmd_execute(t, &buffercmds[i]);
			goto done;
		}

	/* find non exact matches to see if we need to abort ot not */
	for (i = 0, match = 0; i < LENGTH(buffercmds); i++) {
		DNPRINTF(XT_D_BUFFERCMD, "trying: %s\n", bcmd);
		c = -1;
		s[0] = '\0';
		if (buffercmds[i].precount == XT_PRE_MAYBE) {
			if (isdigit((unsigned char)bcmd[0])) {
				if (sscanf(bcmd, "%d%s", &c, s) == 0)
					continue;
			} else {
				c = 0;
				if (sscanf(bcmd, "%s", s) == 0)
					continue;
			}
		} else if (buffercmds[i].precount == XT_PRE_YES) {
			if (sscanf(bcmd, "%d%s", &c, s) == 0)
				continue;
		} else {
			if (sscanf(bcmd, "%s", s) == 0)
				continue;
		}
		if (c == -1 && buffercmds[i].precount)
			continue;
		if (!strncmp(s, buffercmds[i].cmd, strlen(s)))
			match++;

		DNPRINTF(XT_D_BUFFERCMD, "got[%d] %d <%s>: %d %s\n",
		    i, match, buffercmds[i].cmd, c, s);
	}
	if (match == 0) {
		DNPRINTF(XT_D_BUFFERCMD, "aborting: %s\n", bcmd);
		buffercmd_abort(t);
	}

done:
	return (XT_CB_HANDLED);
}

/*
 * XXX we were seeing a bunch of focus issues with the toplevel
 * main_window losing its is-active and has-toplevel-focus properties.
 * This is the most correct and portable solution we could come up with
 * without relying on calling internal GTK functions (which we
 * couldn't link to in Linux).
 */
#if GTK_CHECK_VERSION(3, 0, 0)
void
fake_focus_in(GtkWidget *w)
{
	if (fevent == NULL) {
		fevent = gdk_event_new(GDK_FOCUS_CHANGE);
		fevent->focus_change.window =
		    gtk_widget_get_window(main_window);
		fevent->focus_change.type = GDK_FOCUS_CHANGE;
		fevent->focus_change.in = TRUE;
	}
	gtk_widget_send_focus_change(main_window, fevent);
}
#endif

gboolean
handle_keypress(struct tab *t, GdkEventKey *e, int entry)
{
	struct karg		args;
	struct key_binding	*k;

	if (plugin_controls())
		return (XT_CB_PASSTHROUGH);

	/*
	 * This sometimes gets randomly unset for whatever reason in GTK3.
	 * If we're handling a keypress, the main window's is-active propery
	 * *must* be true, or else many things will break.
	 */
#if GTK_CHECK_VERSION(3, 0, 0)
	fake_focus_in(main_window);
#endif

	/* handle keybindings if buffercmd is empty.
	   if not empty, allow commands like C-n */
	if (bcmd[0] == '\0' || ((e->state & (CTRL | MOD1)) != 0))
		TAILQ_FOREACH(k, &kbl, entry)
			if (e->keyval == k->key
			    && (entry ? k->use_in_entry : 1)) {
				/* when we are edditing eat ctrl/mod keys */
				if (edit_mode == XT_EM_VI &&
				    t->mode == XT_MODE_INSERT &&
				    (e->state & CTRL || e->state & MOD1))
					return (XT_CB_PASSTHROUGH);

				if (k->mask == 0) {
					if ((e->state & (CTRL | MOD1)) == 0)
						goto runcmd;
				} else if ((e->state & k->mask) == k->mask) {
					goto runcmd;
				}
			}

	if (!entry && ((e->state & (CTRL | MOD1)) == 0))
		return (buffercmd_addkey(t, e->keyval));

	return (XT_CB_PASSTHROUGH);

runcmd:
	if (k->cmd[0] == ':') {
		args.i = ':';
		args.s = &k->cmd[1];
		return (command(t, &args));
	} else
		return (cmd_execute(t, k->cmd));
}

/*
 * WebKit sends a key again, as a copy, if the page does not use it.  A mark in
 * send_event tells the copy from a new key, and names the tab.  GDK uses only 0
 * and 1.
 */
#define XT_KEY_MARK		(2)	/* the first mark */

/* the focus can be in an entry or a tab when a slow page returns the key */
gboolean
main_window_key_cb(GtkWidget *w, GdkEventKey *e, gpointer data)
{
	struct tab		*t;

	if (e->send_event < XT_KEY_MARK)
		return (XT_CB_PASSTHROUGH);

	TAILQ_FOREACH(t, &tabs, entry)
		if (t->key_mark == e->send_event)
			break;
	if (t && gtk_window_get_focus(GTK_WINDOW(w)) == GTK_WIDGET(t->wv))
		return (XT_CB_PASSTHROUGH);
	if (t)
		gtk_widget_event(GTK_WIDGET(t->wv), (GdkEvent *)e);

	return (XT_CB_HANDLED);
}

int
wv_keypress_cb(GtkEntry *w, GdkEventKey *e, struct tab *t)
{
	struct karg		a = {0};
	char			s[2];

	/* don't use w directly; use t->whatever instead */

	if (t == NULL) {
		show_oops(NULL, "wv_keypress_cb");
		return (XT_CB_PASSTHROUGH);
	}

	/* all keys are for the page, also if a question waits for one */
	if (plugin_controls())
		return (XT_CB_PASSTHROUGH);

	if (e->send_event >= XT_KEY_MARK) {
		/* this Escape ended the passthrough mode */
		if (CLEAN(e->state) == 0 && e->keyval == GDK_Escape) {
			a.i = XT_MODE_COMMAND;
			command_mode(t, &a);
		}
		/* webkit must get it, or it ignores the next key */
		return (XT_CB_PASSTHROUGH);
	}
	e->send_event = t->key_mark;

	hide_oops(t);

	/* a question waits while the keys are for the page */
	input_check_mode(t);
	if (t->mode_cb && t->mode != XT_MODE_INSERT &&
	    t->mode != XT_MODE_PASSTHROUGH)
		return (t->mode_cb(t, e, t->mode_cb_data));

	DNPRINTF(XT_D_KEY, "wv_keypress_cb: mode %d keyval 0x%x mask "
	    "0x%x tab %d\n", t->mode, e->keyval, e->state, t->tab_id);

	/* Hide buffers, if they are visible, with escape. */
	if (gtk_widget_get_visible(GTK_WIDGET(t->buffers)) &&
	    CLEAN(e->state) == 0 && e->keyval == GDK_Escape) {
		gtk_widget_grab_focus(GTK_WIDGET(t->wv));
		hide_buffers(t);
		return (XT_CB_HANDLED);
	}

	if ((CLEAN(e->state) == 0 && e->keyval == GDK_Tab) ||
	    (CLEAN(e->state) == SHFT && e->keyval == GDK_Tab))
		/* something focussy is about to happen */
		return (XT_CB_PASSTHROUGH);

	if (t->mode == XT_MODE_PASSTHROUGH) {
		if (CLEAN(e->state) == 0 && e->keyval == GDK_Escape)
			t->mode = XT_MODE_COMMAND;
		return (XT_CB_PASSTHROUGH);
	} else if (t->mode == XT_MODE_COMMAND || t->mode == XT_MODE_HINT) {
		/* prefix input */
		snprintf(s, sizeof s, "%c", e->keyval);
		if (CLEAN(e->state) == 0 && isdigit((unsigned char)s[0]))
			cmd_prefix = 10 * cmd_prefix + atoi(s);
		return (handle_keypress(t, e, 0));
	} else {
		/* insert mode */
		return (handle_keypress(t, e, 1));
	}

	/* NOTREACHED */
	return (XT_CB_PASSTHROUGH);
}

gboolean
hint_continue(struct tab *t)
{
	const gchar		*c = gtk_entry_get_text(GTK_ENTRY(t->cmd));
	char			*s, *q;
	const gchar		*errstr = NULL;
	gboolean		rv = TRUE;
	int			i;

	if (!(c[0] == '.' || c[0] == ','))
		goto done;
	if (strlen(c) == 1) {
		/* XXX should not happen */
		rv = TRUE;
		goto done;
	}

	if (isdigit((unsigned char)c[1])) {
		/* numeric input */
		i = strtonum(&c[1], 1, 4096, &errstr);
		if (errstr) {
			hide_cmd(t);
			show_oops(t, "invalid numerical hint %s", &c[1]);
			goto done;
		}
		s = g_strdup_printf("hints.updateHints(%d);", i);
		run_script(t, s);
		g_free(s);
	} else {
		/* alphanumeric input */
		q = js_quote(&c[1]);
		s = g_strdup_printf("hints.createHints(%s, '%c', %d);",
		    q, c[0] == '.' ? 'f' : 'F', hinting_font_size);
		run_script(t, s);
		g_free(s);
		g_free(q);
	}

	rv = FALSE;
done:
	return (rv);
}

gboolean
search_continue(struct tab *t)
{
	const gchar		*c = gtk_entry_get_text(GTK_ENTRY(t->cmd));
	gboolean		rv = FALSE;

	if (c[0] == ':' || c[0] == '.' || c[0] == ',')
		goto done;
	if (strlen(c) == 1) {
		webkit_find_controller_search_finish(
		    webkit_web_view_get_find_controller(t->wv));
		goto done;
	}

	if (c[0] == '/')
		t->search_forward = TRUE;
	else if (c[0] == '?')
		t->search_forward = FALSE;
	else
		goto done;

	rv = TRUE;
done:
	return (rv);
}

gboolean
search_cb(struct tab *t)
{
	const gchar		*c = gtk_entry_get_text(GTK_ENTRY(t->cmd));

	/* found_text_cb() and find_failed_cb() show the result */
	if (search_continue(t))
		find_text(t, &c[1], t->search_forward);

	t->search_id = 0;
	return (FALSE);
}

int
cmd_keyrelease_cb(GtkEntry *w, GdkEventKey *e, struct tab *t)
{
	const gchar		*c = gtk_entry_get_text(w);

	if (t == NULL) {
		show_oops(NULL, "cmd_keyrelease_cb invalid parameters");
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_CMD, "cmd_keyrelease_cb: keyval 0x%x mask 0x%x tab %d\n",
	    e->keyval, e->state, t->tab_id);

	/* hinting */
	if (!(e->keyval == GDK_Tab || e->keyval == GDK_ISO_Left_Tab)) {
		if (hint_continue(t) == FALSE)
			goto done;
	}

	/* search */
	if (search_continue(t) == FALSE)
		goto done;

	/* if search length is > 4 then no longer play timeout games */
	if (strlen(c) > 4) {
		if (t->search_id) {
			g_source_remove(t->search_id);
			t->search_id = 0;
		}
		search_cb(t);
		goto done;
	}

	/* reestablish a new timer if the user types fast */
	if (t->search_id)
		g_source_remove(t->search_id);
	t->search_id = g_timeout_add(250, (GSourceFunc)search_cb, (gpointer)t);

done:
	return (XT_CB_PASSTHROUGH);
}

gboolean
match_uri(const gchar *uri, const gchar *key) {
	gchar			*voffset;
	size_t			len;
	gboolean		match = FALSE;

	len = strlen(key);

	if (!strncmp(key, uri, len))
		match = TRUE;
	else if ((voffset = strstr(uri, "://")) != NULL) {
		voffset += strlen("://");
		if (!strncmp(key, voffset, len))
			match = TRUE;
		else if (g_str_has_prefix(voffset, "www.")) {
			voffset = voffset + strlen("www.");
			if (!strncmp(key, voffset, len))
				match = TRUE;
		}
	}

	return (match);
}

gboolean
match_session(const gchar *name, const gchar *key) {
	char		*sub;

	sub = strcasestr(name, key);

	return sub == name;
}

void
cmd_getlist(int id, char *key)
{
	int			i,  dep, c = 0;
	struct history		*h;
	struct session		*s;

	if (key == NULL)
		return;

	if (id >= 0) {
		if (cmds[id].type & XT_URLARG) {
			RB_FOREACH_REVERSE(h, history_list, &hl)
				if (match_uri(h->uri, key)) {
					cmd_status.list[c] = (char *)h->uri;
					if (++c > 255)
						break;
				}
			RB_FOREACH_REVERSE(h, history_list, &favs) {
				if (c > 255)
					break;
				if (match_uri(h->uri, key) &&
				    RB_FIND(history_list, &hl, h) == NULL)
					cmd_status.list[c++] = h->uri;
			}
			cmd_status.len = c;
			return;
		} else if (cmds[id].type & XT_SESSARG) {
			TAILQ_FOREACH(s, &sessions, entry)
				if (match_session(s->name, key)) {
					cmd_status.list[c] = (char *)s->name;
					if (++c > 255)
						break;
				}
			cmd_status.len = c;
			return;
		} else if (cmds[id].type & XT_SETARG) {
			for (i = 0; i < get_settings_size(); i++)
				if (!strncmp(key, get_setting_name(i),
				    strlen(key)))
					cmd_status.list[c++] =
					    get_setting_name(i);
			cmd_status.len = c;
			return;
		}
	}

	dep = (id == -1) ? 0 : cmds[id].level + 1;

	for (i = id + 1; i < LENGTH(cmds); i++) {
		if (cmds[i].level < dep)
			break;
		if (cmds[i].level == dep && !strncmp(key, cmds[i].cmd,
		    strlen(key)) && !isdigit((unsigned char)cmds[i].cmd[0]))
			cmd_status.list[c++] = cmds[i].cmd;

	}

	cmd_status.len = c;
}

char *
cmd_getnext(int dir)
{
	cmd_status.index += dir;

	if (cmd_status.index < 0)
		cmd_status.index = cmd_status.len - 1;
	else if (cmd_status.index >= cmd_status.len)
		cmd_status.index = 0;

	return cmd_status.list[cmd_status.index];
}

int
cmd_tokenize(char *s, char *tokens[])
{
	int			i = 0;
	char			*tok, *last = NULL;
	size_t			len = strlen(s);
	bool			blank;

	blank = len == 0 || (len > 0 && s[len - 1] == ' ');
	for (tok = strtok_r(s, " ", &last); tok && i < 3;
	    tok = strtok_r(NULL, " ", &last), i++)
		tokens[i] = tok;

	if (blank && i < 3)
		tokens[i++] = "";

	return (i);
}

void
cmd_complete(struct tab *t, char *str, int dir)
{
	GtkEntry		*w = GTK_ENTRY(t->cmd);
	int			i, j, levels, c = 0, dep = 0, parent = -1;
	int			matchcount = 0;
	char			*tok, *match, *s = g_strdup(str);
	char			*tokens[3] = {0};
	char			res[XT_MAX_URL_LENGTH + 32] = ":";
	char			*sc = s;

	DNPRINTF(XT_D_CMD, "%s: complete %s\n", __func__, str);

	/* copy prefix*/
	for (i = 0; isdigit((unsigned char)s[i]); i++)
		res[i + 1] = s[i];

	for (; isspace((unsigned char)s[i]); i++)
		 res[i + 1] = s[i];

	s += i;

	levels = cmd_tokenize(s, tokens);

	for (i = 0; i < levels - 1; i++) {
		tok = tokens[i];
		matchcount = 0;
		for (j = c; j < LENGTH(cmds); j++) {
			if (cmds[j].level < dep)
				break;
			if (cmds[j].level == dep && !strncmp(tok, cmds[j].cmd,
			    strlen(tok))) {
				matchcount++;
				c = j + 1;
				if (strlen(tok) == strlen(cmds[j].cmd)) {
					matchcount = 1;
					break;
				}
			}
		}

		if (matchcount == 1) {
			strlcat(res, tok, sizeof res);
			strlcat(res, " ", sizeof res);
			dep++;
		} else {
			g_free(sc);
			return;
		}

		parent = c - 1;
	}

	if (cmd_status.index == -1)
		cmd_getlist(parent, tokens[i]);

	if (cmd_status.len > 0) {
		match = cmd_getnext(dir);
		strlcat(res, match, sizeof res);
		gtk_entry_set_text(w, res);
		gtk_editable_set_position(GTK_EDITABLE(w), -1);
	}

	g_free(sc);
}

char *
parse_prefix_and_alias(const char *str, int *prefix)
{
	struct cmd_alias	*c;
	char			*s = g_strdup(str), *sc;

	g_strstrip(s);
	sc = s;

	if (isdigit((unsigned char)s[0])) {
		sscanf(s, "%d", prefix);
		while (isdigit((unsigned char)s[0]) ||
			    isspace((unsigned char)s[0]))
			++s;
	}

	TAILQ_FOREACH(c, &cal, entry) {
		if (strncmp(s, c->alias, strlen(c->alias)))
			continue;

		if (strlen(s) == strlen(c->alias)) {
			g_free(sc);
			return (g_strdup(c->cmd));
		}

		if (!isspace((unsigned char)s[strlen(c->alias)]))
			continue;

		s = g_strdup_printf("%s %s", c->cmd, &s[strlen(c->alias) + 1]);
		g_free(sc);
		return (s);
	}
	s = g_strdup(s);
	g_free(sc);
	return (s);
}

gboolean
cmd_execute(struct tab *t, char *str)
{
	struct cmd		*cmd = NULL;
	char			*tok, *last = NULL, *s = str;
	int			j = 0, len, c = 0, dep = 0, matchcount = 0;
	int			prefix = -1, rv = XT_CB_PASSTHROUGH;
	struct karg		arg = {0, NULL, -1};

	s = parse_prefix_and_alias(s, &prefix);

	for (tok = strtok_r(s, " ", &last); tok;
	    tok = strtok_r(NULL, " ", &last)) {
		matchcount = 0;
		for (j = c; j < LENGTH(cmds); j++) {
			if (cmds[j].level < dep)
				break;
			len = (tok[strlen(tok) - 1] == '!') ? strlen(tok) - 1 :
			    strlen(tok);
			if (cmds[j].level == dep &&
			    !strncmp(tok, cmds[j].cmd, len)) {
				matchcount++;
				c = j + 1;
				cmd = &cmds[j];
				if (len == strlen(cmds[j].cmd)) {
					matchcount = 1;
					break;
				}
			}
		}
		if (matchcount == 1) {
			if (cmd->type > 0)
				goto execute_cmd;
			dep++;
		} else {
			show_oops(t, "Invalid command: %s", str);
			goto done;
		}
	}
execute_cmd:
	if (cmd == NULL) {
		show_oops(t, "Empty command");
		goto done;
	}
	arg.i = cmd->arg;

	if (prefix != -1)
		arg.precount = prefix;
	else if (cmd_prefix > 0)
		arg.precount = cmd_prefix;

	if (j > 0 && !(cmd->type & XT_PREFIX) && arg.precount > -1) {
		show_oops(t, "No prefix allowed: %s", str);
		goto done;
	}
	if (cmd->type > 1)
		arg.s = last ? g_strdup(last) : g_strdup("");
	if (cmd->type & XT_INTARG && last && strlen(last) > 0) {
		if (arg.s == NULL) {
			show_oops(t, "Invalid command");
			goto done;
		}
		arg.precount = atoi(arg.s);
		if (arg.precount <= 0) {
			if (arg.s[0] == '0')
				show_oops(t, "Zero count");
			else
				show_oops(t, "Trailing characters");
			goto done;
		}
	}

	DNPRINTF(XT_D_CMD, "%s: prefix %d arg %s\n",
	    __func__, arg.precount, arg.s);

	cmd->func(t, &arg);

	rv = XT_CB_HANDLED;
done:
	if (j > 0)
		cmd_prefix = 0;
	g_free(s);
	if (arg.s)
		g_free(arg.s);

	return (rv);
}

int
save_runtime_setting(const char *name, const char *val)
{
	struct stat		sb;
	FILE			*f;
	size_t			linelen;
	int			found = 0;
	char			file[PATH_MAX];
	char			delim[3] = { '\0', '\0', '\0' };
	char			*line, *lt, *start;
	char			*contents, *tmp;
	const char		*p;
	GString			*esc;
	int			escaped = 0;

	if (runtime_settings == NULL || strlen(runtime_settings) == 0)
		return (-1);

	/* the file cannot hold an odd number of backslashes before a '#' */
	for (p = val; *p != '\0'; p++) {
		if (*p == '#' && escaped)
			return (-1);
		escaped = *p == '\\' && !escaped;
	}

	snprintf(file, sizeof file, "%s" PS "%s", work_dir, runtime_settings);
	if (stat(file, &sb) || (f = fopen(file, "r+")) == NULL)
		return (-1);

	/* config_parse() reads a '#' without a backslash as a comment */
	esc = g_string_new(NULL);
	for (p = val; *p != '\0'; p++) {
		if (*p == '#')
			g_string_append_c(esc, '\\');
		g_string_append_c(esc, *p);
	}
	lt = g_strdup_printf("%s=%s", name, esc->str);
	g_string_free(esc, TRUE);

	contents = g_strdup("");
	while (!feof(f)) {
		line = fparseln(f, &linelen, NULL, delim, 0);
		if (line == NULL || linelen == 0)
			continue;
		tmp = contents;
		start = g_strdup_printf("%s=", name);
		if (strncmp(line, start, strlen(start)))
			contents = g_strdup_printf("%s%s\n", contents, line);
		else {
			found = 1;
			contents = g_strdup_printf("%s%s\n", contents, lt);
		}
		g_free(tmp);
		g_free(start);
		free(line);
		line = NULL;
	}
	if (found == 0) {
		tmp = contents;
		contents = g_strdup_printf("%s%s\n", contents, lt);
		g_free(tmp);
	}
	if ((f = freopen(file, "w", f)) == NULL)
		return (-1);
	else {
		fputs(contents, f);
		fclose(f);
	}
	g_free(lt);
	g_free(contents);

	return (0);
}

int
entry_focus_cb(GtkWidget *w, GdkEvent e, struct tab *t)
{
	/*
	 * This sometimes gets randomly unset for whatever reason in GTK3,
	 * causing a GtkEntry's text cursor becomes invisible.  When we focus
	 * a GtkEntry, be sure to manually reset the main window's is-active
	 * property so the cursor is shown correctly.
	 */
#if GTK_CHECK_VERSION(3, 0, 0)
	fake_focus_in(main_window);
#endif
	return (XT_CB_PASSTHROUGH);
}

int
entry_key_cb(GtkEntry *w, GdkEventKey *e, struct tab *t)
{
	if (t == NULL) {
		show_oops(NULL, "entry_key_cb invalid parameters");
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_CMD, "entry_key_cb: keyval 0x%x mask 0x%x tab %d\n",
	    e->keyval, e->state, t->tab_id);

	hide_oops(t);

	if (e->keyval == GDK_Escape) {
		/* don't use focus_webview(t) because we want to type :cmds */
		gtk_widget_grab_focus(GTK_WIDGET(t->wv));
	}

	return (handle_keypress(t, e, 1));
}

struct command_entry *
history_prev(struct command_list *l, struct command_entry *at)
{
	if (at == NULL)
		at = TAILQ_LAST(l, command_list);
	else {
		at = TAILQ_PREV(at, command_list, entry);
		if (at == NULL)
			at = TAILQ_LAST(l, command_list);
	}

	return (at);
}

struct command_entry *
history_next(struct command_list *l, struct command_entry *at)
{
	if (at == NULL)
		at = TAILQ_FIRST(l);
	else {
		at = TAILQ_NEXT(at, entry);
		if (at == NULL)
			at = TAILQ_FIRST(l);
	}

	return (at);
}

int
cmd_keypress_cb(GtkEntry *w, GdkEventKey *e, struct tab *t)
{
	int			rv = XT_CB_HANDLED;
	const gchar		*c = gtk_entry_get_text(w);
	char			*s;

	if (t == NULL) {
		show_oops(NULL, "cmd_keypress_cb parameters");
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_CMD, "cmd_keypress_cb: keyval 0x%x mask 0x%x tab %d\n",
	    e->keyval, e->state, t->tab_id);

	/* sanity */
	if (c == NULL)
		e->keyval = GDK_Escape;
	else if (!(c[0] == ':' || c[0] == '/' || c[0] == '?' ||
	    c[0] == '.' || c[0] == ','))
		e->keyval = GDK_Escape;

	if (e->keyval != GDK_Tab && e->keyval != GDK_Shift_L &&
	    e->keyval != GDK_ISO_Left_Tab)
		cmd_status.index = -1;

	switch (e->keyval) {
	case GDK_Tab:
		if (c[0] == ':')
			cmd_complete(t, (char *)&c[1], 1);
		else if (c[0] == '.' || c[0] == ',')
			run_script(t, "hints.focusNextHint();");
		goto done;
	case GDK_ISO_Left_Tab:
		if (c[0] == ':')
			cmd_complete(t, (char *)&c[1], -1);
		else if (c[0] == '.' || c[0] == ',')
			run_script(t, "hints.focusPreviousHint();");
		goto done;
	case GDK_Down:
		if (c[0] == '?') {
			if ((search_at = history_next(&shl, search_at))) {
				search_at->line[0] = c[0];
				gtk_entry_set_text(w, search_at->line);
				gtk_editable_set_position(GTK_EDITABLE(w), -1);
			}
		} else if (c[0] == '/') {
			if ((search_at = history_prev(&shl, search_at))) {
				search_at->line[0] = c[0];
				gtk_entry_set_text(w, search_at->line);
				gtk_editable_set_position(GTK_EDITABLE(w), -1);
			}
		} else if (c[0] == ':') {
			if ((history_at = history_prev(&chl, history_at))) {
				history_at->line[0] = c[0];
				gtk_entry_set_text(w, history_at->line);
				gtk_editable_set_position(GTK_EDITABLE(w), -1);
			}
		}
		goto done;
	case GDK_Up:
		if (c[0] == '/') {
			if ((search_at = history_next(&shl, search_at))) {
				search_at->line[0] = c[0];
				gtk_entry_set_text(w, search_at->line);
				gtk_editable_set_position(GTK_EDITABLE(w), -1);
			}
		} else if (c[0] == '?') {
			if ((search_at = history_prev(&shl, search_at))) {
				search_at->line[0] = c[0];
				gtk_entry_set_text(w, search_at->line);
				gtk_editable_set_position(GTK_EDITABLE(w), -1);
			}
		} if (c[0] == ':') {
			if ((history_at = history_next(&chl, history_at))) {
				history_at->line[0] = c[0];
				gtk_entry_set_text(w, history_at->line);
				gtk_editable_set_position(GTK_EDITABLE(w), -1);
			}
		}
		goto done;
	case GDK_Home:
		if (c[0] == ':' || c[0] == '/' || c[0] == '?')
			gtk_editable_set_position(GTK_EDITABLE(w), 1);
		goto done;
	case GDK_BackSpace:
		if (!(!strcmp(c, ":") || !strcmp(c, "/") || !strcmp(c, "?") ||
		    !strcmp(c, ".") || !strcmp(c, ","))) {
			/* see if we are doing hinting and reset it */
			if (c[0] == '.' || c[0] == ',') {
				/* recreate hints */
				s = g_strdup_printf("hints.createHints('', "
				    "'%c', %d);", c[0] == '.' ? 'f' : 'F',
				    hinting_font_size);
				run_script(t, s);
				g_free(s);
			}
			break;
		}

		/* FALLTHROUGH */
	case GDK_Escape:
		hide_cmd(t);

		/* cancel search */
		if (c != NULL && (c[0] == '/' || c[0] == '?'))
			webkit_find_controller_search_finish(
			    webkit_web_view_get_find_controller(t->wv));

		/* no need to cancel hints */
		goto done;
	}

	rv = XT_CB_PASSTHROUGH;
done:
	return (rv);
}

static void
copy_primary_cb(GSimpleAction *a, GVariant *v, gpointer uri)
{
	gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_PRIMARY),
	    uri, -1);
}

static void
copy_uri_free(gpointer uri, GClosure *c)
{
	g_free(uri);
}

/* make the copy actions also set the primary selection */
gboolean
wv_popup_cb(WebKitWebView *wv, WebKitContextMenu *menu, GdkEvent *e,
    WebKitHitTestResult *hit, struct tab *t)
{
	GList			*l;
	GAction			*a;
	const gchar		*uri;

	/* the menu can download these, and webkit does not ask us then */
	user_uri_set(t, XT_UU_LINK, webkit_hit_test_result_get_link_uri(hit));
	user_uri_set(t, XT_UU_IMAGE,
	    webkit_hit_test_result_get_image_uri(hit));
	user_uri_set(t, XT_UU_MEDIA,
	    webkit_hit_test_result_get_media_uri(hit));

	for (l = webkit_context_menu_get_items(menu); l; l = l->next) {
		switch (webkit_context_menu_item_get_stock_action(l->data)) {
		case WEBKIT_CONTEXT_MENU_ACTION_COPY_LINK_TO_CLIPBOARD:
			uri = webkit_hit_test_result_get_link_uri(hit);
			break;
		case WEBKIT_CONTEXT_MENU_ACTION_COPY_IMAGE_URL_TO_CLIPBOARD:
			uri = webkit_hit_test_result_get_image_uri(hit);
			break;
		case WEBKIT_CONTEXT_MENU_ACTION_COPY_VIDEO_LINK_TO_CLIPBOARD:
		case WEBKIT_CONTEXT_MENU_ACTION_COPY_AUDIO_LINK_TO_CLIPBOARD:
			uri = webkit_hit_test_result_get_media_uri(hit);
			break;
		default:
			continue;
		}
		a = webkit_context_menu_item_get_gaction(l->data);
		if (a && uri)
			g_signal_connect_data(a, "activate",
			    G_CALLBACK(copy_primary_cb), g_strdup(uri),
			    copy_uri_free, 0);
	}

	return (FALSE);
}

/* deny location, camera, microphone and notifications */
gboolean
wv_permission_cb(WebKitWebView *wv, WebKitPermissionRequest *pr, struct tab *t)
{
	webkit_permission_request_deny(pr);
	return (TRUE);
}

void
cmd_popup_cb(GtkEntry *entry, GtkMenu *menu, struct tab *t)
{
	/* popup menu enabled */
	t->popup = 1;
}

int
cmd_focusout_cb(GtkWidget *w, GdkEventFocus *e, struct tab *t)
{
	if (t == NULL) {
		show_oops(NULL, "cmd_focusout_cb invalid parameters");
		return (XT_CB_PASSTHROUGH);
	}

	DNPRINTF(XT_D_CMD, "cmd_focusout_cb: tab %d popup %d\n",
	    t->tab_id, t->popup);

	/* if popup is enabled don't lose focus */
	if (t->popup) {
		t->popup = 0;
		return (XT_CB_PASSTHROUGH);
	}

	/* the window lost the focus, but the entry keeps it in the window */
	if (gtk_widget_is_focus(w))
		return (XT_CB_PASSTHROUGH);

	hide_cmd(t);
	hide_oops(t);
	disable_hints(t);

	return (XT_CB_PASSTHROUGH);
}

void
cmd_hide_cb(GtkWidget *w, struct tab *t)
{
	if (t == NULL) {
		show_oops(NULL, "%s: invalid parameters", __func__);
		return;
	}

	if (show_url == 0 || t->focus_wv)
		focus_webview(t);
	else
		gtk_widget_grab_focus(GTK_WIDGET(t->uri_entry));
}

void
cmd_activate_cb(GtkEntry *entry, struct tab *t)
{
	char			*s;
	const gchar		*c = gtk_entry_get_text(entry);

	if (t == NULL) {
		show_oops(NULL, "cmd_activate_cb invalid parameters");
		return;
	}

	DNPRINTF(XT_D_CMD, "cmd_activate_cb: tab %d %s\n", t->tab_id, c);

	/* sanity */
	if (c == NULL)
		goto done;
	else if (!(c[0] == ':' || c[0] == '/' || c[0] == '?' ||
	    c[0] == '.' || c[0] == ','))
		goto done;
	if (strlen(c) < 1)
		goto done;
	s = (char *)&c[1];

	if (c[0] == '/' || c[0] == '?') {
		/* see if there is a timer pending */
		if (t->search_id) {
			g_source_remove(t->search_id);
			t->search_id = 0;
			search_cb(t);
		}

		if (t->search_text) {
			g_free(t->search_text);
			t->search_text = NULL;
		}

		t->search_text = g_strdup(s);
		if (global_search)
			g_free(global_search);
		global_search = g_strdup(s);
		t->search_forward = c[0] == '/';

		history_add(&shl, search_file, s, &search_history_count);
	} else if (c[0] == '.' || c[0] == ',') {
		run_script(t, "hints.fire();");
		/* XXX history for link following? */
	} else if (c[0] == ':') {
		history_add(&chl, command_file, s, &cmd_history_count);
		/* can't call hide_cmd after cmd_execute */
		hide_cmd(t);
		cmd_execute(t, s);
		return;
	}

done:
	hide_cmd(t);
}

void
backward_cb(GtkWidget *w, struct tab *t)
{
	struct karg		a;

	if (t == NULL) {
		show_oops(NULL, "backward_cb invalid parameters");
		return;
	}

	DNPRINTF(XT_D_NAV, "backward_cb: tab %d\n", t->tab_id);

	a.i = XT_NAV_BACK;
	navaction(t, &a);
}

void
forward_cb(GtkWidget *w, struct tab *t)
{
	struct karg		a;

	if (t == NULL) {
		show_oops(NULL, "forward_cb invalid parameters");
		return;
	}

	DNPRINTF(XT_D_NAV, "forward_cb: tab %d\n", t->tab_id);

	a.i = XT_NAV_FORWARD;
	navaction(t, &a);
}

void
home_cb(GtkWidget *w, struct tab *t)
{
	if (t == NULL) {
		show_oops(NULL, "home_cb invalid parameters");
		return;
	}

	DNPRINTF(XT_D_NAV, "home_cb: tab %d\n", t->tab_id);

	load_uri(t, home);
}

void
stop_cb(GtkWidget *w, struct tab *t)
{
	if (t == NULL) {
		show_oops(NULL, "stop_cb invalid parameters");
		return;
	}

	DNPRINTF(XT_D_NAV, "stop_cb: tab %d\n", t->tab_id);

	webkit_web_view_stop_loading(t->wv);
	abort_favicon_download(t);
}

void
setup_webkit(struct tab *t)
{
	/*
	 * JavaScript itself stays on because hints, focus and scroll need it.
	 * apply_page_state() controls the scripts of the page.
	 */
	g_object_set(G_OBJECT(t->settings),
	    "default-charset", encoding,
	    "enable-javascript", TRUE,
	    "javascript-can-open-windows-automatically", js_auto_open_windows,
	    "enable-html5-database", FALSE,
	    "enable-developer-extras", TRUE,
	    "enable-back-forward-navigation-gestures", FALSE,
	    "zoom-text-only", FALSE,
	    "auto-load-images", auto_load_images,
	    (char *)NULL);
	setup_page_fonts(t);
	t->scripts = enable_scripts;
	apply_page_state(t, t->page_uri);
	wk2_set_insecure(t);
}

gboolean
update_statusbar_position(GtkAdjustment* adjustment, gpointer data)
{
	struct tab	*ti, *t = NULL;
	gdouble		view_size, value, max;
	gchar		*position;

	TAILQ_FOREACH(ti, &tabs, entry)
		if (ti->tab_id == gtk_notebook_get_current_page(notebook)) {
			t = ti;
			break;
		}

	if (t == NULL)
		return FALSE;

	view_size = gtk_adjustment_get_page_size(t->adjust_v);
	value = gtk_adjustment_get_value(t->adjust_v);
	max = gtk_adjustment_get_upper(t->adjust_v) - view_size;

	/* the page can report fractions of a pixel */
	if (max < 1.0)
		position = g_strdup("All");
	else if (value > max - 1.0)
		position = g_strdup("Bot");
	else if (value < 1.0)
		position = g_strdup("Top");
	else
		position = g_strdup_printf("%d%%", (int) ((value / max) * 100));

	if (t->sbe.position != NULL)
		gtk_label_set_text(GTK_LABEL(t->sbe.position), position);
	g_free(position);

	return (TRUE);
}

GtkWidget *
create_window(const gchar *name)
{
	GtkWidget		*w;

	w = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	if (window_maximize)
		gtk_window_maximize(GTK_WINDOW(w));
	else
		gtk_window_set_default_size(GTK_WINDOW(w), window_width, window_height);
	gtk_widget_set_name(w, name);
	gtk_window_set_wmclass(GTK_WINDOW(w), name, "Xombrero");

	return (w);
}

GtkWidget *
create_browser(struct tab *t)
{
	WebKitFindController	*fc;
	struct tab		*opener;

	if (t == NULL) {
		show_oops(NULL, "create_browser invalid parameters");
		return (NULL);
	}

	/* a WebKit2 view scrolls itself */
	wk2_webview_new(t, related_wv);

	/* the opener can write into the empty page of a popup */
	if (related_wv && (opener = wk2_find_tab(related_wv)) != NULL)
		t->page_uri = g_strdup(opener->page_uri);

	/* set defaults */
	t->stylesheet = g_strdup(stylesheet);
	t->load_images = auto_load_images;

	fc = webkit_web_view_get_find_controller(t->wv);
	g_signal_connect(fc, "found-text", G_CALLBACK(found_text_cb), t);
	g_signal_connect(fc, "failed-to-find-text", G_CALLBACK(find_failed_cb),
	    t);

	setup_webkit(t);
	setup_inspector(t);

	return (GTK_WIDGET(t->wv));
}

GtkWidget *
create_kiosk_toolbar(struct tab *t)
{
	GtkWidget		*toolbar = NULL;
	GtkBox			*b;

#if GTK_CHECK_VERSION(3, 0, 0)
	toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 1);
	gtk_widget_set_name(toolbar, "toolbar");
#else
	toolbar = gtk_hbox_new(FALSE, 1);
#endif

	b = GTK_BOX(toolbar);
	gtk_container_set_border_width(GTK_CONTAINER(toolbar), 0);

	/* backward button */
	t->backward = create_button("Back", "go-previous", 0);
	gtk_widget_set_sensitive(t->backward, FALSE);
	g_signal_connect(G_OBJECT(t->backward), "clicked",
	    G_CALLBACK(backward_cb), t);
	gtk_box_pack_start(b, t->backward, TRUE, TRUE, 0);

	/* forward button */
	t->forward = create_button("Forward", "go-next", 0);
	gtk_widget_set_sensitive(t->forward, FALSE);
	g_signal_connect(G_OBJECT(t->forward), "clicked",
	    G_CALLBACK(forward_cb), t);
	gtk_box_pack_start(b, t->forward, TRUE, TRUE, 0);

	/* home button */
	t->gohome = create_button("Home", "go-home", 0);
	gtk_widget_set_sensitive(t->gohome, true);
	g_signal_connect(G_OBJECT(t->gohome), "clicked",
	    G_CALLBACK(home_cb), t);
	gtk_box_pack_start(b, t->gohome, TRUE, TRUE, 0);

	/*
	 * Create widgets but don't use them. This is just so we don't get
	 * loads of errors when trying to do stuff with them.  Sink the floating
	 * reference here, and do a manual unreference when the tab is deleted.
	 */
	t->uri_entry = gtk_entry_new();
	g_object_ref_sink(G_OBJECT(t->uri_entry));
	g_signal_connect(G_OBJECT(t->uri_entry), "focus-in-event",
	    G_CALLBACK(entry_focus_cb), t);
	t->stop = create_button("Stop", "process-stop", 0);
	g_object_ref_sink(G_OBJECT(t->stop));
	t->js_toggle = create_button("JS-Toggle", enable_scripts ?
	    "media-playback-start" : "media-playback-pause", 0);
	g_object_ref_sink(G_OBJECT(t->js_toggle));

#if !GTK_CHECK_VERSION(3, 0, 0)
	t->default_style = gtk_rc_get_style(t->uri_entry);
#endif

	return (toolbar);
}

GtkWidget *
create_toolbar(struct tab *t)
{
	GtkWidget		*toolbar = NULL;
	GtkBox			*b;

	/*
	 * t->stop, t->js_toggle, and t->uri_entry are shared by the kiosk
	 * toolbar, but not shown or used.  We still create them there so we can
	 * avoid loads of warnings when trying to use them.  Instead, we sink
	 * the floating reference here, and do the final unreference when
	 * deleting the tab.
	 */

#if GTK_CHECK_VERSION(3, 0, 0)
	toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 1);
	gtk_widget_set_name(toolbar, "toolbar");
#else
	toolbar = gtk_hbox_new(FALSE, 1);
#endif

	b = GTK_BOX(toolbar);
	gtk_container_set_border_width(GTK_CONTAINER(toolbar), 0);

	/* backward button */
	t->backward = create_button("Back", "go-previous", 0);
	gtk_widget_set_sensitive(t->backward, FALSE);
	g_signal_connect(G_OBJECT(t->backward), "clicked",
	    G_CALLBACK(backward_cb), t);
	gtk_box_pack_start(b, t->backward, FALSE, FALSE, 0);

	/* forward button */
	t->forward = create_button("Forward", "go-next", 0);
	gtk_widget_set_sensitive(t->forward, FALSE);
	g_signal_connect(G_OBJECT(t->forward), "clicked",
	    G_CALLBACK(forward_cb), t);
	gtk_box_pack_start(b, t->forward, FALSE, FALSE, 0);

	/* stop button */
	t->stop = create_button("Stop", "process-stop", 0);
	g_object_ref_sink(G_OBJECT(t->stop));
	gtk_widget_set_sensitive(t->stop, FALSE);
	g_signal_connect(G_OBJECT(t->stop), "clicked", G_CALLBACK(stop_cb), t);
	gtk_box_pack_start(b, t->stop, FALSE, FALSE, 0);

	/* JS button */
	t->js_toggle = create_button("JS-Toggle", enable_scripts ?
	    "media-playback-start" : "media-playback-pause", 0);
	g_object_ref_sink(G_OBJECT(t->js_toggle));
	gtk_widget_set_sensitive(t->js_toggle, TRUE);
	g_signal_connect(G_OBJECT(t->js_toggle), "clicked",
	    G_CALLBACK(js_toggle_cb), t);
	gtk_box_pack_start(b, t->js_toggle, FALSE, FALSE, 0);

	/* toggle proxy button */
	t->proxy_toggle = create_button("Proxy-Toggle", http_proxy ?
	    "gtk-connect" : "gtk-disconnect", 0);
	/* override icons */
	if (http_proxy)
		button_set_file(t->proxy_toggle, "torenabled.ico");
	else
		button_set_file(t->proxy_toggle, "tordisabled.ico");
	gtk_widget_set_sensitive(t->proxy_toggle, TRUE);
	g_signal_connect(G_OBJECT(t->proxy_toggle), "clicked",
	    G_CALLBACK(proxy_toggle_cb), t);
	gtk_box_pack_start(b, t->proxy_toggle, FALSE, FALSE, 0);

	t->uri_entry = gtk_entry_new();
	g_object_ref_sink(G_OBJECT(t->uri_entry));
	g_signal_connect(G_OBJECT(t->uri_entry), "activate",
	    G_CALLBACK(activate_uri_entry_cb), t);
	g_signal_connect(G_OBJECT(t->uri_entry), "key-press-event",
	    G_CALLBACK(entry_key_cb), t);
	g_signal_connect(G_OBJECT(t->uri_entry), "focus-in-event",
	    G_CALLBACK(entry_focus_cb), t);
	g_signal_connect(G_OBJECT(t->uri_entry), "notify::is-focus",
	    G_CALLBACK(uri_entry_focus_cb), t);
	completion_add(t);
	gtk_box_pack_start(b, t->uri_entry, TRUE, TRUE, 0);

	/* search entry */
	t->search_entry = gtk_entry_new();
	gtk_entry_set_width_chars(GTK_ENTRY(t->search_entry), 30);
	g_signal_connect(G_OBJECT(t->search_entry), "activate",
	    G_CALLBACK(activate_search_entry_cb), t);
	g_signal_connect(G_OBJECT(t->search_entry), "key-press-event",
	    G_CALLBACK(entry_key_cb), t);
	g_signal_connect(G_OBJECT(t->search_entry), "focus-in-event",
	    G_CALLBACK(entry_focus_cb), t);
	gtk_box_pack_start(b, t->search_entry, FALSE, FALSE, 0);

#if !GTK_CHECK_VERSION(3, 0, 0)
	t->default_style = gtk_rc_get_style(t->uri_entry);
#endif

	return (toolbar);
}

GtkWidget *
create_buffers(struct tab *t)
{
	GtkCellRenderer		*renderer;
	GtkWidget		*view;

	view = gtk_tree_view_new();

	gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(view), FALSE);

	renderer = gtk_cell_renderer_text_new();
	gtk_tree_view_insert_column_with_attributes
	    (GTK_TREE_VIEW(view), -1, "Id", renderer, "text", COL_ID, (char *)NULL);

	renderer = gtk_cell_renderer_pixbuf_new();
	gtk_tree_view_insert_column_with_attributes
	    (GTK_TREE_VIEW(view), -1, "Favicon", renderer, "pixbuf", COL_FAVICON,
	    (char *)NULL);

	renderer = gtk_cell_renderer_text_new();
	gtk_tree_view_insert_column_with_attributes
	    (GTK_TREE_VIEW(view), -1, "Title", renderer, "text", COL_TITLE,
	    (char *)NULL);

	gtk_tree_view_set_model
	    (GTK_TREE_VIEW(view), GTK_TREE_MODEL(buffers_store));

	return (view);
}

void
row_activated_cb(GtkTreeView *view, GtkTreePath *path,
    GtkTreeViewColumn *col, struct tab *t)
{
	GtkTreeIter		iter;
	guint			id;

	gtk_widget_grab_focus(GTK_WIDGET(t->wv));

	if (gtk_tree_model_get_iter(GTK_TREE_MODEL(buffers_store), &iter,
	    path)) {
		gtk_tree_model_get
		    (GTK_TREE_MODEL(buffers_store), &iter, COL_ID, &id, -1);
		set_current_tab(id - 1);
	}

	hide_buffers(t);
}

/* after tab reordering/creation/removal */
void
recalc_tabs(void)
{
	struct tab		*t;

	TAILQ_FOREACH(t, &tabs, entry)
		t->tab_id = gtk_notebook_page_num(notebook, t->vbox);
}

void
update_statusbar_tabs(struct tab *t)
{
	int			tab_id, max_tab_id;
	char			s[16];

	if (t != NULL)
		tab_id = t->tab_id;
	else
		tab_id = gtk_notebook_get_current_page(notebook);

	max_tab_id = gtk_notebook_get_n_pages(notebook);
	snprintf(s, sizeof s, "%d/%d", tab_id + 1, max_tab_id);

	if (t == NULL)
		t = get_current_tab();

	if (t != NULL && t->sbe.tabs != NULL)
		gtk_label_set_text(GTK_LABEL(t->sbe.tabs), s);
}

/* after active tab change */
void
recolor_compact_tabs(void)
{
	struct tab		*t;
	int			curid = 0;
#if !GTK_CHECK_VERSION(3, 0, 0)
	GdkColor		color_active, color_inactive;

	gdk_color_parse(XT_COLOR_CT_ACTIVE, &color_active);
	gdk_color_parse(XT_COLOR_CT_INACTIVE, &color_inactive);
#endif
	curid = gtk_notebook_get_current_page(notebook);

	TAILQ_FOREACH(t, &tabs, entry) {
#if GTK_CHECK_VERSION(3, 0, 0)
		if (t->tab_id == curid)
			gtk_widget_set_name(t->tab_elems.label, XT_CSS_ACTIVE);
		else
			gtk_widget_set_name(t->tab_elems.label, "");
#else
		if (t->tab_id == curid)
			gtk_widget_modify_fg(t->tab_elems.label,
			    GTK_STATE_NORMAL, &color_active);
		else
			gtk_widget_modify_fg(t->tab_elems.label,
			    GTK_STATE_NORMAL, &color_inactive);
#endif
	}
}

void
set_current_tab(int page_num)
{
	buffercmd_abort(get_current_tab());
	gtk_notebook_set_current_page(notebook, page_num);
	recolor_compact_tabs();
	update_statusbar_tabs(NULL);
}

int
undo_close_tab_save(struct tab *t)
{
	const gchar		*uri;
	struct undo		*u1, *u2;

	if ((uri = get_uri(t)) == NULL)
		return (1);

	u1 = g_malloc0(sizeof(struct undo));
	u1->uri = g_strdup(uri);
	/* an about page has no history entry, so only keep its address */
	if (t->xtp_meaning == XT_XTP_TAB_MEANING_NORMAL)
		u1->state = webkit_web_view_get_session_state(t->wv);

	TAILQ_INSERT_HEAD(&undos, u1, entry);

	if (undo_count > XT_MAX_UNDO_CLOSE_TAB) {
		u2 = TAILQ_LAST(&undos, undo_tailq);
		TAILQ_REMOVE(&undos, u2, entry);
		g_free(u2->uri);
		if (u2->state)
			webkit_web_view_session_state_unref(u2->state);
		g_free(u2);
	} else
		undo_count++;

	return (0);
}

void
delete_tab(struct tab *t)
{
	struct karg		a;

	DNPRINTF(XT_D_TAB, "delete_tab: %p\n", t);

	if (t == NULL)
		return;

	TAILQ_REMOVE(&tabs, t, entry);
	buffercmd_abort(t);

	/* Halt all webkit activity. */
	abort_favicon_download(t);
	webkit_web_view_stop_loading(t->wv);

	/* Save the tab, so we can undo the close. */
	undo_close_tab_save(t);

	/* just in case */
	if (t->search_id)
		g_source_remove(t->search_id);

	/* session key */
	if (t->session_key)
		g_free(t->session_key);

	/* inspector */
	bzero(&a, sizeof a);
	a.i = XT_INS_CLOSE;
	inspector_cmd(t, &a);

	if (browser_mode == XT_BM_KIOSK) {
		gtk_widget_destroy(t->uri_entry);
		gtk_widget_destroy(t->stop);
		gtk_widget_destroy(t->js_toggle);
	}

	/* widgets not shown in the kiosk toolbar */
	gtk_widget_destroy(t->stop);
	g_object_unref(G_OBJECT(t->stop));
	gtk_widget_destroy(t->js_toggle);
	g_object_unref(G_OBJECT(t->js_toggle));
	gtk_widget_destroy(t->uri_entry);
	g_object_unref(G_OBJECT(t->uri_entry));

	if (t->completion)
		g_object_unref(G_OBJECT(t->completion));
	if (t->item)
		g_object_unref(t->item);

	/* a late signal must not see the freed tab */
	g_signal_handlers_disconnect_by_data(t->adjust_h, t);
	g_signal_handlers_disconnect_by_data(t->adjust_v, t);
	g_signal_handlers_disconnect_by_data(
	    webkit_web_view_get_find_controller(t->wv), t);
	g_signal_handlers_disconnect_by_data(t->wv, t);

	gtk_widget_destroy(t->tab_elems.eventbox);
	gtk_widget_destroy(t->vbox);

	g_object_unref(t->adjust_h);
	g_object_unref(t->adjust_v);
	wk2_forget_styles(t);
	g_object_unref(t->ucm);
	g_object_unref(t->settings);

	g_free(t->pem);
	g_free(t->stylesheet);
	g_free(t->tmp_uri);
	g_free(t->shown_uri);
	g_free(t->status);
	g_free(t->page_uri);
	g_free(t->user_load);
	g_free(t->click_load);
	g_free(t->user_uri[XT_UU_LINK]);
	g_free(t->user_uri[XT_UU_IMAGE]);
	g_free(t->user_uri[XT_UU_MEDIA]);
	g_free(t->js_page);
	g_ptr_array_free(t->js_seen, TRUE);
	g_free(t->uri_shown);
	g_free(t->search_text);
	g_free(t->about_cert_host);
	g_free(t);
	t = NULL;

	if (TAILQ_EMPTY(&tabs)) {
		if (browser_mode == XT_BM_KIOSK)
			create_new_tab(home, NULL, 1, -1);
		else
			create_new_tab(NULL, NULL, 1, -1);
	}

	/* recreate session */
	if (session_autosave) {
		bzero(&a, sizeof a);
		a.s = NULL;
		save_tabs(NULL, &a);
	}

	recalc_tabs();
	recolor_compact_tabs();
}

void
update_statusbar_zoom(struct tab *t)
{
	gdouble			zoom;
	char			s[16] = { '\0' };

	zoom = webkit_web_view_get_zoom_level(t->wv);
	if ((zoom <= 0.99 || zoom >= 1.01))
		snprintf(s, sizeof s, "%d%%", (int)(zoom * 100 + 0.5));
	if (t->sbe.zoom != NULL)
		gtk_label_set_text(GTK_LABEL(t->sbe.zoom), s);
}

void
setzoom_webkit(struct tab *t, int adjust)
{
#define XT_ZOOMPERCENT		0.04

	gdouble			zoom;

	if (t == NULL) {
		show_oops(NULL, "setzoom_webkit invalid parameters");
		return;
	}

	zoom = webkit_web_view_get_zoom_level(t->wv);
	if (adjust == XT_ZOOM_IN)
		zoom += XT_ZOOMPERCENT;
	else if (adjust == XT_ZOOM_OUT)
		zoom -= XT_ZOOMPERCENT;
	else if (adjust == XT_ZOOM_NORMAL)
		zoom = default_zoom_level;
	else if (adjust > 0)
		zoom = adjust / 100.0;
	else {
		show_oops(t, "setzoom_webkit invalid zoom value");
		return;
	}

	if (zoom < XT_ZOOMPERCENT)
		zoom = XT_ZOOMPERCENT;
	webkit_web_view_set_zoom_level(t->wv, zoom);
	update_statusbar_zoom(t);
}

gboolean
tab_clicked_cb(GtkWidget *widget, GdkEventButton *event, gpointer data)
{
	struct tab *t = (struct tab *) data;

	DNPRINTF(XT_D_TAB, "tab_clicked_cb: tab: %d\n", t->tab_id);

	switch (event->button) {
	case 1:
		set_current_tab(t->tab_id);
		break;
	case 2:
		delete_tab(t);
		break;
	}

	return TRUE;
}

void
append_tab(struct tab *t)
{
	if (t == NULL)
		return;

	TAILQ_INSERT_TAIL(&tabs, t, entry);
	t->tab_id = gtk_notebook_append_page(notebook, t->vbox, t->tab_content);
}

GtkWidget *
create_sbe(void)
{
	GtkWidget		*sbe;

	sbe = gtk_label_new(NULL);
	gtk_widget_set_can_focus(GTK_WIDGET(sbe), FALSE);
	modify_font(GTK_WIDGET(sbe), statusbar_font);
	return (sbe);
}

int
statusbar_create(struct tab *t)
{
	GtkWidget		*box;	/* container for statusbar elems */
	GtkWidget		*sep;
	GtkBox			*b;
	char			*p;
#if !GTK_CHECK_VERSION(3, 0, 0)
	GdkColor		color;
#endif

	if (t == NULL) {
		DPRINTF("%s: invalid parameters", __func__);
		return (1);
	}

#if GTK_CHECK_VERSION(3, 0, 0)
	t->statusbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_name(GTK_WIDGET(t->statusbar), "statusbar");
#else
	t->statusbar = gtk_hbox_new(FALSE, 0);
	box = gtk_hbox_new(FALSE, 0);
#endif
	t->sbe.ebox = gtk_event_box_new();

	gtk_widget_set_can_focus(GTK_WIDGET(t->statusbar), FALSE);
	gtk_widget_set_can_focus(GTK_WIDGET(t->sbe.ebox), FALSE);
	gtk_widget_set_can_focus(GTK_WIDGET(box), FALSE);

	gtk_box_set_spacing(GTK_BOX(box), 10);
	gtk_box_pack_start(GTK_BOX(t->statusbar), t->sbe.ebox, TRUE, TRUE, 0);
	gtk_container_add(GTK_CONTAINER(t->sbe.ebox), box);

	t->sbe.uri = gtk_entry_new();
	gtk_widget_set_can_focus(GTK_WIDGET(t->sbe.uri), FALSE);
	modify_font(GTK_WIDGET(t->sbe.uri), statusbar_font);
#if !GTK_CHECK_VERSION(3, 0, 0)
	gtk_entry_set_inner_border(GTK_ENTRY(t->sbe.uri), NULL);
	gtk_entry_set_has_frame(GTK_ENTRY(t->sbe.uri), FALSE);
#endif	

#if GTK_CHECK_VERSION(3, 0, 0)
	statusbar_modify_attr(t, XT_CSS_NORMAL);
#else
	statusbar_modify_attr(t, XT_COLOR_WHITE, XT_COLOR_BLACK);
#endif

	b = GTK_BOX(box);
	gtk_box_pack_start(b, t->sbe.uri, TRUE, TRUE, 0);

	for (p = statusbar_elems; *p != '\0'; p++) {
		switch (*p) {
		case '|':
#if GTK_CHECK_VERSION(3, 0, 0)
			sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
#else
			sep = gtk_vseparator_new();
			gdk_color_parse(XT_COLOR_SB_SEPARATOR, &color);
			gtk_widget_modify_bg(sep, GTK_STATE_NORMAL, &color);
#endif
			gtk_box_pack_start(b, sep, FALSE, FALSE, 0);
			break;
		case 'P':
			if (t->sbe.position == NULL) {
				t->sbe.position = create_sbe();
				gtk_box_pack_start(b, t->sbe.position, FALSE,
				    FALSE, 0);
			}
			break;
		case 'B':
			if (t->sbe.buffercmd == NULL) {
				t->sbe.buffercmd = create_sbe();
				gtk_box_pack_start(b, t->sbe.buffercmd, FALSE,
				    FALSE, 0);
			}
			break;
		case 'Z':
			if (t->sbe.zoom == NULL) {
				t->sbe.zoom = create_sbe();
				gtk_box_pack_start(b, t->sbe.zoom, FALSE, FALSE,
				    0);
			}
			break;
		case 'T':
			if (t->sbe.tabs == NULL) {
				t->sbe.tabs = create_sbe();
				gtk_box_pack_start(b, t->sbe.tabs, FALSE, FALSE,
				    0);
			}
			break;
		case 'p':
			if (t->sbe.proxy == NULL) {
				t->sbe.proxy = create_sbe();
				gtk_box_pack_start(b, t->sbe.proxy, FALSE,
				    FALSE, 0);
				if (http_proxy)
					gtk_label_set_text(
					    GTK_LABEL(t->sbe.proxy), "proxy");
			}
			break;
		case 'A':
			if (t->sbe.adblock == NULL) {
				t->sbe.adblock = create_sbe();
				gtk_box_pack_start(b, t->sbe.adblock, FALSE,
				    FALSE, 0);
			}
			break;
		default:
			warnx("illegal flag \"%c\" in statusbar_elems\n", *p);
			break;
		}
	}

	gtk_box_pack_end(GTK_BOX(t->vbox), t->statusbar, FALSE, FALSE, 0);

	return (0);
}

static GtkWidget *
get_tab_elem(struct tab *t, char elem)
{
	switch (elem) {
	case 'C':
		return (t->close);
	case 'F':
		return (t->favicon);
	case 'S':
		return (t->spinner);
	default:
		return (t->label);
	}
}

/* show the elements of a normal tab in the order of tab_elems */
void
pack_tab_elems(struct tab *t)
{
	GtkBox			*b = GTK_BOX(t->tab_content);
	GtkWidget		*w;
	const char		*p;
	gboolean		loading;
	int			after = 0;

	g_object_get(G_OBJECT(t->spinner), "active", &loading, (char *)NULL);

	for (p = "CFST"; *p != '\0'; p++) {
		w = get_tab_elem(t, *p);
		gtk_widget_set_no_show_all(w,
		    strchr(normal_tab_elems, *p) == NULL);
		gtk_widget_hide(w);
	}
	for (p = normal_tab_elems; *p != '\0'; p++) {
		w = get_tab_elem(t, *p);
		gtk_box_set_child_packing(b, w, FALSE, FALSE, 0,
		    after ? GTK_PACK_END : GTK_PACK_START);
		/* on the right side, the first child is the last element */
		gtk_box_reorder_child(b, w, after ? 0 : -1);
		if (w == t->label)
			after = 1;
	}
	gtk_widget_show_all(t->tab_content);
	if (!loading)
		gtk_widget_hide(t->spinner);
}

struct tab *
create_new_tab(const char *title, struct undo *u, int focus, int position)
{
	static unsigned int		mark;
	struct tab			*t;
	int				load = 1, id;
	GtkWidget			*b;
	WebKitBackForwardListItem	*item;
	char				*sv[3], *label;
#if !GTK_CHECK_VERSION(3, 0, 0)
	GdkColor			color;
#endif

	DNPRINTF(XT_D_TAB, "create_new_tab: title %s focus %d\n", title, focus);

	if (tabless && !TAILQ_EMPTY(&tabs)) {
		if (u && u->state) {
			webkit_web_view_session_state_unref(u->state);
			u->state = NULL;
		}
		if (single_instance) {
			DNPRINTF(XT_D_TAB,
			    "create_new_tab: new tab rejected\n");
			return (NULL);
		}
		sv[0] = start_argv[0];
		sv[1] = (char *)title;
		sv[2] = (char *)NULL;
		if (!spawn_program(sv, 0, NULL, NULL))
			show_oops(NULL, "%s: could not spawn process",
			    __func__);
		return (NULL);
	}

	t = g_malloc0(sizeof *t);
	t->key_mark = XT_KEY_MARK + mark++ % (G_MAXINT8 - XT_KEY_MARK + 1);

	if (title == NULL) {
		title = "(untitled)";
		load = 0;
	}

#if GTK_CHECK_VERSION(3, 0, 0)
	t->vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_name(t->vbox, "vbox");
#else
	t->vbox = gtk_vbox_new(FALSE, 0);
	b = gtk_hbox_new(FALSE, 0);
#endif
	gtk_widget_set_can_focus(t->vbox, FALSE);

	/* label + button for tab */
	t->tab_content = b;
	gtk_widget_set_can_focus(t->tab_content, FALSE);

	t->spinner = gtk_spinner_new();
	t->favicon = gtk_image_new();
	gtk_widget_set_size_request(t->favicon, 16, 16);
	label = new_tab_label(title);
	t->label = gtk_label_new(label);
	t->close = create_button("Close", "window-close", 1);
	gtk_label_set_max_width_chars(GTK_LABEL(t->label), 20);
	gtk_label_set_ellipsize(GTK_LABEL(t->label), PANGO_ELLIPSIZE_END);
	gtk_label_set_line_wrap(GTK_LABEL(t->label), FALSE);
	gtk_widget_set_size_request(t->tab_content, 130, 0);

	/*
	 * this is a total hack and most likely breaks with other styles but
	 * is necessary so the text doesn't bounce around when the spinner is
	 * shown/hidden
	 */
#if GTK_CHECK_VERSION(3, 0, 0)
	gtk_widget_set_size_request(t->label, 95, 0);
#else
	gtk_widget_set_size_request(t->label, 100, 0);
#endif

	gtk_container_add(GTK_CONTAINER(b), t->close);
	gtk_container_add(GTK_CONTAINER(b), t->label);
	gtk_container_add(GTK_CONTAINER(b), t->spinner);
	gtk_container_add(GTK_CONTAINER(b), t->favicon);
	pack_tab_elems(t);

	/* toolbar */
	if (browser_mode == XT_BM_KIOSK) {
		t->toolbar = create_kiosk_toolbar(t);
		gtk_box_pack_start(GTK_BOX(t->vbox), t->toolbar, FALSE, FALSE,
		    0);
	} else {
		t->toolbar = create_toolbar(t);
		gtk_box_pack_start(GTK_BOX(t->vbox), t->toolbar, FALSE, FALSE,
		    0);
	}

	/* marks */
	marks_clear(t);

	/* browser */
	t->browser_win = create_browser(t);
	if (plugin_controls()) {
		gtk_widget_set_sensitive(t->toolbar, FALSE);
		gtk_widget_set_sensitive(t->tab_content, FALSE);
	}
	if (plugin && plugin->view)
		plugin->view(t->wv);
	set_scrollbar_visibility(t, show_scrollbars);
	gtk_box_pack_start(GTK_BOX(t->vbox), t->browser_win, TRUE, TRUE, 0);

	/* oops message for user feedback */
	t->oops = gtk_entry_new();
	gtk_entry_set_inner_border(GTK_ENTRY(t->oops), NULL);
	gtk_entry_set_has_frame(GTK_ENTRY(t->oops), FALSE);
	gtk_widget_set_can_focus(GTK_WIDGET(t->oops), FALSE);
#if GTK_CHECK_VERSION(3, 0, 0)
	gtk_widget_set_name(t->oops, XT_CSS_RED);
#else
	gdk_color_parse(XT_COLOR_RED, &color);
	gtk_widget_modify_base(t->oops, GTK_STATE_NORMAL, &color);
#endif
	gtk_box_pack_end(GTK_BOX(t->vbox), t->oops, FALSE, FALSE, 0);
	modify_font(GTK_WIDGET(t->oops), oops_font);

	/* command entry */
	t->cmd = gtk_entry_new();
	g_signal_connect(G_OBJECT(t->cmd), "focus-in-event",
	    G_CALLBACK(entry_focus_cb), t);
	gtk_entry_set_inner_border(GTK_ENTRY(t->cmd), NULL);
	gtk_entry_set_has_frame(GTK_ENTRY(t->cmd), FALSE);
	gtk_box_pack_end(GTK_BOX(t->vbox), t->cmd, FALSE, FALSE, 0);
	modify_font(GTK_WIDGET(t->cmd), cmd_font);

	/* status bar */
	statusbar_create(t);

	/* buffer list */
	t->buffers = create_buffers(t);
	gtk_box_pack_end(GTK_BOX(t->vbox), t->buffers, FALSE, FALSE, 0);

	/* xtp meaning is normal by default */
	set_normal_tab_meaning(t);

	/* set empty favicon */
	xt_icon_from_name(t, "text-html");

	/* and show it all */
	gtk_widget_show_all(b);
	gtk_widget_show_all(t->vbox);

	if (!fancy_bar) {
		gtk_widget_hide(t->backward);
		gtk_widget_hide(t->forward);
		gtk_widget_hide(t->stop);
		gtk_widget_hide(t->js_toggle);
	}
	if (!fancy_bar || (search_string == NULL || strlen(search_string) == 0))
		gtk_widget_hide(t->search_entry);
	if (http_proxy == NULL && http_proxy_save == NULL)
		gtk_widget_hide(t->proxy_toggle);

	/* compact tab bar */
	t->tab_elems.label = gtk_label_new(label);
	g_free(label);
	t->tab_elems.favicon = gtk_image_new();

	t->tab_elems.eventbox = gtk_event_box_new();
	gtk_widget_set_name(t->tab_elems.eventbox, "compact_tab");
#if GTK_CHECK_VERSION(3, 0, 0)
	t->tab_elems.box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

	gtk_label_set_ellipsize(GTK_LABEL(t->tab_elems.label),
	    PANGO_ELLIPSIZE_END);
	gtk_widget_override_font(t->tab_elems.label, tabbar_font);
	gtk_widget_set_halign(t->tab_elems.label, GTK_ALIGN_START);
	gtk_widget_set_valign(t->tab_elems.label, GTK_ALIGN_START);
#else
	t->tab_elems.box = gtk_hbox_new(FALSE, 0);

	gtk_label_set_width_chars(GTK_LABEL(t->tab_elems.label), 1);
	gtk_misc_set_alignment(GTK_MISC(t->tab_elems.label), 0.0, 0.0);
	gtk_misc_set_padding(GTK_MISC(t->tab_elems.label), 4.0, 4.0);
	modify_font(GTK_WIDGET(t->tab_elems.label), tabbar_font);

	gdk_color_parse(XT_COLOR_CT_BACKGROUND, &color);
	gtk_widget_modify_bg(t->tab_elems.eventbox, GTK_STATE_NORMAL, &color);
	gdk_color_parse(XT_COLOR_CT_INACTIVE, &color);
	gtk_widget_modify_fg(t->tab_elems.label, GTK_STATE_NORMAL, &color);
#endif

	gtk_box_pack_start(GTK_BOX(t->tab_elems.box), t->tab_elems.favicon, FALSE,
	    FALSE, 0);
	gtk_box_pack_start(GTK_BOX(t->tab_elems.box), t->tab_elems.label, TRUE,
	    TRUE, 0);
	gtk_container_add(GTK_CONTAINER(t->tab_elems.eventbox),
	    t->tab_elems.box);

	gtk_box_pack_start(GTK_BOX(tab_bar_box), t->tab_elems.eventbox, TRUE,
	    TRUE, 0);
	gtk_widget_show_all(t->tab_elems.eventbox);

	if (append_next == 0 || gtk_notebook_get_n_pages(notebook) == 0)
		append_tab(t);
	else {
		id = position >= 0 ? position :
		    gtk_notebook_get_current_page(notebook) + 1;
		if (id > gtk_notebook_get_n_pages(notebook))
			append_tab(t);
		else {
			TAILQ_INSERT_TAIL(&tabs, t, entry);
			gtk_notebook_insert_page(notebook, t->vbox, t->tab_content,
			    id);
			gtk_box_reorder_child(GTK_BOX(tab_bar_box),
			    t->tab_elems.eventbox, id);
			recalc_tabs();
		}
	}

	/* turn spinner off if we are a new tab without uri */
	if (!load) {
		gtk_spinner_stop(GTK_SPINNER(t->spinner));
		gtk_widget_hide(t->spinner);
	}
	/* make notebook tabs reorderable */
	gtk_notebook_set_tab_reorderable(notebook, t->vbox, TRUE);

	/* compact tabs clickable */
	g_signal_connect(G_OBJECT(t->tab_elems.eventbox),
	    "button_press_event", G_CALLBACK(tab_clicked_cb), t);

	g_object_connect(G_OBJECT(t->cmd),
	    "signal::event", G_CALLBACK(user_event_cb), t,
	    "signal::button-release-event", G_CALLBACK(cmd_keyrelease_cb), t,
	    "signal::key-press-event", G_CALLBACK(cmd_keypress_cb), t,
	    "signal::key-release-event", G_CALLBACK(cmd_keyrelease_cb), t,
	    "signal::focus-out-event", G_CALLBACK(cmd_focusout_cb), t,
	    "signal::activate", G_CALLBACK(cmd_activate_cb), t,
	    "signal::populate-popup", G_CALLBACK(cmd_popup_cb), t,
	    "signal::hide", G_CALLBACK(cmd_hide_cb), t,
	    (char *)NULL);

	/* reuse wv_button_cb to hide oops */
	g_object_connect(G_OBJECT(t->oops),
	    "signal::button_press_event", G_CALLBACK(wv_button_cb), t,
	    (char *)NULL);

	g_signal_connect(t->buffers,
	    "row-activated", G_CALLBACK(row_activated_cb), t);
	g_object_connect(G_OBJECT(t->buffers),
	    "signal::key-press-event", G_CALLBACK(wv_keypress_cb), t, (char *)NULL);

	g_object_connect(G_OBJECT(t->wv),
	    "signal::event", G_CALLBACK(user_event_cb), t,
	    "signal::key-press-event", G_CALLBACK(wv_keypress_cb), t,
	    "signal::mouse-target-changed", G_CALLBACK(mouse_target_cb), t,
	    "signal::decide-policy", G_CALLBACK(decide_policy_cb), t,
	    "signal::create", G_CALLBACK(webview_cwv_cb), t,
	    "signal::close", G_CALLBACK(webview_closewv_cb), t,
	    "signal::load-changed", G_CALLBACK(load_changed_cb), t,
	    "signal::load-failed", G_CALLBACK(load_failed_cb), t,
	    "signal::load-failed-with-tls-errors",
	    G_CALLBACK(wk2_tls_failed_cb), t,
	    "signal::web-process-terminated", G_CALLBACK(web_process_cb), t,
	    "signal::notify::favicon", G_CALLBACK(notify_favicon_cb), t,
	    "signal::button_press_event", G_CALLBACK(wv_button_cb), t,
	    "signal::button_release_event", G_CALLBACK(wv_release_button_cb), t,
	    "signal::context-menu", G_CALLBACK(wv_popup_cb), t,
	    "signal::permission-request", G_CALLBACK(wv_permission_cb), t,
	    (char *)NULL);
	g_signal_connect(t->wv,
	    "notify::title", G_CALLBACK(notify_title_cb), t);
	t->progress_handle = g_signal_connect(t->wv,
	    "notify::estimated-load-progress", G_CALLBACK(webview_progress_changed_cb), t);

	/* hijack the unused keys as if we were the browser */
	//g_object_connect(G_OBJECT(t->toolbar),
	//    "signal-after::key-press-event", G_CALLBACK(wv_keypress_after_cb), t,
	//    (char *)NULL);

	g_signal_connect(G_OBJECT(t->close), "clicked",
	    G_CALLBACK(tab_close_cb), t);

	/* setup history */
	t->bfl = webkit_web_view_get_back_forward_list(t->wv);
	/* restore the tab's history */
	if (u && u->state) {
		webkit_web_view_restore_session_state(t->wv, u->state);
		webkit_web_view_session_state_unref(u->state);
		u->state = NULL;
		item = webkit_back_forward_list_get_current_item(t->bfl);
		if (item) {
			webkit_web_view_go_to_back_forward_list_item(t->wv, item);
			load = 0;
		}
	}

	/* check and show url and statusbar */
	url_set_visibility();
	statusbar_set_visibility();

	if (focus) {
		set_current_tab(t->tab_id);
		DNPRINTF(XT_D_TAB, "create_new_tab: going to tab: %d\n",
		    t->tab_id);

		if (load) {
			uri_entry_set(t, title);
			/* the next key is for the page, not for the toolbar */
			focus_webview(t);
			load_uri(t, title);
		} else {
			if (show_url == 1)
				gtk_widget_grab_focus(GTK_WIDGET(t->uri_entry));
			else
				focus_webview(t);
		}
	} else if (load)
		load_uri(t, title);

	if (userstyle_global)
		apply_style(t);

	recolor_compact_tabs();
	setzoom_webkit(t, XT_ZOOM_NORMAL);
	return (t);
}

void
notebook_switchpage_cb(GtkNotebook *nb, GtkWidget *nbp, guint pn,
    gpointer *udata)
{
	struct tab		*t;
	const gchar		*uri;

	DNPRINTF(XT_D_TAB, "notebook_switchpage_cb: tab: %d\n", pn);

	if (gtk_notebook_get_current_page(notebook) == -1)
		recalc_tabs();

	TAILQ_FOREACH(t, &tabs, entry) {
		if (t->tab_id == pn) {
			DNPRINTF(XT_D_TAB, "notebook_switchpage_cb: going to "
			    "%d\n", pn);

			uri = get_title(t, TRUE);
			gtk_window_set_title(GTK_WINDOW(main_window), uri);
			wk2_show_styles(t);

			hide_cmd(t);
			hide_oops(t);
			hide_buffers(t);

			if (t->focus_wv) {
				/* can't use focus_webview here */
				gtk_widget_grab_focus(GTK_WIDGET(t->wv));
			}
			update_statusbar_tabs(t);
			break;
		}
	}
}

void
notebook_pagereordered_cb(GtkNotebook *nb, GtkWidget *nbp, guint pn,
    gpointer *udata)
{
	struct tab		*t = NULL, *tt;

	recalc_tabs();

	TAILQ_FOREACH(tt, &tabs, entry)
		if (tt->tab_id == pn) {
			t = tt;
			break;
		}
	if (t == NULL)
		return;
	DNPRINTF(XT_D_TAB, "page_reordered_cb: tab: %d\n", t->tab_id);

	gtk_box_reorder_child(GTK_BOX(tab_bar_box), t->tab_elems.eventbox,
	    t->tab_id);

	update_statusbar_tabs(t);
}

void
menuitem_response(struct tab *t)
{
	gtk_notebook_set_current_page(notebook, t->tab_id);
}

int
destroy_menu(GtkMenuShell *m, void *notused)
{
	gtk_widget_destroy(GTK_WIDGET(m));
	g_object_unref(G_OBJECT(m));
	return (XT_CB_PASSTHROUGH);
}

gboolean
arrow_cb(GtkWidget *w, GdkEventButton *event, gpointer user_data)
{
	GtkWidget		*menu = NULL, *menu_items;
	GdkEventButton		*bevent;
	struct tab		**stabs = NULL;
	int			i, num_tabs;
	const gchar		*uri;

	if (event->type == GDK_BUTTON_PRESS) {
		bevent = (GdkEventButton *) event;
		menu = gtk_menu_new();
		g_object_ref_sink(G_OBJECT(menu));

		num_tabs = sort_tabs_by_page_num(&stabs);
		for (i = 0; i < num_tabs; ++i) {
			if (stabs[i] == NULL)
				continue;
			if ((uri = get_uri(stabs[i])) == NULL)
				/* XXX make sure there is something to print */
				/* XXX add gui pages in here to look purdy */
				uri = "(untitled)";
			menu_items = gtk_menu_item_new_with_label(uri);
			gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_items);
			gtk_widget_show(menu_items);

			g_signal_connect_swapped(menu_items,
			    "activate", G_CALLBACK(menuitem_response),
			    (gpointer)stabs[i]);
		}
		g_free(stabs);

		/* the window can be on a different display than the default */
		gtk_menu_set_screen(GTK_MENU(menu), gtk_widget_get_screen(w));
		gtk_menu_popup(GTK_MENU(menu), NULL, NULL, NULL, NULL,
		    bevent->button, bevent->time);

		g_object_connect(G_OBJECT(menu),
		    "signal::selection-done", G_CALLBACK(destroy_menu), NULL,
		    (char *)NULL);

		return (TRUE /* eat event */);
	}

	return (FALSE /* propagate */);
}

int
icon_size_map(int iconsz)
{
	if (iconsz <= GTK_ICON_SIZE_INVALID ||
	    iconsz > GTK_ICON_SIZE_DIALOG)
		return (GTK_ICON_SIZE_SMALL_TOOLBAR);

	return (iconsz);
}

GtkWidget *
create_button(const char *name, const char *icon_name, int size)
{
	GtkWidget		*button, *image;
	int			gtk_icon_size;
#if !GTK_CHECK_VERSION(3, 0, 0)
	gchar			*newstyle;
#endif

#if !GTK_CHECK_VERSION(3, 0, 0)
	newstyle = g_strdup_printf(
	    "style \"%s-style\"\n"
	    "{\n"
	    "  GtkWidget::focus-padding = 0\n"
	    "  GtkWidget::focus-line-width = 0\n"
	    "  xthickness = 0\n"
	    "  ythickness = 0\n"
	    "}\n"
	    "widget \"*.%s\" style \"%s-style\"", name, name, name);
	gtk_rc_parse_string(newstyle);
	g_free(newstyle);
#endif
	button = gtk_button_new();
	gtk_widget_set_can_focus(button, FALSE);
	gtk_button_set_focus_on_click(GTK_BUTTON(button), FALSE);
	gtk_icon_size = icon_size_map(size ? size : icon_size);

	image = gtk_image_new_from_icon_name(icon_name, gtk_icon_size);
	gtk_container_set_border_width(GTK_CONTAINER(button), 0);
	gtk_button_set_image(GTK_BUTTON(button), GTK_WIDGET(image));
	gtk_widget_set_name(button, name);
	gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);

	return (button);
}

void
button_set_file(GtkWidget *button, char *filename)
{
	GtkWidget		*image;
	char			file[PATH_MAX];

	snprintf(file, sizeof file, "%s" PS "%s", resource_dir, filename);
	image = gtk_image_new_from_file(file);
	gtk_button_set_image(GTK_BUTTON(button), image);
}

void
button_set_icon_name(GtkWidget *button, char *icon_name)
{
	GtkWidget		*image = NULL;

	image = gtk_image_new_from_icon_name(icon_name,
	    icon_size_map(icon_size));
	gtk_button_set_image(GTK_BUTTON(button), image);
}

static gboolean
main_window_delete_cb(GtkWidget *w, GdkEvent *e, gpointer data)
{
	/* quit() ends the main loop */
	quit(NULL, NULL);
	return (TRUE);
}

void
create_canvas(void)
{
	GtkWidget		*vbox;
	GList			*l = NULL;
	GdkPixbuf		*pb;
	char			file[PATH_MAX];
	int			i;
#if !GTK_CHECK_VERSION(3, 0, 0)
	GdkColor		color;
#endif

#if GTK_CHECK_VERSION(3, 0, 0)
	vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
	vbox = gtk_vbox_new(FALSE, 0);
#endif
	gtk_box_set_spacing(GTK_BOX(vbox), 0);
	gtk_widget_set_can_focus(vbox, FALSE);
	notebook = GTK_NOTEBOOK(gtk_notebook_new());
#if !GTK_CHECK_VERSION(3, 0, 0)
	/* XXX seems to be needed with gtk+2 */
	g_object_set(G_OBJECT(notebook), "tab-border", 0, NULL);
#endif
	gtk_notebook_set_scrollable(notebook, TRUE);
	gtk_notebook_set_show_border(notebook, FALSE);
	gtk_widget_set_can_focus(GTK_WIDGET(notebook), FALSE);

	abtn = gtk_button_new();
	gtk_widget_set_can_focus(abtn, FALSE);
	arrow = gtk_image_new_from_icon_name("pan-down-symbolic",
	    icon_size_map(icon_size));
	gtk_widget_set_name(abtn, "Arrow");
	gtk_button_set_image(GTK_BUTTON(abtn), arrow);
	gtk_widget_set_size_request(abtn, -1, 20);

#if GTK_CHECK_VERSION(2, 20, 0)
	gtk_notebook_set_action_widget(notebook, abtn, GTK_PACK_END);
#endif
	/* compact tab bar */
	tab_bar = gtk_event_box_new();
#if GTK_CHECK_VERSION(3, 0, 0)
	gtk_widget_set_name(tab_bar, "tab_bar");
	tab_bar_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
	gdk_color_parse(XT_COLOR_CT_SEPARATOR, &color);
	gtk_widget_modify_bg(tab_bar, GTK_STATE_NORMAL, &color);
	tab_bar_box = gtk_hbox_new(TRUE, 0);
#endif
	gtk_container_add(GTK_CONTAINER(tab_bar), tab_bar_box);
	gtk_box_set_homogeneous(GTK_BOX(tab_bar_box), TRUE);
	gtk_box_set_spacing(GTK_BOX(tab_bar_box), 2);

	gtk_box_pack_start(GTK_BOX(vbox), tab_bar, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), GTK_WIDGET(notebook), TRUE, TRUE, 0);

	g_object_connect(G_OBJECT(notebook),
	    "signal::switch-page", G_CALLBACK(notebook_switchpage_cb), NULL,
	    (char *)NULL);
	g_object_connect(G_OBJECT(notebook),
	    "signal::page-reordered", G_CALLBACK(notebook_pagereordered_cb),
	    NULL, (char *)NULL);
	g_signal_connect(G_OBJECT(abtn), "button_press_event",
	    G_CALLBACK(arrow_cb), NULL);

	/* the user can't select or move a tab, also not with a key of gtk */
	if (plugin_controls()) {
		gtk_widget_set_sensitive(tab_bar, FALSE);
		gtk_widget_set_sensitive(abtn, FALSE);
		g_signal_connect(notebook, "button-press-event",
		    G_CALLBACK(gtk_true), NULL);
		g_signal_connect(notebook, "key-press-event",
		    G_CALLBACK(gtk_true), NULL);
	}

	main_window = create_window("xombrero");
	if (plugin && plugin->window)
		plugin->window(main_window);
	gtk_container_add(GTK_CONTAINER(main_window), vbox);
	g_signal_connect(G_OBJECT(main_window), "delete_event",
	    G_CALLBACK(main_window_delete_cb), NULL);
	g_signal_connect(G_OBJECT(main_window), "key-press-event",
	    G_CALLBACK(main_window_key_cb), NULL);
#if GTK_CHECK_VERSION(3, 0, 0)
	gtk_window_set_has_resize_grip(GTK_WINDOW(main_window), FALSE);
#endif

	/* icons */
	for (i = 0; i < LENGTH(icons); i++) {
		snprintf(file, sizeof file, "%s" PS "%s", resource_dir, icons[i]);
		pb = gdk_pixbuf_new_from_file(file, NULL);
		l = g_list_append(l, pb);
	}
	gtk_window_set_default_icon_list(l);

	for (; l; l = l->next)
		g_object_unref(G_OBJECT(l->data));

	gtk_widget_show_all(abtn);
	gtk_widget_show_all(main_window);
	notebook_tab_set_visibility();
}

#ifndef XT_SOCKET_DISABLE
int
send_cmd_to_socket(char *cmd)
{
	int			s, len, rv = 1;
	struct sockaddr_un	sa;

	if ((s = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
		warnx("%s: socket", __func__);
		return (rv);
	}

	sa.sun_family = AF_UNIX;
	snprintf(sa.sun_path, sizeof(sa.sun_path), "%s" PS "%s",
	    work_dir, XT_SOCKET_FILE);
	len = SUN_LEN(&sa);

	if (connect(s, (struct sockaddr *)&sa, len) == -1) {
		warnx("%s: connect", __func__);
		goto done;
	}

	if (send(s, cmd, strlen(cmd) + 1, 0) == -1) {
		warnx("%s: send", __func__);
		goto done;
	}

	rv = 0;
done:
	close(s);
	return (rv);
}

gboolean
socket_watcher(GIOChannel *source, GIOCondition condition, gpointer data)
{
	int			s;
	ssize_t			n;
	size_t			len = 0;
	char			str[XT_MAX_URL_LENGTH];
	socklen_t		t = sizeof(struct sockaddr_un);
	struct sockaddr_un	sa;
	struct passwd		*p;
	uid_t			uid;
	gid_t			gid;
	struct tab		*tt;
	gint			fd = g_io_channel_unix_get_fd(source);

	if ((s = accept(fd, (struct sockaddr *)&sa, &t)) == -1) {
		warn("accept");
		return (TRUE);
	}

	if (getpeereid(s, &uid, &gid) == -1) {
		warn("getpeereid");
		goto done;
	}
	if (uid != getuid() || gid != getgid()) {
		warnx("unauthorized user");
		goto done;
	}

	p = getpwuid(uid);
	if (p == NULL) {
		warnx("not a valid user");
		goto done;
	}

	/* the command ends with a NUL, and can arrive in parts */
	while ((n = recv(s, str + len, sizeof(str) - len, 0)) > 0) {
		len += n;
		if (str[len - 1] == '\0' || len == sizeof(str))
			break;
	}
	if (len == 0)
		goto done;
	if (str[len - 1] != '\0') {
		warnx("invalid command on the socket");
		goto done;
	}

	/* the command can be a restart */
	close(s);
	tt = get_current_tab();
	cmd_execute(tt, str);
	return (TRUE);
done:
	close(s);
	return (TRUE);
}

int
is_running(void)
{
	int			s, len, rv = 1;
	struct sockaddr_un	sa;

	if ((s = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
		warn("is_running: socket");
		return (-1);
	}

	sa.sun_family = AF_UNIX;
	snprintf(sa.sun_path, sizeof(sa.sun_path), "%s" PS "%s",
	    work_dir, XT_SOCKET_FILE);
	len = SUN_LEN(&sa);

	/* connect to see if there is a listener */
	if (connect(s, (struct sockaddr *)&sa, len) == -1)
		rv = 0; /* not running */
	else
		rv = 1; /* already running */

	close(s);

	return (rv);
}

int
build_socket(void)
{
	int			s, len;
	struct sockaddr_un	sa;

	if ((s = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
		warn("build_socket: socket");
		return (-1);
	}

	/* a restart must not find the socket of the old process */
	if (fcntl(s, F_SETFD, FD_CLOEXEC) == -1)
		warn("build_socket: fcntl");

	sa.sun_family = AF_UNIX;
	snprintf(sa.sun_path, sizeof(sa.sun_path), "%s" PS "%s",
	    work_dir, XT_SOCKET_FILE);
	len = SUN_LEN(&sa);

	/* connect to see if there is a listener */
	if (connect(s, (struct sockaddr *)&sa, len) == -1) {
		/* no listener so we will */
		unlink(sa.sun_path);

		if (bind(s, (struct sockaddr *)&sa, len) == -1) {
			warn("build_socket: bind");
			goto done;
		}

		if (listen(s, 1) == -1) {
			warn("build_socket: listen");
			goto done;
		}

		return (s);
	}

done:
	close(s);
	return (-1);
}
#endif

void
xxx_dir(char *dir)
{
	struct stat		sb;

	if (stat(dir, &sb)) {
#if defined __MINGW32__
		if (mkdir(dir) == -1)
#else
		if (mkdir(dir, S_IRWXU) == -1)
#endif
			err(1, "mkdir %s", dir);
		if (stat(dir, &sb))
			err(1, "stat %s", dir);
	}
	if (S_ISDIR(sb.st_mode) == 0)
		errx(1, "%s not a dir", dir);
#if !defined __MINGW32__
	if (((sb.st_mode & (S_IRWXU | S_IRWXG | S_IRWXO))) != S_IRWXU) {
		warnx("fixing invalid permissions on %s", dir);
		if (chmod(dir, S_IRWXU) == -1)
			err(1, "chmod %s", dir);
	}
#endif
}

void
usage(void)
{
	fprintf(stderr,
	    "%s [-nSTVt][-e command][-f file][-s session] url ...\n"
	    "%s --plugin name [argument ...]\n", __progname, __progname);
	exit(1);
}

#if GTK_CHECK_VERSION(3, 0, 0)
void
setup_css(void)
{
	GtkCssProvider		*provider;
	GdkScreen		*screen;
	GFile			*file;
	char			path[PATH_MAX];
#if defined __MINGW32__
	GtkCssProvider		*windows_hacks;
#endif

	provider = gtk_css_provider_new();
	screen = gtk_widget_get_screen(main_window);
	snprintf(path, sizeof path, "%s" PS "%s", resource_dir, XT_CSS_FILE);
	file = g_file_new_for_path(path);
	gtk_css_provider_load_from_file(provider, file, NULL);
	gtk_style_context_add_provider_for_screen(screen,
	    GTK_STYLE_PROVIDER(provider),
	    GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(G_OBJECT(provider));
#if defined __MINGW32__
	windows_hacks = gtk_css_provider_new();
	gtk_css_provider_load_from_data(windows_hacks,
	    ".notebook tab {\n"
	    "	border-width: 0px;\n"
	    "}", -1, NULL);
	gtk_style_context_add_provider_for_screen(screen,
	    GTK_STYLE_PROVIDER(windows_hacks),
	    GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(G_OBJECT(windows_hacks));
#endif
	g_object_unref(G_OBJECT(file));
}
#endif

int
main(int argc, char **argv)
{
	struct stat		sb;
	int			c, optn = 0, opte = 0, focus = 1;
	int			optS = 0, optT = 0, optt = 0;
	char			conf[PATH_MAX] = { '\0' };
	char			file[PATH_MAX];
	char			sodversion[32];
	char			*env_proxy = NULL;
	FILE			*f = NULL;
	struct karg		a;

	start_argv = (char * const *)argv;

	RB_INIT(&hl);
	RB_INIT(&favs);
	RB_INIT(&downloads);
	RB_INIT(&svl);
	RB_INIT(&ua_list);
	RB_INIT(&ha_list);

	TAILQ_INIT(&sessions);
	TAILQ_INIT(&tabs);
	TAILQ_INIT(&mtl);
	TAILQ_INIT(&aliases);
	TAILQ_INIT(&undos);
	TAILQ_INIT(&kbl);
	TAILQ_INIT(&spl);
	TAILQ_INIT(&chl);
	TAILQ_INIT(&shl);
	TAILQ_INIT(&cul);
	TAILQ_INIT(&srl);
	TAILQ_INIT(&c_wl);
	TAILQ_INIT(&js_wl);
	TAILQ_INIT(&js_host_wl);
	TAILQ_INIT(&pl_wl);
	TAILQ_INIT(&force_https);
	TAILQ_INIT(&adblock_wl);
	TAILQ_INIT(&svil);

	/*
	 * The plugin gets all other options.  It can change the environment and
	 * the settings, so load it after the lists and before the libraries.
	 */
	if (argc > 1 && !strcmp(argv[1], "--plugin")) {
		plugin_load(argc - 2, argv + 2);
		argc = 1;
	}

	if (os_init)
		os_init();

	wk2_environment();

	/* remove the options of gtk; this does not need a display */
	gtk_parse_args(&argc, &argv);

	gnutls_global_init();

	strlcpy(named_session, XT_SAVED_TABS_FILE, sizeof named_session);

#ifndef XT_RESOURCE_LIMITS_DISABLE
	struct rlimit		rlp;
	char			*cmd = NULL;
	int			s;
	GIOChannel		*channel;

	/* fiddle with ulimits */
	if (getrlimit(RLIMIT_NOFILE, &rlp) == -1)
		warn("getrlimit");
	else {
		/* just use them all */
#ifdef __APPLE__
		rlp.rlim_cur = OPEN_MAX;
#else
		rlp.rlim_cur = rlp.rlim_max;
#endif
		if (setrlimit(RLIMIT_NOFILE, &rlp) == -1)
			warn("setrlimit");
		if (getrlimit(RLIMIT_NOFILE, &rlp) == -1)
			warn("getrlimit");
		else if (rlp.rlim_cur < 1024)
			startpage_add("%s requires at least 1024 "
			    "(2048 recommended) file " "descriptors, "
			    "currently it has up to %d available",
			   __progname, rlp.rlim_cur);
	}
#endif

	while ((c = getopt(argc, argv, "STVf:s:tne")) != -1) {
		switch (c) {
		case 'S':
			optS = 1;
			break;
		case 'T':
			optT = 1;
			break;
		case 'V':
#ifdef XOMBRERO_BUILDSTR
			errx(0 , "Version: %s Build: %s",
			    version, XOMBRERO_BUILDSTR);
#else
			errx(0 , "Version: %s", version);
#endif
			break;
		case 'f':
			strlcpy(conf, optarg, sizeof(conf));
			break;
		case 's':
			strlcpy(named_session, optarg, sizeof(named_session));
			break;
		case 't':
			optt = 1;
			break;
		case 'n':
			optn = 1;
			break;
		case 'e':
			opte = 1;
			break;
		default:
			usage();
			/* NOTREACHED */
		}
	}
	argc -= optind;
	argv += optind;

	/* prepare gtk */
	gtk_init(NULL, NULL);

	init_keybindings();

	pwd = getpwuid(getuid());
	if (pwd == NULL)
		errx(1, "invalid user %d", getuid());

	/* set download dir */
	if (strlen(download_dir) == 0)
		strlcpy(download_dir, pwd->pw_dir, sizeof download_dir);

	/* compile buffer command regexes */
	buffercmd_init();

	/* set default dynamic string settings */
	home = g_strdup(XT_DS_HOME);
	search_string = g_strdup(XT_DS_SEARCH_STRING);
	strlcpy(runtime_settings, "runtime", sizeof runtime_settings);
	cmd_font_name = g_strdup(XT_DS_CMD_FONT_NAME);
	oops_font_name = g_strdup(XT_DS_OOPS_FONT_NAME);
	statusbar_font_name = g_strdup(XT_DS_STATUSBAR_FONT_NAME);
	tabbar_font_name = g_strdup(XT_DS_TABBAR_FONT_NAME);
	statusbar_elems = g_strdup("BP");
	/* a plugin can have a different value */
	if (adblock_url == NULL)
		adblock_url = g_strdup(XT_DS_ADBLOCK_URL);
	normal_tab_elems = g_strdup(XT_DS_TAB_ELEMS);
	spell_check_languages = g_strdup(XT_DS_SPELL_CHECK_LANGUAGES);
	encoding = g_strdup(XT_DS_ENCODING);
	init_page_fonts();
	spell_check_languages = g_strdup(XT_DS_SPELL_CHECK_LANGUAGES);

	/* set statically allocated (struct special) settings */
	if (strlen(default_script) == 0)
		expand_tilde(default_script, sizeof default_script,
		    XT_DS_DEFAULT_SCRIPT);
	if (strlen(ssl_ca_file) == 0)
		expand_tilde(ssl_ca_file, sizeof ssl_ca_file,
		    XT_DS_SSL_CA_FILE);

	/* read config file */
	if (strlen(conf) == 0)
		snprintf(conf, sizeof conf, "%s" PS ".%s",
		    pwd->pw_dir, XT_CONF_FILE);
	if (!plugin_controls())
		config_parse(conf, 0);

	/* read preloaded HSTS list */
	if (preload_strict_transport) {
		snprintf(conf, sizeof conf, "%s" PS "%s",
		    resource_dir, XT_HSTS_PRELOAD_FILE);
		config_parse(conf, 0);
	}

	/* check whether to read in a crapton of additional http headers */
	if (anonymize_headers) {
		snprintf(conf, sizeof conf, "%s" PS "%s",
		    resource_dir, XT_USER_AGENT_FILE);
		config_parse(conf, 0);
		snprintf(conf, sizeof conf, "%s" PS "%s",
		    resource_dir, XT_HTTP_ACCEPT_FILE);
		config_parse(conf, 0);
	}

	/* init fonts */
	cmd_font = pango_font_description_from_string(cmd_font_name);
	oops_font = pango_font_description_from_string(oops_font_name);
	statusbar_font = pango_font_description_from_string(statusbar_font_name);
	tabbar_font = pango_font_description_from_string(tabbar_font_name);

	/* working directory */
	if (strlen(work_dir) == 0)
		snprintf(work_dir, sizeof work_dir, "%s" PS "%s",
		    pwd->pw_dir, XT_DIR);
	xxx_dir(work_dir);

	/* icon cache dir */
	snprintf(cache_dir, sizeof cache_dir, "%s" PS "%s", work_dir, XT_CACHE_DIR);
	xxx_dir(cache_dir);

	/* certs dir */
	snprintf(certs_dir, sizeof certs_dir, "%s" PS "%s", work_dir, XT_CERT_DIR);
	xxx_dir(certs_dir);

	/* cert changes dir */
	snprintf(certs_cache_dir, sizeof certs_cache_dir, "%s" PS "%s",
	    work_dir, XT_CERT_CACHE_DIR);
	xxx_dir(certs_cache_dir);

	/* sessions dir */
	snprintf(sessions_dir, sizeof sessions_dir, "%s" PS "%s",
	    work_dir, XT_SESSIONS_DIR);
	xxx_dir(sessions_dir);

	/* js dir */
	snprintf(js_dir, sizeof js_dir, "%s" PS "%s", work_dir, XT_JS_DIR);
	xxx_dir(js_dir);

	/* temp dir */
	snprintf(temp_dir, sizeof temp_dir, "%s" PS "%s", work_dir, XT_TEMP_DIR);
	xxx_dir(temp_dir);

	/* runtime settings that can override config file */
	if (runtime_settings[0] != '\0' && !plugin_controls())
		config_parse(runtime_settings, 1);

	/* the options replace the values of the files */
	if (optS)
		show_url = 0;
	if (optT)
		show_tabs = 0;
	if (optt)
		tabless = 1;

	/* the default style is in resource_dir, if this has a full path */
	if (userstyle == NULL && set_userstyle(NULL, NULL))
		set_userstyle(NULL, XT_DS_RESOURCE_DIR PS "style.css");

	/* download dir */
	if (!strcmp(download_dir, pwd->pw_dir))
		strlcat(download_dir, PS "downloads", sizeof download_dir);
	xxx_dir(download_dir);

	/* first start file */
	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_SOD_FILE);
	if (stat(file, &sb)) {
		warnx("start of day file doesn't exist, creating it");
		if ((f = fopen(file, "w")) == NULL)
			err(1, "startofday");
		if (fputs(version, f) == EOF)
			err(1, "fputs");
		fclose(f);

		/* welcome user */
		show_welcome = 1;
	} else {
		if ((f = fopen(file, "r+")) == NULL)
			err(1, "startofday");
		if (fgets(sodversion, sizeof sodversion, f) == NULL)
			err(1, "fgets");
		sodversion[strcspn(sodversion, "\n")] = '\0';
		if (strcmp(version, sodversion)) {
			if ((f = freopen(file, "w", f)) == NULL)
				err(1, "startofday");
			if (fputs(version, f) == EOF)
				err(1, "fputs");

			/* upgrade, say something smart */
			show_welcome = 1;
		}
		fclose(f);
	}

	/* favorites file */
	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_FAVS_FILE);
	if (stat(file, &sb)) {
		warnx("favorites file doesn't exist, creating it");
		if ((f = fopen(file, "w")) == NULL)
			err(1, "favorites");
		fclose(f);
	}

	/* quickmarks file */
	snprintf(file, sizeof file, "%s" PS "%s", work_dir, XT_QMARKS_FILE);
	if (stat(file, &sb)) {
		warnx("quickmarks file doesn't exist, creating it");
		if ((f = fopen(file, "w")) == NULL)
			err(1, "quickmarks");
		fclose(f);
	}

	/* search history */
	if (history_autosave) {
		snprintf(search_file, sizeof search_file, "%s" PS "%s",
		    work_dir, XT_SEARCH_FILE);
		if (stat(search_file, &sb)) {
			warnx("search history file doesn't exist, creating it");
			if ((f = fopen(search_file, "w")) == NULL)
				err(1, "search_history");
			fclose(f);
		}
		history_read(&shl, search_file, &search_history_count);
	}

	/* command history */
	if (history_autosave) {
		snprintf(command_file, sizeof command_file, "%s" PS "%s",
		    work_dir, XT_COMMAND_FILE);
		if (stat(command_file, &sb)) {
			warnx("command history file doesn't exist, creating it");
			if ((f = fopen(command_file, "w")) == NULL)
				err(1, "command_history");
			fclose(f);
		}
		history_read(&chl, command_file, &cmd_history_count);
	}

	/* web engine */
	wk2_init();

	/* guess_search regex */
	if (url_regex == NULL)
		url_regex = g_strdup(XT_URL_REGEX);
	if (url_regex)
		if (regcomp(&url_re, url_regex, REG_EXTENDED | REG_NOSUB))
			startpage_add("invalid url regex %s", url_regex);

	/* proxy; the environment is first, but an empty variable is not set */
	env_proxy = getenv("http_proxy");
	if (env_proxy == NULL || *env_proxy == '\0')
		env_proxy = getenv("HTTP_PROXY");
	if (env_proxy == NULL || *env_proxy == '\0')
		env_proxy = http_proxy;
	if (setup_proxy(env_proxy))
		errx(1, "invalid http_proxy: %s (use http, https, socks, "
		    "socks4, socks4a or socks5://host:port)", env_proxy);

	/* the user can optionally have the proxy disabled at startup */
	if ((http_proxy_starts_enabled == 0) && (http_proxy != NULL)) {
		http_proxy_save = g_strdup(http_proxy);
		setup_proxy(NULL);
	}

#ifndef XT_SOCKET_DISABLE
	if (opte) {
		if (argc < 1)
			usage();
		send_cmd_to_socket(argv[0]);
		exit(0);
	}
#else
	opte = opte; /* shut mingw up */
#endif
#ifndef XT_SOCKET_DISABLE
	/* see if there is already a xombrero running */
	if (single_instance && is_running()) {
		optn = 1;
		warnx("already running");
	}

	if (optn) {
		while (argc) {
			cmd = g_strdup_printf("%s %s", "tabnew", argv[0]);
			send_cmd_to_socket(cmd);
			if (cmd)
				g_free(cmd);

			argc--;
			argv++;
		}
		exit(0);
	}
#else
	optn = optn; /* shut mingw up */
#endif
	/* only the instance that shows pages can use the cookies */
	setup_cookies();
	adblock_init();

	/* tld list */
	tld_tree_init();

	/* uri completion */
	completion_model = gtk_list_store_new(1, G_TYPE_STRING);

	/* buffers */
	buffers_store = gtk_list_store_new
	    (NUM_COLS, G_TYPE_UINT, GDK_TYPE_PIXBUF, G_TYPE_STRING);

	qmarks_load();

	/* go graphical */
	create_canvas();
	notebook_tab_set_visibility();

	if (save_global_history)
		restore_global_history();
	load_favorites();

	/* restore session list */
	restore_sessions_list();

	if (plugin_controls())
		create_new_tab(NULL, NULL, 1, -1);
	else if (!strcmp(named_session, XT_SAVED_TABS_FILE))
		restore_saved_tabs();
	else {
		a.s = named_session;
		a.i = XT_SES_DONOTHING;
		open_tabs(NULL, &a);
	}

	/* see if we have an exception or a new version */
	if (!plugin_controls() && (show_welcome || !TAILQ_EMPTY(&spl))) {
		create_new_tab("about:startpage", NULL, focus, -1);
		focus = 0;
	}

	while (argc) {
		create_new_tab(argv[0], NULL, focus, -1);
		focus = 0;

		argc--;
		argv++;
	}

	if (TAILQ_EMPTY(&tabs))
		create_new_tab(home, NULL, 1, -1);
#ifndef XT_SOCKET_DISABLE
	if (enable_socket)
		if ((s = build_socket()) != -1) {
			channel = g_io_channel_unix_new(s);
			g_io_add_watch(channel, G_IO_IN, socket_watcher, NULL);
		}
#endif

#if GTK_CHECK_VERSION(3, 0, 0)
	setup_css();
#endif

#ifndef __MINGW32__
	quit_signals_init();
#endif
	if (plugin && plugin->ready)
		plugin->ready();

	gtk_main();

	gnutls_global_deinit();

	if (url_regex)
		regfree(&url_re);

	return (0);
}
