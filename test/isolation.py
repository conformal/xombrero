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

"""Keep the browser away from the real home folder and the real display.

The browser reads the home folder from the user database, not from HOME.  The
library isolate.c replaces this lookup.  prove() shows that the replacement
works in the browser binary before the browser can open a file.
"""

import glob
import os
import shutil
import subprocess
import sys

from timing import SLOW

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.dirname(HERE)

# The only variables that the browser gets from the person who runs the tests.
KEEP = ("PATH", "LD_LIBRARY_PATH", "XDG_DATA_DIRS", "GIO_EXTRA_MODULES",
        "ASAN_OPTIONS")


class IsolationError(Exception):
    """The browser would use the real home folder."""


def build_library(directory):
    """Compile isolate.c and return the path of the library."""
    library = os.path.join(directory, "isolate.so")
    compiler = os.environ.get("CC") or shutil.which("cc") or "gcc"
    command = compiler.split() + ["-O1", "-fPIC", "-shared", "-o", library,
                                  os.path.join(HERE, "isolate.c")]
    if sys.platform.startswith("linux"):
        command.append("-ldl")
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise IsolationError(f"cannot build isolate.c:\n{result.stderr}")
    return library


def find_extension(browser):
    """Return the folder of xombrero-ext.so that belongs to the browser."""
    folder = os.path.dirname(browser)
    for name in ("ext", "."):
        path = os.path.normpath(os.path.join(folder, name))
        if os.path.exists(os.path.join(path, "xombrero-ext.so")):
            return path
    return None     # an installed browser knows its own folder


def make_home(parent, name):
    """Make a private home folder and return its path."""
    home = os.path.join(parent, name)
    os.makedirs(os.path.join(home, "dl"))
    os.mkdir(os.path.join(home, "run"), 0o700)
    return home


def environment(home, display, library, browser, ca_file=None):
    """Return the complete environment of one browser.

    display holds the variables for the display.  The addresses of the D-Bus
    and of the print server name sockets that do not exist.  Without them,
    GTK starts its own bus, which stays after the test, and uses the services
    of the real system.
    """
    run = os.path.join(home, "run")
    no_bus = "unix:path=" + os.path.join(run, "no-bus")
    env = {name: os.environ[name] for name in KEEP if name in os.environ}
    env.update({
        "HOME": home,
        "USER": "tester",
        "LOGNAME": "tester",
        "LANG": "en_US.UTF-8",
        "TMPDIR": run,
        "XDG_RUNTIME_DIR": run,
        "XDG_CONFIG_HOME": os.path.join(home, ".config"),
        "XDG_CACHE_HOME": os.path.join(home, ".cache"),
        "XDG_DATA_HOME": os.path.join(home, ".local", "share"),
        "XDG_STATE_HOME": os.path.join(home, ".local", "state"),
        "DBUS_SESSION_BUS_ADDRESS": no_bus,
        "DBUS_SYSTEM_BUS_ADDRESS": no_bus,
        "CUPS_SERVER": os.path.join(run, "no-cups"),
        "GDK_BACKEND": "x11",
        "GSETTINGS_BACKEND": "memory",
        "NO_AT_BRIDGE": "1",
        "LIBGL_ALWAYS_SOFTWARE": "1",
        # no threads in the software renderer: Mesa can release a fence that
        # a thread still uses, and then the web process crashes
        "LP_NUM_THREADS": "0",
        "LD_PRELOAD": library,
        "XT_TEST_HOME": home,
    })
    env.update(display)
    extension = find_extension(browser)
    if extension:
        env["XOMBRERO_EXT_DIR"] = extension
    if ca_file:
        env["XT_TEST_CA"] = ca_file
    return env


def prove(browser, env):
    """Stop if the browser does not use the private home folder.

    "xombrero -V" ends before the browser looks for the home folder, so this
    call is safe if the library does not work.  The library writes the home
    folder that the browser process gets into a file.  Return the version of
    the browser.
    """
    home = env["XT_TEST_HOME"]
    process = subprocess.Popen(
        [browser, "-V"], env=dict(env, XT_TEST_PROOF="1"), text=True,
        stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT)
    try:
        output, _ = process.communicate(timeout=60 * SLOW)
    except subprocess.TimeoutExpired:
        process.kill()
        raise IsolationError(f"{browser} -V does not end") from None

    proof = os.path.join(home, f"proof.{process.pid}")
    try:
        with open(proof, encoding="utf-8") as file:
            used = file.read()
    except OSError:
        raise IsolationError(
            f"{browser} did not load {env['LD_PRELOAD']}.\n{output}") from None
    if used != home:
        raise IsolationError(f"{browser} uses the home folder {used}")
    for name in glob.glob(os.path.join(home, "proof.*")):
        os.unlink(name)

    version = output.partition("Version: ")[2].split()
    if process.returncode or not version:
        raise IsolationError(f"{browser} -V failed:\n{output}")
    return version[0]
