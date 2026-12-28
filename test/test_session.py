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

"""Sessions, the history file, the socket and the end of the browser."""

import ctypes
import ctypes.util
import os
import re
import signal
import socket
import subprocess
import time

import isolation
from test_settings import shown
from timing import LIMIT, SLOW, stays, wait_for


def test_autosave(t):
    """session_autosave=1 opens the same tabs again."""
    b = t.browser("session_autosave=1\n", t.url("/form"))
    b.shows("Form", "the first tab loads")
    b.command(f"tabnew {t.url('/single')}")
    b.shows("Single", "the second tab loads")
    b.quit()
    b.start()
    b.shows(re.compile("Form|Single"), "a new start opens a tab again")
    titles = set()

    def both():
        titles.add(b.title())
        b.command("tabnext")
        return {"Form", "Single"} <= titles
    t.check(wait_for(both), "both tabs are there", titles)


def test_named_session(t):
    """Save a session with a name and open it later."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    b.command("session save work")
    t.check(wait_for(lambda: "work" in b.files(".xombrero/sessions")),
            "session save writes a file", b.files(".xombrero/sessions"))
    b.open("/single", "Single")
    b.command("session open work")
    b.shows("Form", "session open shows the saved tab")


def test_restart(t):
    """The restart command keeps the tabs."""
    b = t.browser()
    b.shows("Favorites", "the browser starts")
    b.open("/form", "Form")
    b.restart()
    b.shows("Form", "the page is there after a restart")


def test_history_file(t):
    """The browser reads and writes special characters in the history."""
    titles = ["zero", "back\\", "two", "two\\\\", "a#b"]

    def prepare(browser):
        browser.write(".xombrero/history", "".join(
            f"http://history.test/{i}\n{title}\n"
            f"{time.ctime(time.time() - i)}\n"
            for i, title in enumerate(titles)))

    b = t.browser("save_global_history=1\n", t.url("/recorded"),
                  prepare=prepare)
    b.shows("Recorded", "a page loads")
    b.quit()
    text = b.read(".xombrero/history")
    t.check(all(f"http://history.test/{i}\n{title}\n" in text
                for i, title in enumerate(titles)),
            "all old records stay the same", text)
    t.check(t.url("/recorded") in text, "the new page is in the file", text)


def test_history_title(t):
    """A page that loads fast is in the history with its title."""
    urls = [t.url("/slow-body", seconds=0, id=i) for i in (1, 2)]
    b = t.browser("save_global_history=1\n", urls[0])
    b.shows("Slow body", "a small page loads in a new tab")
    b.open("/form", "Form")
    b.open(urls[1], "Slow body", "a small page loads after another page")
    b.open("about:history", "History")
    b.is_value("[...document.querySelectorAll('td+td')].filter("
               "e=>e.textContent=='Slow body').length", "2",
               "the history page shows both pages with the title")
    b.quit()
    text = b.read(".xombrero/history")
    t.check(all(f"{url}\nSlow body\n" in text for url in urls),
            "the file has both pages with the title", text)


def test_history_other_title(t):
    """A late title of a page does not go to the page that comes next."""
    urls = [t.url("/ran", id=i) for i in range(3)]
    b = t.browser("save_global_history=1\n", t.url("/form"),
                  prepare=lambda browser: browser.write(
                      ".xombrero/history",
                      "".join(f"{url}\n{url}\n{time.ctime()}\n"
                              for url in urls)))
    for url in urls:
        b.shows("Form", "a page loads")
        # change the title as often as possible
        b.run_script("const c=new MessageChannel;c.port1.onmessage=()=>{"
                     "document.title='Late'+Math.random();"
                     "c.port2.postMessage(0)};c.port2.postMessage(0)")
        b.shows(re.compile("Late"), "the page changes its title all the time")
        b.open(url, "xombrero", "a page without a title loads")
        b.command(f"open {t.url('/form')}")
    b.quit()
    text = b.read(".xombrero/history")
    t.check(all(f"{url}\n{url}\n" in text for url in urls),
            "no page has the title of the page before it", text)


class ClientMessage(ctypes.Structure):
    """XClientMessageEvent of Xlib, with the padding of XEvent."""

    _fields_ = [("type", ctypes.c_int), ("serial", ctypes.c_ulong),
                ("send_event", ctypes.c_int), ("display", ctypes.c_void_p),
                ("window", ctypes.c_ulong), ("message_type", ctypes.c_ulong),
                ("format", ctypes.c_int), ("data", ctypes.c_long * 5),
                ("padding", ctypes.c_long * 24)]


def close_window(t, window):
    """Ask the window to close, as a window manager does."""
    name = ctypes.util.find_library("X11")
    if not name:
        raise OSError("libX11 is not installed")
    x11 = ctypes.CDLL(name)
    x11.XOpenDisplay.restype = ctypes.c_void_p
    x11.XInternAtom.restype = ctypes.c_ulong
    x11.XInternAtom.argtypes = (ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int)
    x11.XSendEvent.argtypes = (ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int,
                               ctypes.c_long, ctypes.c_void_p)
    x11.XCloseDisplay.argtypes = (ctypes.c_void_p,)
    os.environ.update(t.display.variables)
    display = x11.XOpenDisplay(None)
    event = ClientMessage(type=33, window=window, format=32)
    event.message_type = x11.XInternAtom(display, b"WM_PROTOCOLS", 0)
    event.data[0] = x11.XInternAtom(display, b"WM_DELETE_WINDOW", 0)
    x11.XSendEvent(display, window, 0, 0, ctypes.byref(event))
    x11.XCloseDisplay(display)


def test_window_close(t):
    """The window manager can close the browser."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "a page loads")
    close_window(t, int(b.window))
    t.check(b.ended() and b.process.poll() == 0,
            "the close button ends the browser with status 0",
            b.process.poll())


