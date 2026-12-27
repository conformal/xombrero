#
# Copyright (c) 2026 Marco Peereboom <marco@peereboom.us>
#
# Permission to use, copy, modify, and distribute this software for any
# purpose with or without fee is hereby granted, provided that the above
# copyright notice and this permission notice appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
# WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
# ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
# ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
# OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

"""Downloads and the page about:downloads."""

import re

from timing import wait_for

NAME = "evil.bin"       # the server sends "../../evil.bin"


def complete(browser):
    """Wait until the file is complete."""
    def size():
        return NAME in browser.files("dl") and \
            len(browser.read(f"dl/{NAME}")) == 5000
    return wait_for(size)


def test_download(t):
    """The server cannot select the folder of the file."""
    b = t.browser(url=t.url("/download"))
    b.shows("Download", "the page loads")
    b.key("period")
    t.check(complete(b), "the file is complete", b.files("dl"))
    t.check(b.files("dl") == [NAME] and NAME not in b.files(".")
            and NAME not in b.files(".."),
            "the file is in the download folder", b.files("dl"))
    b.command("dl")
    b.shows("Downloads", "dl opens the list of downloads")
    text = b.value("document.body.innerText")
    t.check(NAME in text, "the list has the name of the file", text)


def test_ask(t):
    """download_mode=ask does not write a file before the answer."""
    b = t.browser("download_mode=ask\n", t.url("/download"))
    b.shows("Download", "the page loads")
    b.key("period")
    t.check(wait_for(lambda: t.server.requests("/file.bin")),
            "the browser asks the server for the file")
    b.keeps("Download", "the page stays")
    t.check(not b.files("dl"), "there is no file before the answer",
            b.files("dl"))
    b.key("y")
    t.check(complete(b), "y starts the download", b.files("dl"))


def test_actions(t):
    """Start, cancel and restart a download on the page."""
    b = t.browser("download_mode=add\n", t.url("/plain"))
    b.shows("Plain", "a page loads")
    b.command(f"open {t.url('/endless.bin')}")
    t.check(wait_for(lambda: t.server.requests("/endless.bin")),
            "the browser asks the server for the file")
    b.keeps("Plain", "the page stays when a download starts")

    seen = []

    def command_link(wanted):
        """Open the list until the link after Refresh has the name."""
        def found():
            # leave the list, so its title proves that it is a new page
            ident = str(len(seen))
            b.open("/plain", f"Plain {ident}", id=ident)
            b.command("dl")
            b.shows("Downloads", "the list of downloads opens")
            # the browser can replace the page at any time: try again
            name = b.value("document.links[1].textContent", limit=2)
            seen.append(name)
            return name == wanted
        return wait_for(found)

    t.check(command_link("Start") and not b.files("dl"),
            "download_mode=add waits for the user")
    for wanted in ("Cancel", "Restart", "Start", "Cancel"):
        b.key("period", "2")
        b.shows("Downloads", "the list opens again after the action")
        t.check(command_link(wanted), f"the link in the list becomes {wanted}",
                seen)


def test_markup_name(t):
    """The name of a file can hold markup."""
    b = t.browser(url=t.url("/plain"))
    b.shows("Plain", "a page loads")
    b.command(f"open {t.url('/markup.bin')}")
    t.check(wait_for(lambda: b.files("dl")), "the file is there")
    b.command("dl")
    b.shows(re.compile("Downloads"), "the list of downloads opens")
    b.is_value("[...document.querySelectorAll('td')].some("
               "x=>x.textContent==\"_xi_&'x.bin\")", "true",
               "the list shows the safe name as text")
