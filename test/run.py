#!/usr/bin/env python3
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

"""Run the browser tests.

    python3 test/run.py [-j N] [-k name] [--browser PATH] [--list] [--keep]

Each function test_NAME(t) in a file test_TOPIC.py is one test.  It runs in
its own process with its own display, web server and home folder.
"""

import argparse
import concurrent.futures
import glob
import importlib
import inspect
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
import traceback

import browser as browser_module
import certs
import isolation
import server as server_module
from timing import QUIET, SLOW, wait_for

SETUP = "setup.json"
PREPARE = "prepare"     # the name of the job before the tests
TOOLS = ("Xvfb", "xdotool", "openssl")
TEST_LIMIT = 400        # seconds for one test
SOCKET_LIMIT = 100      # the longest path of a socket is 104 bytes on BSD


class Skip(Exception):
    """The system cannot support the test."""


class Test:
    """What a test function gets: the server, browsers and checks."""

    def __init__(self, folder, setup):
        self.setup = setup
        self.program = setup["browser"]
        self.library = setup["library"]
        self.version = setup["version"]
        self.webkit = tuple(setup.get("webkit", ()))
        self.directory = os.path.join(setup["directory"], folder)
        os.mkdir(self.directory)
        self.server = server_module.Server(setup["certificates"])
        self.url = self.server.url
        self.display = browser_module.Display(self.directory)
        # the time to wait for a request that must not come
        self.quiet = max(QUIET, 5 * setup.get("first_request", 0) / SLOW)
        self.browsers = []
        self.failed = 0

    def certificate(self, name):
        """Return the file of a certificate (without the key)."""
        return os.path.join(self.setup["certificates"], f"{name}.crt")

    def new_home(self):
        return isolation.make_home(self.directory, str(len(self.browsers)))

    def browser(self, config="", url=None, **options):
        """Start a new browser.  The browser before it ends."""
        if self.browsers:
            self.browsers[-1].stop()
        self.browsers.append(None)      # new_home() counts from 1
        new = browser_module.Browser(self, config, url, **options)
        self.browsers[-1] = new
        return new

    def check(self, ok, expected, found=""):
        """Print the result of one check.

        expected is a sentence that says what the browser must do.
        """
        if ok:
            print(f"ok    {expected}", flush=True)
            return True
        self.failed += 1
        text = str(found).strip().replace("\n", "\n        ")
        print(f"FAIL  {expected}" + (f"\n        {text}" if text else ""),
              flush=True)
        if self.browsers and self.browsers[-1]:
            self.browsers[-1].picture(
                os.path.join(self.directory, f"fail{self.failed}.png"))
        return False

    def skip(self, expected, reason):
        """Say that one check cannot run here."""
        print(f"skip  {expected}: {reason}", flush=True)

    def need_tool(self, name):
        """Return the name of a tool, or skip the test."""
        if not shutil.which(name):
            raise Skip(f"{name} is not installed")
        return name

    def comma_locale(self):
        """Return the variables for a locale with a decimal comma.

        Make the locale, because most systems do not install one.
        """
        path = os.path.join(self.directory, "de_DE.UTF-8")
        subprocess.run([self.need_tool("localedef"), "-i", "de_DE",
                        "-f", "UTF-8", path], capture_output=True)
        variables = {"LOCPATH": self.directory, "LC_ALL": "de_DE.UTF-8"}
        result = subprocess.run(
            ["locale", "decimal_point"], capture_output=True, text=True,
            env=dict(os.environ, **variables))
        if result.stdout.strip() != ",":
            raise Skip("there is no locale with a decimal comma")
        return variables

    def finish(self):
        if self.browsers and self.browsers[-1]:
            self.browsers[-1].stop()
        self.display.stop()


def find_tests():
    """Return {name: function} in the order of the files."""
    tests = {}
    for path in sorted(glob.glob(os.path.join(isolation.HERE, "test_*.py"))):
        module = importlib.import_module(os.path.basename(path)[:-3])
        for name, function in inspect.getmembers(module, inspect.isfunction):
            if name.startswith("test_") and \
                    function.__module__ == module.__name__:
                topic = module.__name__[5:]
                tests[f"{topic}.{name[5:]}"] = function
    return tests