def test_quit_history(t):
    """Each way out of the browser saves the history."""
    b = t.browser("save_global_history=1\n", t.url("/form", id=0))
    ways = {"the close button": lambda: close_window(t, int(b.window))}
    for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        # nohup, for example, ignores a signal also for the browser
        if signal.getsignal(number) != signal.SIG_IGN:
            ways[number.name] = lambda n=number: b.process.send_signal(n)
    for i, (name, leave) in enumerate(ways.items()):
        b.shows(f"Form {i}", "a page loads")
        leave()
        t.check(b.ended() and b.process.poll() == 0,
                f"{name} ends the browser with status 0", b.process.poll())
        t.check(t.url("/form", id=i) in b.read(".xombrero/history"),
                f"{name} saves the history", b.read(".xombrero/history"))
        b.start(t.url("/form", id=i + 1))
    b.shows(f"Form {len(ways)}", "a page loads")
    b.restart()
    t.check(t.url("/form", id=len(ways)) in b.read(".xombrero/history"),
            "the command restart saves the history",
            b.read(".xombrero/history"))


def block(t, b):
    """Block the main loop of the browser.  Return the file that blocks it."""
    b.shows("Form", "a page loads")
    b.run_script("setInterval(()=>document.title='T'+Math.random(),20)")
    b.shows(re.compile("T0"), "the page changes its title all the time")
    # no process reads the pipe, so the browser waits in open()
    pipe = b.path(".xombrero/sessions/pipe")
    os.mkfifo(pipe)
    b.command("session save pipe")

    def blocked():
        title = b.title()
        return stays(lambda: b.title() == title)
    t.check(wait_for(blocked), "the browser is blocked", b.title())
    return pipe


def test_double_signal(t):
    """The same signal two times at once does not stop the save."""
    b = t.browser("save_global_history=1\n", t.url("/form"))
    pipe = block(t, b)
    for _ in range(10):
        b.process.send_signal(signal.SIGTERM)
        time.sleep(0.02)    # the signals must arrive one by one
    if not b.ended(0):
        with open(pipe, "rb") as file:      # the browser continues
            file.read()
    t.check(b.ended() and b.process.poll() == 0,
            "the browser ends with status 0", b.process.poll())
    t.check(t.url("/form") in b.read(".xombrero/history"),
            "the browser saves the history", b.read(".xombrero/history"))


def test_blocked_signal(t):
    """A later signal ends a browser that does not answer."""
    b = t.browser(url=t.url("/form"))
    block(t, b)

    def signal_ends():
        b.process.send_signal(signal.SIGTERM)
        return b.ended(0)
    t.check(wait_for(signal_ends) and b.process.poll() == -signal.SIGTERM,
            "one more SIGTERM ends the browser", b.process.poll())


