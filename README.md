xombrero
========

xombrero is a minimalist web browser with sophisticated security
features designed-in, rather than through an add-on after-the-fact. In
particular, it provides both persistent and per-session controls for
scripts and cookies, making it easy to thwart tracking and scripting
attacks.  In additional to providing a familiar mouse-based interface
like other web browsers, it offers a set of vi-like keyboard commands
for users who prefer to keep their hands on their keyboard.  The default
settings provide a secure environment. With simple keyboard commands,
the user can "whitelist" specific sites, allowing cookies and scripts
from those sites.

For more information, please visit https://github.com/conformal/xombrero/wiki

## Tests

The directory `test` holds browser tests. They start the browser that you built
and use it with the keyboard and the mouse.

The tests need Python 3.9 or later, a C compiler, `openssl`, `xdotool` and
`Xvfb`. The colour tests also need ImageMagick, and the test of the locale
needs `localedef`. Without these tools the runner skips the tests.

Build the browser first. Then run all tests:

    cd linux && make test        # Linux
    make test                    # BSD

Use the runner to select tests:

    python3 test/run.py --list                      # show the names
    python3 test/run.py -k cookies                  # run some tests
    python3 test/run.py -j 1 --browser ./xombrero   # run one test at a time

- The exit status is 0 only if all checks pass.
- A check that the system cannot support is skipped. The runner shows the
  reason.
- On a slow system, set `XT_TEST_SLOW=5`. This makes all time limits longer.
- The option `--keep` keeps the temporary files. They hold a picture of the
  screen for each check that fails.

The tests do not touch your home folder, your display or the network. The
browser reads the home folder from the user database, not from `HOME`. Therefore the
runner builds a small library (`test/isolate.c`) and loads it into the browser.
The library gives the browser a temporary home folder. The runner proves this
before the first test. It stops if the browser does not use that folder.

## License

xombrero is ISC licensed unless otherwise specified in individual files.
The file LICENSE contains the license text and the copyright holders.
The file THIRD-PARTY lists the files with work of other copyright holders.
