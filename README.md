xombrero
========

xombrero is a minimalist web browser with sophisticated security
features designed-in, rather than through an add-on after-the-fact. In
particular, it provides both persistent and per-session controls for
scripts and cookies, making it easy to thwart tracking and scripting
attacks.  In addition to providing a familiar mouse-based interface
like other web browsers, it offers a set of vi-like keyboard commands
for users who prefer to keep their hands on their keyboard.

The default mode permits all cookies and scripts, like other browsers. Set
`browser_mode = whitelist` to permit them only for the sites in your
whitelists. Then short keyboard commands permit a site.

## Quick start

    xombrero https://www.openbsd.org

- F6 goes to the address bar.
- `f` shows a number on each link. Type the number to open the link.
- Ctrl-j permits or blocks scripts: for the current tab in the default mode, for
  the site in the whitelist mode.
- F1 shows the manual. It is also the manual page `xombrero(1)`.

Copy `xombrero.conf` to `~/.xombrero.conf` to change the settings. The manual
describes each setting.

xombrero blocks ads and trackers with the lists of the
[EasyList](https://easylist.to) and
[uBlock Origin](https://github.com/uBlockOrigin/uAssets) projects, and hides
their places in the page. It gets the lists from `easylist.to` and
`ublockorigin.github.io` at the first start and then each week. The setting
`enable_adblock = 0` switches this off, and then no such request goes out.

When a page asks about cookies, xombrero presses the button that rejects them.
`reject_cookie_banners = 0` switches this off.

## A browser for an AI assistant

With `--mcp`, xombrero is an MCP server: an AI assistant uses web pages in its
window, and you can watch and help. It has its own profile, and it cannot start
programs, read files or save downloads. For example, for Claude Code:

    claude mcp add xombrero -- xombrero --mcp

`--mcp-hidden` needs no display. The manual describes both.
[MCP.md](MCP.md) shows how to use the server in a container.

## Build

The build needs a C compiler, `make`, `pkg-config`, Perl, `nroff` or `mandoc`,
and the development files of GTK 3, WebKitGTK (API 4.1), libsoup 3, GnuTLS and
X11. On Linux it also needs libbsd. WebKitGTK must be version 2.42 or later.
These packages have them:

- Debian and Ubuntu: `build-essential pkg-config perl groff-base libgtk-3-dev
  libwebkit2gtk-4.1-dev libsoup-3.0-dev libgnutls28-dev libbsd-dev libx11-dev`
- Fedora: `gcc make pkgconf-pkg-config perl groff-base gtk3-devel
  webkit2gtk4.1-devel libsoup3-devel gnutls-devel libbsd-devel libX11-devel`
- Arch: `base-devel perl gtk3 webkit2gtk-4.1 libsoup3 gnutls libbsd libx11`
- Void: `base-devel perl gtk+3-devel libwebkit2gtk41-devel libsoup3-devel
  gnutls-devel libbsd-devel libX11-devel`
- OpenBSD: `gtk+3 webkitgtk41 libsoup3 gnutls`. The base system, with the
  compiler and X11 sets, has the other parts.

Then build:

    cd linux && make             # Linux
    make                         # OpenBSD

Use `make install` for a complete installation. The browser needs its web
process extension (`xombrero-ext.so`) and its data files.

The builds for FreeBSD, DragonFly BSD, NetBSD and macOS are **untested**. They
follow the headers, the make files and the package lists of these systems, but
nobody has built or used the browser there. The packages are:

- FreeBSD and DragonFly BSD: `pkgconf perl5 gtk3 webkit2-gtk_41 libsoup3 gnutls
  libX11`
- NetBSD (pkgsrc): `pkgconf perl gtk3+ webkit-gtk41 libsoup3 gnutls`, and the
  X11 sets of the base system
- macOS (MacPorts): `pkgconfig perl5 mandoc gtk3 webkit2-gtk libsoup gnutls
  xorg-libX11`. The ports `gtk3` and `webkit2-gtk` must have the variant `+x11`,
  and the browser needs an X server such as XQuartz. Homebrew has WebKitGTK
  only for Linux.

Start the build with:

    make                            # FreeBSD, DragonFly BSD and NetBSD
    cd osx && make PREFIX=/opt/local    # macOS

A cross build needs the name of the system, for example `make XT_OS=netbsd`.

The tests cannot run on macOS, because it has no `LD_PRELOAD`.

The pages look best with the free font Inter. It is optional, and a similar font
takes its place. The packages are `fonts-inter` (Debian and Ubuntu),
`rsms-inter-fonts` (Fedora), `inter-font` (Arch) and `font-inter` (Void). On
other systems, copy the font files to `~/.local/share/fonts`.

## Tests

The directory `test` holds browser tests. They start the browser that you built
and use it with the keyboard and the mouse.

The tests need Python 3.9 or later, a C compiler, `openssl`, `xdotool` and
`Xvfb`. Without one of them the runner stops. The colour tests also need
ImageMagick, and the test of the locale needs `localedef`. Without these two
tools the runner skips these tests.

Build the browser first. Then run all tests:

    cd linux && make test        # Linux
    make test                    # BSD

Use the runner to select tests:

    python3 test/run.py --list                      # show the names
    python3 test/run.py -k cookies                  # run some tests
    python3 test/run.py -j 1                        # run one test at a time
    python3 test/run.py --browser linux/xombrero    # select the browser

The tests of the MCP server are a C program. It needs `Xvfb` and `openssl`, and
`xclip` and `xdotool` for the checks of the window:

    make test-mcp                                   # in linux/ on Linux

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

## Contributors

The file CONTRIBUTORS has the names of the people who wrote xombrero, and of
all who gave patches, ideas and corrections. Thank you!
