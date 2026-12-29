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
 * A plugin for the tests.  Each hook writes its name to the standard error.
 * test_plugins.py compiles it with different values of VERSION and CONTROLS.
 */

#include <stdio.h>
#include <string.h>

#include "../xombrero-plugin.h"

#ifndef VERSION
#define VERSION		XT_PLUGIN_VERSION
#endif
#ifndef CONTROLS
#define CONTROLS	0
#endif

static const struct xt_browser	*b;
static WebKitWebView		*first;
static const char		*url;
static WebKitPolicyDecision	*held;

static gboolean
later(gpointer d)
{
	fprintf(stderr, "decide\n");
	b->decide(first, d);
	g_object_unref(d);
	/* an answer that is too late, for a load that is not there now */
	if (held)
		b->decide(first, held);
	g_clear_object(&held);
	return (G_SOURCE_REMOVE);
}

/* close the tab, or quit if it is the first tab */
static gboolean
end(gpointer wv)
{
	if (wv == first)
		b->quit();
	else
		b->close(wv);
	return (G_SOURCE_REMOVE);
}

static void
start(const struct xt_browser *browser, int argc, char **argv)
{
	int			i;

	b = browser;
	fprintf(stderr, "start %s", b->version);
	for (i = 0; i < argc; i++)
		fprintf(stderr, " [%s]", argv[i]);
	fprintf(stderr, "\n");
	if (argc > 1)
		url = argv[1];
	fprintf(stderr, "setting %d %d %d\n",
	    b->setting("window_width", "700"),
	    b->setting("no_such_setting", "1"),
	    b->setting("mime_type", "text/x-none,donothing"));
	/* no file does this if the plugin controls the browser */
	if (CONTROLS)
		b->setting("enable_adblock", "0");
	/* there is no tab now */
	b->status("early");
	fprintf(stderr, "early %d\n", b->current() == NULL);
	if (url && !strcmp(url, "quit")) {
		url = NULL;
		b->quit();
	}
}

static WebKitWebContext *
context(WebKitWebsiteDataManager *m)
{
	fprintf(stderr, "context\n");
	return (webkit_web_context_new_with_website_data_manager(m));
}

static void
window(GtkWidget *w)
{
	fprintf(stderr, "window %d\n", gtk_widget_get_visible(w));
}

static void
view(WebKitWebView *wv)
{
	fprintf(stderr, "view\n");
	if (first == NULL)
		first = wv;
}

static void
ready(void)
{
	fprintf(stderr, "ready %d\n", b->current() == first);
	b->status("the text of the plugin");
	if (url)
		b->load(first, url);
}

static void
filter(int busy)
{
	fprintf(stderr, "filter %d\n", busy);
}

static gboolean
policy(WebKitWebView *wv, WebKitPolicyDecision *d)
{
	const char		*uri;

	uri = webkit_uri_request_get_uri(webkit_navigation_action_get_request(
	    webkit_navigation_policy_decision_get_navigation_action(
	    WEBKIT_NAVIGATION_POLICY_DECISION(d))));
	fprintf(stderr, "policy %s\n", uri);
	if (strstr(uri, "refuse"))
		webkit_policy_decision_ignore(d);
	else if (strstr(uri, "later"))
		g_timeout_add(100, later, g_object_ref(d));
	else if (strstr(uri, "hold"))
		held = g_object_ref(d);
	else if (strstr(uri, "close")) {
		webkit_policy_decision_ignore(d);
		g_idle_add(end, wv);
	} else
		return (FALSE);
	return (TRUE);
}

static gboolean
popup(WebKitWebView *wv, WebKitNavigationAction *na)
{
	const char		*uri;

	uri = webkit_uri_request_get_uri(
	    webkit_navigation_action_get_request(na));
	fprintf(stderr, "popup %s\n", uri);
	return (strstr(uri, "no-window") == NULL);
}

static gboolean
download(WebKitDownload *d)
{
	fprintf(stderr, "download\n");
	webkit_download_cancel(d);
	return (TRUE);
}

static void
message(const char *s)
{
	fprintf(stderr, "message %s\n", s);
}

struct xt_plugin xombrero_plugin = {
	.version = VERSION,
	.controls = CONTROLS,
#ifndef EMPTY
	.start = start,
	.context = context,
	.window = window,
	.view = view,
	.ready = ready,
	.filter = filter,
	.policy = policy,
	.popup = popup,
	.download = download,
	.message = message
#endif
};