def run_one(name, directory):
    """Run one test in this process."""
    tests = find_tests()
    # a short folder name, because the path of a socket has a limit
    folder = str(list(tests).index(name))
    with open(os.path.join(directory, SETUP), encoding="utf-8") as file:
        test = Test(folder, json.load(file))
    print(f"== {name}, folder {folder}", flush=True)
    try:
        tests[name](test)
        test.finish()
    except Skip as reason:
        test.skip("the rest of the test", reason)
        test.finish()
    except Exception:
        test.check(False, "the test runs to its end", traceback.format_exc())
    print("== end", flush=True)


def end_with_runner():
    """Wait for the end of the runner, then kill the processes of this worker.

    The runner holds the other end of the standard input and writes nothing.
    """
    os.read(0, 1)
    os.killpg(0, signal.SIGKILL)


def worker(name, directory, program):
    """Do one job of the runner in this process.  Return the exit status."""
    threading.Thread(target=end_with_runner, daemon=True).start()
    if name != PREPARE:
        run_one(name, directory)
        return 0
    try:
        prepare(directory, program)
    except (isolation.IsolationError, browser_module.BrowserError,
            RuntimeError) as error:
        print(f"stop: {error}")
        return 1
    return 0


class Workers:
    """The process groups of the workers that run now."""

    lock = threading.Lock()
    pids = set()
    stopped = False


def kill_group(pid):
    """Kill a worker and all its processes."""
    try:
        os.killpg(pid, signal.SIGKILL)
    except ProcessLookupError:
        pass


def kill_workers():
    """Kill all workers and permit no new one."""
    with Workers.lock:
        Workers.stopped = True
        for pid in Workers.pids:
            kill_group(pid)


def interrupt(number, frame):
    """Stop the run.  More signals must not disturb the end."""
    for other in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        signal.signal(other, signal.SIG_IGN)
    raise KeyboardInterrupt


def run_worker(name, directory, program=""):
    """Do a job in a new process.  Return its exit status and its output.

    The status is None if the job does not end in time.
    """
    with Workers.lock:
        if Workers.stopped:
            return None, ""
        process = subprocess.Popen(
            [sys.executable, os.path.abspath(__file__), "--worker", name,
             directory, program],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, errors="replace",
            start_new_session=True)
        Workers.pids.add(process.pid)
    # communicate() closes the standard input, but the worker needs it open
    hold, process.stdin = process.stdin, None
    status = None
    try:
        output, _ = process.communicate(timeout=TEST_LIMIT * SLOW)
        status = process.returncode
    except subprocess.TimeoutExpired:
        kill_group(process.pid)
        output, _ = process.communicate()
    finally:
        # leave no process of the worker behind
        kill_group(process.pid)
        with Workers.lock:
            Workers.pids.discard(process.pid)
        process.wait()
        hold.close()
    return status, output


def run_test(name, directory):
    """Run one test in a new process and return its output."""
    start = time.monotonic()
    _, output = run_worker(name, directory)
    head, end, _ = output.partition("== end\n")
    if not end:
        head += "FAIL  the test ends in time and without an error\n"
    seconds = time.monotonic() - start
    first, _, rest = head.partition("\n")
    if not first.startswith("== "):
        first, rest = f"== {name}", head
    return f"{first}, {seconds:.0f} s\n{rest}"


def prepare(directory, program):
    """Build what the tests need, and prove that they are isolated.

    Write the result into the file SETUP.
    """
    setup = {
        "browser": program,
        "directory": directory,
        "certificates": os.path.join(directory, "certs"),
        "library": isolation.build_library(directory),
    }
    os.mkdir(setup["certificates"])
    certs.make(setup["certificates"])

    # first proof: the browser process gets the private home folder
    home = isolation.make_home(directory, "proof")
    display = browser_module.Display(home)
    try:
        setup["version"] = isolation.prove(program, isolation.environment(
            home, display.variables, setup["library"], program))
    finally:
        display.stop()

    # second proof: a real start writes its files there
    test = Test("start", setup)
    try:
        browser = test.browser(url="about:about")
        browser.shows("About", "the browser starts")
        browser.run_script(
            "document.title=document.body.textContent.match("
            "/WebKit: ([0-9.]+)/)[1]+' '+document.body.textContent.match("
            "/Configuration: (.*)[/]/)[1]")
        browser.shows(re.compile(r"[0-9.]+ /"),
                      "the page about:about names the engine and the folder")
        webkit, _, folder = browser.title().partition(" ")
        if folder != browser.home or \
                "favorites" not in browser.files(".xombrero"):
            raise isolation.IsolationError(
                f"the browser uses {folder!r}, not {browser.home!r}\n"
                + browser.read("output"))

        # a start with an address: how long does the first request take?
        browser = test.browser(url=test.url("/form"))
        start = time.time()
        if not wait_for(lambda: test.server.requests("/form")):
            raise isolation.IsolationError("the browser sends no request")
        setup["first_request"] = max(
            0, test.server.requests("/form")[0].time - start)
    finally:
        test.finish()
    setup["webkit"] = [int(part) for part in webkit.split(".")]
    with open(os.path.join(directory, SETUP), "w", encoding="utf-8") as file:
        json.dump(setup, file)
    print(f"xombrero {setup['version']}, WebKitGTK {webkit}, "
          f"private home folder: yes", flush=True)


