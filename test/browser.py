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

"""Start the browser on a private display and use it like a person does."""

import os
import re
import shutil
import signal
import socket
import struct
import subprocess
import sys

import isolation
from timing import LIMIT, SLOW, stays, wait_for

SCREEN = (1100, 820)
WINDOW = (1024, 768)        # the default size of the browser window


class BrowserError(Exception):
    """The test cannot continue."""


def write_key(path):
    """Write a new key for a display in the format of the X authority file.

    The file has one entry for all hosts and displays (family 65535, without
    an address and a number).
    """
    name = b"MIT-MAGIC-COOKIE-1"
    key = os.urandom(16)
    entry = struct.pack(">HHHH", 0xffff, 0, 0, len(name)) + name \
        + struct.pack(">H", len(key)) + key
    with open(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600),
              "wb") as file:
        file.write(entry)


def reserve_number():
    """Return a display number that no other test can get, and its socket.

    The number is a free TCP port.  The system gives this port to no other
    process while the socket is open.  Xvfb cannot choose the number: without
    lock files, two servers can choose the same one.
    """
    refused = []
    while True:
        port = socket.socket()
        port.bind(("127.0.0.1", 0))
        number = port.getsockname()[1]
        # The server for display N can use the port 6000 + N.  A socket that
        # exists belongs to another server, or to one that was killed.
        if number < 59000 and \
                not os.path.lexists(f"/tmp/.X11-unix/X{number}"):
            break
        refused.append(port)    # keep it open to get a different port
    for other in refused:
        other.close()
    return number, port


class Display:
    """A private X server on a free display number.

    A client needs the random key in the file "xauth", so another user of the
    system cannot use the display.
    """

    def __init__(self, directory):
        key = os.path.join(directory, "xauth")
        write_key(key)
        number, self.reserved = reserve_number()
        read_end, write_end = os.pipe()
        self.process = subprocess.Popen(
            ["Xvfb", f":{number}", "-displayfd", str(write_end),
             "-screen", "0", f"{SCREEN[0]}x{SCREEN[1]}x24", "-noreset",
             "-nolisten", "tcp", "-auth", key,
             "-r"],     # a slow system must not repeat a key
            pass_fds=(write_end,), stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL)
        os.close(write_end)
        with os.fdopen(read_end) as pipe:
            ready = pipe.readline().strip()
        if ready != str(number):
            self.stop()
            raise BrowserError(f"Xvfb does not start on the display :{number}"
                               f": it reports {ready!r}")
        self.name = f":{number}"
        self.variables = {"DISPLAY": self.name, "XAUTHORITY": key}

    def run(self, *command, **options):
        """Run an X11 program on this display."""
        return subprocess.run(command, capture_output=True,
                              env=dict(os.environ, **self.variables),
                              **options)

    def stop(self):
        self.process.terminate()
        self.process.wait()
        self.reserved.close()