def test_history_changes(t):
    """The history file follows the changes while the browser runs."""
    old, new = "http://history.test/old", t.url("/form")
    b = t.browser("save_global_history=1\n", new,
                  prepare=lambda browser: browser.write(
                      ".xombrero/history", f"{old}\nOld\n{time.ctime()}\n"))
    b.shows("Form", "a page loads")
    b.open("about:history", "History")
    b.run_script("[...document.querySelectorAll('tr')].find("
                 "e=>e.textContent.includes('Old'))"
                 ".querySelector('td:last-child a').click()")

    def saved():
        text = b.read(".xombrero/history")
        return new in text and old not in text
    t.check(wait_for(saved, 2 * LIMIT), "the browser saves the new page and "
            "the removal of the old one", b.read(".xombrero/history"))


def send(browser, *parts):
    """Send the parts of a message to the socket.

    Return the answer: an empty text if the browser closes the connection, or
    None if it does not.
    """
    with socket.socket(socket.AF_UNIX) as client:
        client.settimeout(LIMIT * SLOW)
        client.connect(browser.path(".xombrero/socket"))
        try:
            for part in parts:
                client.sendall(part)
                time.sleep(0.2 * SLOW)     # the parts must arrive one by one
            return client.recv(10)
        except socket.timeout:
            return None
        except OSError:
            return b""


def test_socket(t):
    """Commands arrive on the socket, also in parts or with errors."""
    b = t.browser("enable_socket=1\n", t.url("/form"))
    b.shows("Form", "a page loads")
    t.check(wait_for(lambda: "socket" in b.files(".xombrero")),
            "enable_socket=1 makes a socket")
    send(b, f"tabnew {t.url('/single')}".encode() + b"\0")
    b.shows("Single", "a command from the socket opens a tab")
    t.check(send(b, b"x" * 9000) == b"", "a long message is refused")
    t.check(send(b, b"tabnew ", t.url("/plain").encode() + b"\0") == b"",
            "a message in two parts is accepted")
    b.shows("Plain", "the command in two parts works")

    files = b.open_files()
    for _ in range(10):
        send(b, b"invalid\0")
    t.check(wait_for(lambda: b.open_files() <= files + 3),
            "no file stays open after a bad command",
            f"{files} before, {b.open_files()} after")


def test_single_instance(t):
    """A second browser gives its work to the first one."""
    b = t.browser("enable_socket=1\nsingle_instance=1\n", t.url("/form"))
    b.shows("Form", "a page loads")
    result = b.run_again(t.url("/single"))
    b.shows("Single", "the address of the second browser opens a tab")
    t.check("already running" in result.stderr, "the second browser ends",
            result.stderr)
    result = b.run_again("-e", f"tabnew {t.url('/plain')}")
    b.shows("Plain", "the option -e sends a command")
    result = b.run_again("-e")
    t.check(result.returncode == 1 and "url" in result.stderr,
            "-e without a command is an error and shows the usage",
            f"status {result.returncode}: {result.stderr[-300:]}")
    b.restart()
    t.check(b.window and b.process.poll() is None,
            "a restart works with single_instance=1", b.process.poll())
    b.shows(re.compile("Form|Single|Plain"), "the tabs are there again")
    send(b, f"tabnew {t.url('/plain', id='end')}".encode() + b"\0")
    b.shows("Plain end", "the socket works after the restart")


def test_options(t):
    """The options -S, -T and -t replace the values of the files."""
    config = "gui_mode=classic\nbrowser_mode=normal\n" \
        "show_url=1\nshow_tabs=1\ntabless=0\n"
    b = t.browser(config, t.url("/form"), options=["-S", "-T", "-t"],
                  prepare=lambda b: b.write(".xombrero/runtime",
                                            "show_url=1\nshow_tabs=1\n"))
    b.shows("Form", "a page loads")
    for name, wanted in (("show_url", "0"), ("show_tabs", "0"),
                         ("tabless", "1")):
        value = shown(b, name)
        t.check(value == wanted, f"{name} has the value of the option", value)


def test_no_display(t):
    """-V and a wrong option work without a display."""
    env = isolation.environment(t.new_home(), {}, t.library, t.program)
    for option, status, wanted in (("-V", 0, t.version), ("-x", 1, "url ..."),
                                   ("--none", 1, "url ...")):
        result = subprocess.run([t.program, option], env=env, text=True,
                                stdin=subprocess.DEVNULL, capture_output=True,
                                timeout=60 * SLOW)
        t.check(result.returncode == status and wanted in result.stderr,
                f"{option} ends with the status {status} and its text",
                f"{result.returncode} {result.stderr}")
