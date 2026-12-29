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

"""Tests of the option --plugin.

The browser loads a plugin only from the folder that is compiled in.  The tests
write there, so they need a browser with a folder in the source code:

    make EXTDIR=$PWD/ext test       (in the folder linux)
    make EXTDIR=$PWD test           (on BSD)
"""

import os
import re
import shutil
import subprocess

import isolation
from test_programs import Programs, prepare
from timing import wait_for

HOOKS = ("start", "context", "window", "view", "ready")


def header_flags(t):
    """Return the options for the header files of WebKitGTK, or nothing."""
    return subprocess.run(
        [t.need_tool("pkg-config"), "--cflags", "webkit2gtk-4.1"],
        capture_output=True, text=True).stdout


def compile_plugin(t, name, *options):
    """Compile plugin.c and return the path of the shared object."""
    path = os.path.join(t.directory, name + ".so")
    compiler = os.environ.get("CC") or shutil.which("cc") or "gcc"
    subprocess.run(
        compiler.split() + ["-shared", "-fPIC", "-o", path, *options,
                            *header_flags(t).split(),
                            os.path.join(isolation.HERE, "plugin.c")],
        check=True)
    os.chmod(path, 0o755)
    return path


def plugin_folder(b):
    """Return the folder of the plugins if it is in the source code."""
    text = b.run_again("--plugin", "none").stderr
    folder = re.search(r"plugin (/.*/plugins)[/:]", text)[1]
    inside = os.path.realpath(folder).startswith(
        os.path.realpath(isolation.SOURCE) + os.sep)
    return folder if inside else None


class Plugins:
    """Plugins in the folder of the browser.  They go away at the end."""

    def __init__(self, folder):
        self.folder = folder
        self.names = []

    def __enter__(self):
        self.new = not os.path.isdir(self.folder)
        if self.new:
            os.mkdir(self.folder)
        os.chmod(self.folder, 0o755)
        return self

    def add(self, path, name):
        self.names.append(name + ".so")
        shutil.copy(path, self.path(name))

    def path(self, name):
        return os.path.join(self.folder, name + ".so")

    def __exit__(self, *error):
        os.chmod(self.folder, 0o755)
        for name in self.names:
            os.unlink(os.path.join(self.folder, name))
        if self.new:
            os.rmdir(self.folder)


def said(b, text):
    """Wait until the plugin or the browser writes the text."""
    return wait_for(lambda: text in b.read("output"))


def refused(t, b, name, wanted, what):
    """Check that the browser ends with a message that has the text."""
    result = b.run_again("--plugin", *name)
    t.check(result.returncode == 1 and wanted in result.stderr
            and "start " not in result.stderr, f"the browser refuses {what}",
            f"status {result.returncode}, {result.stderr}")


def refusals(t, b, plugins, good):
    """The browser refuses each plugin that is not correct."""
    for name in ([], [""], ["a/b"], ["../xt-good"], ["xt-good.so"]):
        refused(t, b, name, "a name without a slash and a dot",
                f"the name {name}")
    refused(t, b, ["xt-none"], "xt-none.so: No such file", "a missing file")

    plugins.add(compile_plugin(t, "version", "-DVERSION=99"), "xt-version")
    refused(t, b, ["xt-version"], "it has version 99 of the interface",
            "a different version")
    plugins.add(os.path.join(isolation.HERE, "plugin.c"), "xt-text")
    refused(t, b, ["xt-text"], "xt-text.so: ", "a file that is no library")
    plugins.add(t.library, "xt-other")
    refused(t, b, ["xt-other"], "it has no xombrero_plugin",
            "a different library")

    plugins.add(good, "xt-mode")
    for mode in (0o775, 0o757):
        os.chmod(plugins.path("xt-mode"), mode)
        refused(t, b, ["xt-mode"], "xt-mode.so: others can write to it",
                f"a file with the mode {mode:o}")
        os.chmod(plugins.folder, mode)
        refused(t, b, ["xt-good"], "plugins: others can write to it",
                f"a folder with the mode {mode:o}")
        os.chmod(plugins.folder, 0o755)
    os.symlink(good, plugins.path("xt-link"))
    plugins.names.append("xt-link.so")
    refused(t, b, ["xt-link"], "not a regular file", "a symbolic link")

    # no variable changes the folder
    other = os.path.join(t.directory, "other")
    os.makedirs(os.path.join(other, "plugins"))
    shutil.copy(good, os.path.join(other, "plugins", "xt-none.so"))
    b.env["XOMBRERO_EXT_DIR"] = other
    refused(t, b, ["xt-none"], "xt-none.so: No such file",
            "a plugin in the folder XOMBRERO_EXT_DIR")