class Browser:
    """One browser with its own home folder.

    config: text for the configuration file.
    prepare: a function that gets this object before the first start.
    env: more environment variables.
    options: command line options for each start.
    """

    def __init__(self, test, config="", url=None, prepare=None, env=None,
                 options=()):
        self.test = test
        self.home = test.new_home()
        self.process = None
        self.window = None
        self.options = list(options)
        self.quit_expected = False
        self.values = 0
        self.log = os.path.join(self.home, "output")
        self.env = isolation.environment(
            self.home, test.display.variables, test.library, test.program,
            test.certificate("ca"))
        self.env.update(env or {})
        # a home folder that is not new: no welcome text
        self.write(".xombrero/startofday", test.version)
        self.configure(config)
        os.chmod(self.path(".xombrero"), 0o700)
        if prepare:
            prepare(self)
        self.start(url)

    def configure(self, config):
        """Write the configuration file for the next start."""
        self.write(".xombrero.conf",
                   f"download_dir={self.home}/dl\n"
                   f"resource_dir={isolation.SOURCE}\n"
                   f"userstyle={isolation.SOURCE}/style.css\n"
                   "show_statusbar=1\nenable_favicon_entry=0\n"
                   "enable_adblock=0\n"
                   + config.replace("{home}", self.home))

    # Files in the private home folder

    def path(self, name):
        return os.path.join(self.home, name)

    def read(self, name):
        """Return the text of a file, or an empty text without the file."""
        try:
            with open(self.path(name), encoding="utf-8",
                      errors="replace") as file:
                return file.read()
        except FileNotFoundError:
            return ""

    def write(self, name, text, mode=0o600):
        path = self.path(name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as file:
            file.write(text)
        os.chmod(path, mode)

    def chmod(self, name, mode):
        os.chmod(self.path(name), mode)

    def files(self, name):
        """Return the sorted names in a folder."""
        try:
            return sorted(os.listdir(self.path(name)))
        except FileNotFoundError:
            return []

    # The process

    def start(self, url=None):
        """Start the browser and wait for its window."""
        self.quit_expected = False
        with open(self.log, "a", encoding="utf-8") as log:
            self.process = subprocess.Popen(
                [self.test.program] + self.options + ([url] if url else []),
                env=self.env, cwd=self.home, stdin=subprocess.DEVNULL,
                stdout=log, stderr=log)
        self.find_window(4 * LIMIT)

    def find_window(self, limit=LIMIT):
        """Find the window of the browser and give it the focus."""
        def find():
            if self.process.poll() is not None:
                return [None]
            return self.xdotool("search", "--onlyvisible", "--class",
                                "Xombrero").split()
        found = wait_for(find, limit)
        self.window = found[-1] if found else None
        if self.window:
            self.xdotool("windowfocus", "--sync", self.window)

    def restart(self):
        """Use the restart command.  The process id stays the same."""
        old = self.window
        self.command("restart")
        wait_for(lambda: old not in self.xdotool(
            "search", "--onlyvisible", "--class", "Xombrero").split())
        self.find_window(4 * LIMIT)

    def run_again(self, *arguments):
        """Run a second browser process with the same home folder."""
        return subprocess.run([self.test.program, *arguments], env=self.env,
                              cwd=self.home, stdin=subprocess.DEVNULL,
                              capture_output=True, text=True,
                              timeout=60 * SLOW)

    def ended(self, limit=LIMIT):
        """Wait for the end of the process and return True if it ended."""
        self.quit_expected = True
        return wait_for(lambda: self.process.poll() is not None, limit)

    def quit(self):
        """Use the qa command, which ends the browser without an error."""
        self.command("qa")
        self.ended()
        self.test.check(self.process.poll() == 0,
                        "the command qa ends the browser with status 0",
                        f"status {self.process.poll()}")

    def kill(self):
        """End the browser without a chance to clean up."""
        self.process.kill()
        self.process.wait()
        self.quit_expected = True

    def stop(self):
        """End the browser.  It is an error if it ended before."""
        status = self.process.poll()
        if not self.quit_expected:
            self.test.check(status is None, "the browser did not crash",
                            f"status {status}\n{self.read('output')[-2000:]}")
        if status is None:
            self.process.terminate()
            try:
                self.process.wait(LIMIT * SLOW)
            except subprocess.TimeoutExpired:
                self.process.send_signal(signal.SIGKILL)
                self.process.wait()

    def open_files(self):
        """Return the number of open files of the browser process."""
        if sys.platform.startswith("linux"):
            return len(os.listdir(f"/proc/{self.process.pid}/fd"))
        result = subprocess.run(["fstat", "-p", str(self.process.pid)],
                                capture_output=True, text=True)
        return len(result.stdout.splitlines())

    # Input

    def xdotool(self, *arguments):
        return self.test.display.run("xdotool", *arguments, text=True).stdout

    def key(self, *keys):
        self.xdotool("key", "--delay", str(int(20 * SLOW)), *keys)

    def type(self, text):
        self.xdotool("type", "--delay", str(int(6 * SLOW)), "--", text)

    def command(self, text):
        """Type a command such as :open."""
        self.key("Escape")
        self.type(":" + text)
        self.key("Return")

    def click(self, x=WINDOW[0] // 2, y=WINDOW[1] // 2, button=1):
        """Click in the window.  The default is the middle of the page."""
        self.xdotool("mousemove", str(x), str(y), "click", str(button))

    def ctrl_click(self):
        """Click in the middle of the page while the key ctrl is down."""
        self.xdotool("keydown", "ctrl")
        self.click()
        self.xdotool("keyup", "ctrl")

    def run_script(self, script):
        """Run a script in the page, as the command script does."""
        self.write("test.js", script)
        self.command(f"script {self.path('test.js')}")

    def value(self, expression, limit=LIMIT):
        """Return the value of a JavaScript expression in the page as text.

        This replaces the title of the page.
        """
        self.values += 1
        mark = f"={self.values}:"
        self.run_script(f'document.title="{mark}"+({expression})')
        if not wait_for(lambda: self.title().startswith(mark), limit):
            return f"no value, the title is {self.title()!r}"
        return self.title()[len(mark):]

    # Output

    def title(self):
        """Return the title of the window: the title of the shown page."""
        return self.xdotool("getwindowname", self.window or "0").strip()

    def is_value(self, expression, wanted, message):
        """Check the value of a JavaScript expression in the page."""
        found = self.value(expression)
        return self.test.check(found == wanted, message,
                               f"the value is {found!r}, not {wanted!r}")

    def shows(self, wanted, message, limit=LIMIT):
        """Check that the title becomes the wanted text.

        wanted is a text, or a compiled pattern that must match the start.
        """
        seen = []

        def matches():
            seen[:] = [self.title()]
            if isinstance(wanted, re.Pattern):
                return wanted.match(seen[0])
            return seen[0] == wanted
        return self.test.check(wait_for(matches, limit), message,
                               f"the title is {seen}, not {wanted!r}")

    def keeps(self, wanted, message):
        """Check that the title stays the same for a limited time."""
        ok = stays(lambda: self.title() == wanted)
        return self.test.check(ok, message, f"the title is {self.title()!r}")

    def open(self, path, title, message=None, **query):
        """Open a page of the test server in the current tab and check it."""
        url = path if "://" in path or path.startswith("about:") \
            else self.test.url(path, **query)
        self.command(f"open {url}")
        return self.shows(title, message or f"the page {title!r} loads")

    def pixels(self, x=0, y=0, width=WINDOW[0], height=WINDOW[1]):
        """Return the colours of a part of the screen, row by row."""
        data = self.test.display.run(
            self.test.need_tool("import"), "-window", "root", "-crop",
            f"{width}x{height}+{x}+{y}", "-depth", "8", "rgb:-").stdout
        return list(zip(data[::3], data[1::3], data[2::3]))

    def picture(self, path):
        """Save the screen, to help with a check that failed."""
        if shutil.which("import"):
            self.test.display.run("import", "-window", "root", path)