def default_browser():
    """Return the browser that the makefiles build, or None."""
    for name in ("linux/xombrero", "xombrero", "obj/xombrero"):
        path = os.path.join(isolation.SOURCE, name)
        if os.path.isfile(path) and os.access(path, os.X_OK):
            return path
    return None


def parse_arguments():
    parser = argparse.ArgumentParser(description="Run the browser tests.")
    parser.add_argument("-j", type=int, default=3, metavar="N", dest="jobs",
                        help="run N tests at the same time (default: 3)")
    parser.add_argument("-k", action="append", metavar="name", dest="names",
                        help="run only the tests with this text in the name")
    parser.add_argument("--browser", metavar="PATH",
                        help="the browser (default: the one of the last "
                        "build)")
    parser.add_argument("--list", action="store_true",
                        help="show the names of the tests")
    parser.add_argument("--keep", action="store_true",
                        help="keep the temporary files")
    parser.add_argument("--worker", nargs=3, help=argparse.SUPPRESS)
    return parser.parse_args()


def run_all(names, directory, jobs):
    """Run the tests and print their output.  Return the counts."""
    counts = {"ok": 0, "FAIL": 0, "skip": 0}
    failed = []
    with concurrent.futures.ThreadPoolExecutor(max(jobs, 1)) as pool:
        waiting = {pool.submit(run_test, name, directory): name
                   for name in names}
        try:
            for done in concurrent.futures.as_completed(waiting):
                output = done.result()
                print(output, end="", flush=True)
                for line in output.splitlines():
                    word = line.split(" ", 1)[0]
                    if word in counts:
                        counts[word] += 1
                if "\nFAIL" in output:
                    failed.append(waiting[done])
        except BaseException:
            pool.shutdown(wait=False, cancel_futures=True)
            kill_workers()
            raise
    if failed:
        print("tests with a failed check: " + " ".join(sorted(failed)))
    return counts


def main():
    arguments = parse_arguments()
    if arguments.worker:
        return worker(*arguments.worker)

    names = [name for name in find_tests()
             if not arguments.names
             or any(text in name for text in arguments.names)]
    if arguments.list:
        print("\n".join(names))
        return 0
    if not names:
        sys.exit("no test has this name")

    # X11 is not in the default path of all systems
    os.environ["PATH"] += os.pathsep + "/usr/X11R6/bin"
    missing = [tool for tool in TOOLS if not shutil.which(tool)]
    if missing:
        sys.exit("these tools are missing: " + " ".join(missing))
    program = arguments.browser or default_browser()
    if not program or not os.access(program, os.X_OK):
        sys.exit("there is no browser; build it, or use --browser PATH")

    for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        if signal.getsignal(number) != signal.SIG_IGN:
            signal.signal(number, interrupt)
    directory = os.path.realpath(tempfile.mkdtemp(prefix="xt."))
    try:
        if len(directory + "/start/99/.xombrero/socket") > SOCKET_LIMIT:
            sys.exit(f"the path of {directory} is too long; set TMPDIR")
        start = time.monotonic()
        status, output = run_worker(PREPARE, directory,
                                    os.path.abspath(program))
        print(output, end="", flush=True)
        if status:
            sys.exit("stop: the tests cannot start")
        counts = run_all(names, directory, arguments.jobs)
        print(f"{counts['ok']} ok, {counts['FAIL']} failed, "
              f"{counts['skip']} skipped, in "
              f"{time.monotonic() - start:.0f} seconds")
        if not counts["ok"] and not counts["FAIL"]:
            print("no check ran: the system cannot support these tests")
    finally:
        if arguments.keep:
            print(f"the files are in {directory}")
        else:
            shutil.rmtree(directory, ignore_errors=True)
    return 1 if counts["FAIL"] or not sum(counts.values()) else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit("stopped")
