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
 * "xombrero --plugin name" loads the file name.so.  It can run the browser in
 * a different mode and decide about addresses, windows, downloads and messages.
 *
 * This interface is not stable: each release can change it.  Then the version
 * is different, and the browser refuses the plugin.  Compile it again.  This is
 * no protection, because a library can run code before the browser reads the
 * version.  The protection is that only root and the user can write the file.
 */

#ifndef XOMBRERO_PLUGIN_H
#define XOMBRERO_PLUGIN_H

#include <webkit2/webkit2.h>

#define XT_PLUGIN_VERSION	(1)

/*
 * What the browser gives to start().  A plugin uses no other symbols of the
 * browser.  A tab is its web view; WebKit does the rest, for example run a
 * script.  The scripts of the browser are in the script world "xombrero".  A
 * web extension finds this world as the data "xombrero-world" of the
 * WebKitWebExtension.  The extension of the browser makes this data when it
 * starts, and the order of the extensions is not fixed.
 */
struct xt_browser {
	const char	*version;	/* of the browser */

	/*
	 * Like one line of the configuration file; returns 0 if the name or
	 * the number is wrong.  For start(): the browser reads its files later,
	 * and most settings with a text get their default later.
	 */
	int		(*setting)(const char *name, const char *value);

	/*
	 * The first tab is complete when ready() runs.  Before that, current()
	 * returns NULL, and status() and the functions with a view do nothing.
	 * This is also so for a new view while view() runs.
	 */
	WebKitWebView	*(*current)(void);
	/* the page does not get the rights of an address from the user */
	void		(*load)(WebKitWebView *, const char *uri);
	/* not during a hook, because the browser still uses the tab */
	void		(*close)(WebKitWebView *);
	/*
	 * Go on with a decision that policy() kept; the view can be gone.  The
	 * browser uses the rights that the load had when policy() got it.
	 */
	void		(*decide)(WebKitWebView *, WebKitPolicyDecision *);
	void		(*status)(const char *text);	/* in the status bar */
	/* before the main loop, the browser ends when the loop starts */
	void		(*quit)(void);
};

/*
 * The plugin defines this as "struct xt_plugin xombrero_plugin".  Each function
 * can be NULL.  They are in the order of the calls.
 */
struct xt_plugin {
	unsigned int	version;	/* XT_PLUGIN_VERSION */

	/*
	 * 1: the plugin controls the browser, not the user.  The browser reads
	 * no settings of the user: not the configuration file and not the file
	 * "runtime".  It opens one empty tab and not a session.  It has no key
	 * bindings, the toolbar and the tabs do nothing, and no page can start
	 * an external program.  The user can use the page and close the window.
	 */
	int		controls;

	/*
	 * Before the libraries start, so it can change the environment.
	 * argv[0] is the name, then come the options.
	 */
	void		(*start)(const struct xt_browser *, int argc,
			    char **argv);
	/* returns a new web context, for example with a memory limit */
	WebKitWebContext *(*context)(WebKitWebsiteDataManager *);
	/* the main window is new, and not visible */
	void		(*window)(GtkWidget *);
	/* the view of a new tab, before the browser connects most signals */
	void		(*view)(WebKitWebView *);
	/* the main loop starts now */
	void		(*ready)(void);

	/*
	 * 1: the first lists for the ad filter come, and there is no filter
	 * now.  This can be before window().  0: the load of lists ended, also
	 * after an error.
	 */
	void		(*filter)(int busy);

	/*
	 * TRUE: the plugin decides, now or later.  For later, it must take a
	 * reference to the decision and drop it after decide().
	 */
	gboolean	(*policy)(WebKitWebView *, WebKitPolicyDecision *);
	/* FALSE: the page can't open this window */
	gboolean	(*popup)(WebKitWebView *, WebKitNavigationAction *);
	/* TRUE: the plugin has the download */
	gboolean	(*download)(WebKitDownload *);
	/* a message for the user; the browser does not show it */
	void		(*message)(const char *);
};

#endif
