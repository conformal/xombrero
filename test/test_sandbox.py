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

"""The sandbox of the page process.  WebKitGTK has one only on Linux."""

import os
import re
import sys

from timing import wait_for

SECRET = "secret"


def page_processes(display):
    """Return the process ids of the page processes on the display."""
    found = []
    for pid in filter(str.isdigit, os.listdir("/proc")):
        try:
            with open(f"/proc/{pid}/cmdline", "rb") as file:
                program = file.read().split(b"\0")[0]
            with open(f"/proc/{pid}/environ", "rb") as file:
                variables = file.read().split(b"\0")
        except OSError:
            continue        # not our process, or it has ended
        if program.endswith(b"/WebKitWebProcess") and \
                f"DISPLAY={display}".encode() in variables:
            found.append(pid)
    return found


def visible_names(root):
    """Return the names in the real home folder that a process can see.

    The folder of the web extension and the folders of the libraries are
    visible, because the process needs them.
    """
    home = os.path.expanduser("~")
    try:
        names = set(os.listdir(root + home))
    except OSError:
        return set()
    needed = os.environ.get("LD_LIBRARY_PATH", "").split(":")
    needed.append(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    return {name for name in names if not any(
        path.startswith(os.path.join(home, name)) for path in needed)}


def test_page_process(t):
    """The page process cannot see the files of the user."""
    promise = "the page process runs in a sandbox"
    if not sys.platform.startswith("linux"):
        t.skip(promise, "WebKitGTK has a sandbox only on Linux")
        return

    b = t.browser(url=t.url("/form"),
                  prepare=lambda browser: (
                      browser.write(SECRET, "x"),
                      browser.write(f".cache/other/{SECRET}", "x")))
    b.shows("Form", "a page loads")
    processes = page_processes(t.display.name)
    t.check(processes, "the test finds the page process")
    for pid in processes:
        with open(f"/proc/{pid}/status", encoding="ascii") as file:
            seccomp = re.search(r"Seccomp:\s+(\d)", file.read())
        t.check(seccomp and seccomp[1] == "2",
                "a filter for system calls is active")
        root = f"/proc/{pid}/root"
        t.check(not os.path.samefile(root, "/"),
                "the process has its own file system")
        t.check(os.path.isdir(f"{root}/usr"),
                "the test can look into this file system (control)")
        t.check(not os.path.exists(f"{root}{b.path(SECRET)}"),
                "a file in the home folder is not visible")
        t.check(not os.path.exists(f"{root}{b.path('.cache/other')}"),
                "the cache folder of the user is not visible")
        registry = b.path(".cache/xombrero")
        t.check(os.path.isdir(f"{root}{registry}"),
                "the page process has its own folder for GStreamer")
        t.check(not os.path.exists(f"{root}{b.path('.xombrero/runtime')}"),
                "the files of the browser are not visible")
        count = len(visible_names(root))
        t.check(not count, "the real home folder is not visible",
                f"{count} names are visible")


def test_environment(t):
    """A program does not get the variable that the browser sets for WebKit."""
    for mine in (None, "/nonexistent/registry"):
        b = t.browser("default_script={home}/env.sh\n", t.url("/form"),
                      prepare=lambda browser: browser.write(
                          "env.sh", "#!/bin/sh\necho \"<$GST_REGISTRY>\" >> "
                          f"{browser.home}/env\n", 0o700),
                      env={"GST_REGISTRY": mine} if mine else None)
        b.shows("Form", "a page loads")
        b.command("run_script")
        wanted = f"<{mine or ''}>\n"
        t.check(wait_for(lambda: b.read("env")) == wanted,
                f"a program gets the value of the user: {mine}", b.read("env"))
        if mine:
            continue
        b.restart()
        b.command(f"open {t.url('/form', id='again')}")
        b.shows("Form again", "a page loads after a restart")
        b.command("run_script")
        t.check(wait_for(lambda: len(b.read("env").splitlines()) == 2) and
                b.read("env") == 2 * wanted,
                "after a restart it is the same", b.read("env"))
