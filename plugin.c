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
 * Load a plugin: one shared object from the plugin folder of the installed
 * browser.  xombrero-plugin.h describes the interface.
 */

#include <xombrero.h>

#define XT_PLUGIN_DIR		XT_EXT_DIR PS "plugins"

const struct xt_plugin	*plugin;		/* NULL: there is none */

static int
plugin_setting(const char *name, const char *value)
{
	char			*s = g_strdup(value);
	int			rv;

	/* some settings write into the text */
	rv = settings_add((char *)name, s);
	g_free(s);
	return (rv);
}

/* the first tab comes after start() and window() */
static struct tab *
plugin_tab(void)
{
	return (TAILQ_EMPTY(&tabs) ? NULL : get_current_tab());
}

static WebKitWebView *
plugin_current(void)
{
	struct tab		*t = plugin_tab();

	return (t ? t->wv : NULL);
}

static void
plugin_load_uri(WebKitWebView *wv, const char *uri)
{
	struct tab		*t = wk2_find_tab(wv);

	if (t)
		load_uri_page(t, uri);
}

static void
plugin_close(WebKitWebView *wv)
{
	struct tab		*t = wk2_find_tab(wv);

	if (t)
		delete_tab(t);
}

static void
plugin_decide(WebKitWebView *wv, WebKitPolicyDecision *d)
{
	struct tab		*t = wk2_find_tab(wv);

	if (t == NULL)
		webkit_policy_decision_ignore(d);
	else if (!navigation_policy(t, d, GPOINTER_TO_INT(
	    g_object_get_data(G_OBJECT(d), XT_PLUGIN_USER))))
		webkit_policy_decision_use(d);
}

static void
plugin_status(const char *text)
{
	struct tab		*t = plugin_tab();

	if (t)
		gtk_entry_set_text(GTK_ENTRY(t->sbe.uri), text);
}

static gboolean
plugin_quit_cb(gpointer data)
{
	quit(NULL, NULL);
	return (G_SOURCE_REMOVE);
}

/* quit() needs the main loop; a hook can come before it */
static void
plugin_quit(void)
{
	if (gtk_main_level() == 0)
		g_idle_add(plugin_quit_cb, NULL);
	else
		quit(NULL, NULL);
}

/* only root and the user can change what the browser loads */
static void
plugin_check(const char *path, mode_t type)
{
	struct stat		sb;

	if (lstat(path, &sb) == -1)
		err(1, "plugin %s", path);
	if ((sb.st_mode & S_IFMT) != type)
		errx(1, "plugin %s: this is not a %s", path,
		    type == S_IFDIR ? "directory" : "regular file");
	if (sb.st_uid != 0 && sb.st_uid != getuid())
		errx(1, "plugin %s: the owner is not root or you", path);
	if (sb.st_mode & (S_IWGRP | S_IWOTH))
		errx(1, "plugin %s: others can write to it", path);
}

/* argv[0] is the name of the plugin */
void
plugin_load(int argc, char **argv)
{
	static struct xt_browser browser = {
		NULL, plugin_setting, plugin_current, plugin_load_uri,
		plugin_close, plugin_decide, plugin_status, plugin_quit
	};
	const struct xt_plugin	*p;
	void			*so;
	char			*path;

	if (argc < 1 || argv[0][0] == '\0' || strpbrk(argv[0], "/."))
		errx(1, "--plugin needs a name without a slash and a dot");
	path = g_strdup_printf("%s" PS "%s.so", XT_PLUGIN_DIR, argv[0]);
	plugin_check(XT_PLUGIN_DIR, S_IFDIR);
	plugin_check(path, S_IFREG);
	/* this runs code of the plugin, so the checks must come before */
	if ((so = dlopen(path, RTLD_NOW | RTLD_LOCAL)) == NULL)
		errx(1, "plugin %s: %s", path, dlerror());
	if ((p = dlsym(so, "xombrero_plugin")) == NULL)
		errx(1, "plugin %s: it has no xombrero_plugin", path);
	if (p->version != XT_PLUGIN_VERSION)
		errx(1, "plugin %s: it has version %u of the interface, but "
		    "the browser has version %u", path, p->version,
		    XT_PLUGIN_VERSION);
	g_free(path);
	plugin = p;
	browser.version = version;
	if (p->start)
		p->start(&browser, argc, argv);
}
