/*
 * Copyright (c) 2011 Marco Peereboom <marco@peereboom.us>
 * Copyright (c) 2012, 2013 Josh Rickmar <jrick@devio.us>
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

/*
 * xt.js reports in t->dom_input whether a text entry has the focus.  Key
 * presses need the answer at once, and we can't ask the page synchronously.
 */
void
input_check_mode(struct tab *t)
{
	if (t->dom_input && t->mode != XT_MODE_PASSTHROUGH)
		t->mode = XT_MODE_INSERT;
}

int
command_mode(struct tab *t, struct karg *args)
{
	if (args->i == XT_MODE_COMMAND) {
		run_script(t, "xt.blur();");
		t->dom_input = 0;
		t->mode = XT_MODE_COMMAND;
	} else if (args->i == XT_MODE_INSERT)
		/* script_result() sets the mode if there is an entry */
		run_script(t, "xt.focusInput();");
	else if (args->i == XT_MODE_HINT || args->i == XT_MODE_PASSTHROUGH)
		t->mode = args->i;

	return (XT_CB_HANDLED);
}

void
input_autofocus(struct tab *t)
{
	/* not while the user types a command or an address */
	if (autofocus_onload &&
	    t->tab_id == gtk_notebook_get_current_page(notebook) &&
	    !GTK_IS_ENTRY(gtk_window_get_focus(GTK_WINDOW(main_window)))) {
		run_script(t, "xt.focusInput();");
		return;
	}

	/* undo a focus by the page, but not one by the user */
	run_script(t, "xt.autoblur();");
	if (!t->dom_input && t->mode == XT_MODE_INSERT)
		t->mode = XT_MODE_COMMAND;
}
