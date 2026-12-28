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

/*
 * Glue for the WebKit2 API.  The page runs in a different process, so all DOM
 * access goes through scripts in an isolated script world.
 */

#ifndef XT_WK2_H
#define XT_WK2_H

#include <webkit2/webkit2.h>
#include <libsoup/soup.h>

#define XT_WORLD		("xombrero")

/* our pages follow the light or dark theme of GTK, and look like style.css */
#define XT_SCHEME_STYLE	"<style>:root{color-scheme: light dark; "	\
				"background: #ffffff; color: #202124; "	\
				"font-family: Inter, 'Inter Variable', " \
				"'SF Pro Text', 'Helvetica Neue', "	\
				"'Nimbus Sans', sans-serif}\n"		\
				"@media (prefers-color-scheme: dark){"	\
				":root{background: #202124; "		\
				"color: #dadce0}}</style>\n"

/* load status; WebKit2 only reports events so the tab keeps the state */
enum xt_load_status {
	XT_LOAD_NONE,
	XT_LOAD_PROVISIONAL,
	XT_LOAD_COMMITTED,
	XT_LOAD_FINISHED,
	XT_LOAD_FAILED
};

/* who started a load */
enum xt_load_origin {
	XT_LO_PAGE,		/* the page, without the user */
	XT_LO_CLICK,		/* the page, after an action of the user */
	XT_LO_USER,		/* an address or a command of the user */
	XT_LO_ABOUT,		/* one of our about pages */
	XT_LO_ERROR,		/* our error page */
	XT_LO_SOURCE		/* our source view */
};

/* the progress of user_load */
enum xt_user_load {
	XT_UL_NONE,
	XT_UL_ASKED,		/* webkit asked us about the address */
	XT_UL_STARTED
};

enum xt_dl_status {
	XT_DLS_CREATED,
	XT_DLS_STARTED,
	XT_DLS_CANCELLED,
	XT_DLS_FINISHED,
	XT_DLS_ERROR
};

struct xt_uri {
	char			*scheme;
	char			*host;
	int			port;
	char			*path;
	char			*query;
};

struct xt_uri	*xt_uri_new(const char *);
void		xt_uri_free(struct xt_uri *);
int		xt_uri_valid_for_http(struct xt_uri *);
char		*xt_uri_encode(const char *);

struct tab;

extern WebKitWebContext		*wctx;
extern WebKitWebsiteDataManager	*wdm;

void		wk2_environment(void);
void		wk2_init(void);
int		spawn_program(char **, GSpawnFlags, GPid *, GError **);
void		wk2_set_proxy(void);
void		wk2_set_cache_model(void);
void		wk2_set_tls_policy(void);
void		wk2_set_spelling(void);
void		wk2_set_insecure(struct tab *);
void		wk2_clear_hsts(void);
int		wk2_ca_check(GTlsCertificate *, const char *);
gboolean	wk2_tls_failed_cb(WebKitWebView *, char *, GTlsCertificate *,
		    GTlsCertificateFlags, struct tab *);
void		wk2_push_ext_state(void);
void		wk2_webview_new(struct tab *, WebKitWebView *);
void		wk2_update_styles(struct tab *);
void		wk2_show_styles(struct tab *);
void		wk2_forget_styles(struct tab *);
void		user_load_set(struct tab *, const char *);
void		wk2_set_canvas(struct tab *, int);
struct tab	*wk2_find_tab(WebKitWebView *);
int		run_page_js(struct tab *, const char *);
typedef void	(*script_value_cb)(struct tab *, JSCValue *, gpointer);
void		run_script_value(struct tab *, const char *, script_value_cb,
		    gpointer);
char		*uri_hide_login(const char *);
char		*js_quote(const char *);

#endif