def hooks(t):
    """Each hook gets its calls, and each function works."""
    url = t.url("/form")
    b = t.browser("js_auto_open_windows=1\nenable_adblock=1\n"
                  "adblock_url=https://localhost:1/list\n"
                  "mime_type=application/x-doc,{home}/run.sh\n",
                  prepare=prepare, options=["--plugin", "xt-good", url, "-S"])
    b.shows("Form", "the plugin loads a page")
    lines = b.read("output").splitlines()
    t.check(f"start {t.version} [xt-good] [{url}] [-S]" in lines,
            "the plugin gets its name and all options", lines)
    t.check("setting 1 0 1" in lines, "the plugin can change a setting", lines)
    t.check("early 1" in lines, "there is no tab at the start", lines)
    size = b.xdotool("getwindowgeometry", b.window)
    t.check("700x" in size, "the setting has an effect", size)
    found = [line.partition(" ")[0] for line in lines]
    t.check([name for name in found if name in HOOKS] == list(HOOKS),
            "the calls at the start have the correct order", found)
    t.check("window 0" in lines and "ready 1" in lines,
            "the window is not visible, and the first tab is current", lines)

    t.check(said(b, "filter 0\n") and "filter 1\n" in b.read("output"),
            "the plugin knows that the lists for the ad filter come")

    b.command(f"open {t.url('/script', id='refuse')}")
    t.check(said(b, "id=refuse"), "the plugin sees an address")
    b.keeps("Form", "the plugin refuses the address")
    b.open("/script", "Script later", "the plugin decides later", id="later")
    t.check("decide\n" in b.read("output"), "the browser goes on with it")

    b.command(f"open {t.url('/form', id='hold')}")
    t.check(said(b, "id=hold"), "the plugin keeps a decision")
    b.command(f"open {t.url('/document', id='later')}")
    Programs(t, b).one("an answer for an old load does not change the new one")

    b.run_script(f"window.open('{t.url('/form', id='no-window')}')")
    t.check(said(b, "popup " + t.url("/form", id="no-window")),
            "the plugin sees a new window")
    b.keeps("Script later", "the plugin refuses the window")
    b.run_script(f"window.open('{t.url('/form', id='window')}')")
    b.shows("Form window", "the plugin permits a window")
    t.check(b.read("output").count("\nview\n") == 2,
            "the plugin sees the new tab")
    b.command(f"open {t.url('/form', id='close')}")
    b.shows("Script later", "the plugin closes the tab")

    b.command(f"open {t.url('/file.bin')}")
    t.check(said(b, "\ndownload\n"), "the plugin sees a download")
    t.check(not b.files("dl"), "the browser writes no file", b.files("dl"))
    b.command("nosuchcommand")
    t.check(said(b, "message ") and "nosuchcommand" in b.read("output"),
            "the plugin gets the messages", b.read("output"))
    b.command(f"open {t.url('/form', id='close')}")
    t.check(b.ended() and b.process.poll() == 0, "the plugin ends the browser",
            b.process.poll())
    t.check(b.run_again("--plugin", "xt-good", "quit").returncode == 0,
            "the plugin ends the browser at the start")


def controls(t):
    """The browser is for the plugin and not for the user."""
    url = t.url("/form")
    b = t.browser("window_height=300\n", options=["--plugin", "xt-controls",
                                                  url],
                  prepare=lambda b: b.write(".xombrero/runtime",
                                            "window_height = 400\n"))
    b.shows("Form", "a plugin can control the browser")
    size = b.xdotool("getwindowgeometry", b.window)
    t.check("700x768" in size, "there is no configuration file", size)
    b.key("F6")
    b.command(f"open {t.url('/script')}")
    b.keeps("Form", "there are no key bindings")

    count = len(t.server.requests("/form"))
    for x, y in ((28, 27), (118, 75), (600, 75)):
        b.click(x, y)
    b.key("ctrl+t", "F6", "ctrl+q")
    b.keeps("Form", "the toolbar and the tab do not work")
    t.check(b.process.poll() is None and
            b.read("output").count("\nview\n") == 1 and
            len(t.server.requests("/form")) == count,
            "the user can't open, close or change a tab", b.read("output"))

    b = t.browser(options=["--plugin", "xt-controls",
                           t.url("/open-window", how="link", to="/form")])
    b.shows("Opener", "a page has a link to a new window")
    b.click()
    b.shows("Form", "a page can open a window")
    b.key("ctrl+Prior")
    b.click(28, 27)
    b.keeps("Form", "the user can't select a tab")


def test_plugin(t):
    """The browser loads one correct plugin from its own folder."""
    b = t.browser(url=t.url("/form"))
    b.shows("Form", "the browser starts without a plugin")
    folder = plugin_folder(b)
    if folder is None or not header_flags(t):
        t.skip("the rest of the test", "the header files of WebKitGTK are not "
               "installed" if folder else "the folder of the plugins is not in "
               "the source code")
        return
    with Plugins(folder) as plugins:
        good = compile_plugin(t, "good")
        plugins.add(good, "xt-good")
        refusals(t, b, plugins, good)
        hooks(t)

        plugins.add(compile_plugin(t, "empty", "-DEMPTY"), "xt-empty")
        b = t.browser(options=["--plugin", "xt-empty"])
        b.open("/form", "Form", "a plugin without a hook changes nothing")

        plugins.add(compile_plugin(t, "controls", "-DCONTROLS=1"),
                    "xt-controls")
        controls(t)
