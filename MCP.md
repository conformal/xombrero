# The MCP server in a container

The section MCP SERVER of the manual describes the server. A container has no
display, so it needs `--mcp-hidden`. The lines for Podman were tested with
Podman 6.1 without root rights, on a root file system with WebKitGTK 2.50. **Not
tested** marks the other parts.

## The image

The image needs xombrero with its libraries, `Xvfb`, the certificates of the
authorities and one font. This `Containerfile` is for Debian 13. The names of
the packages were checked, but the build is **not tested**:

    FROM docker.io/library/debian:trixie AS build
    RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential pkg-config perl groff-base libgtk-3-dev \
        libwebkit2gtk-4.1-dev libsoup-3.0-dev libgnutls28-dev libbsd-dev \
        libx11-dev
    COPY . /src
    RUN make -C /src/linux && make -C /src/linux install DESTDIR=/out

    FROM docker.io/library/debian:trixie-slim
    RUN apt-get update && apt-get install -y --no-install-recommends \
        libwebkit2gtk-4.1-0 libgnutls30t64 libbsd0 xvfb ca-certificates \
        fonts-dejavu-core && rm -rf /var/lib/apt/lists/* && \
        useradd --create-home --uid 1000 web
    COPY --from=build /out/usr/local /usr/local
    USER web

Put it into the directory of the source code, and build the image there:

    podman build -t xombrero .

## Start

This line gives Claude Code a fresh browser for each start. It forgets all
cookies and logins at the end:

    claude mcp add xombrero -- podman run -i --rm --read-only \
        --cap-drop=all --security-opt=no-new-privileges \
        --security-opt='unmask=/proc/*' --tmpfs /tmp \
        xombrero xombrero --mcp-hidden --mcp-profile /tmp/profile

This line keeps the profile in a volume:

    claude mcp add xombrero -- podman run -i --rm --read-only \
        --cap-drop=all --security-opt=no-new-privileges \
        --security-opt='unmask=/proc/*' --tmpfs /tmp \
        -v xombrero-mcp:/home/web/.xombrero-mcp:U \
        xombrero xombrero --mcp-hidden

- `-i` is necessary: the server speaks on the standard input. Do not use `-t`.
- The volume holds the cookies and the logins. Who can read it can use these
  accounts.
- One server at a time can use a volume.
- Only `/tmp` and the profile must be writable. The home directory of the user
  must exist, but it can be read-only.
- The user must have an entry in `/etc/passwd`. Do not use root: the WebKit
  sandbox does not start for root in such a container.
- The default size of `/dev/shm` is sufficient.

## The WebKit sandbox

The sandbox separates a page from the other files of the container. On Linux it
is the program `bwrap`, which needs user namespaces and a new `/proc`. The
option `unmask=/proc/*` above permits this for a user that is not root. Use
these lines: they keep the sandbox.

If the sandbox does not work, the server starts no page. Each tool gives an
error like this one, and the standard error output has the same reason:

    No page can start, because the sandbox of WebKit does not work here: bwrap:
    Can't mount proc on /proc: Operation not permitted.

If the system does not permit user namespaces at all, there is a second way. The
variable `WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1` belongs to WebKitGTK, and
it switches the sandbox off:

    podman run -e WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 ...

The server then writes one line about it to the standard error output.

This has a price. The container is then the only wall between a hostile page and
all that is in the container. So nothing else can be in it: no source code, no
tokens, no keys and no socket of the host. A page that breaks out of WebKit can
also read the cookies in the profile.

The method for Docker is **not tested**.

## The network

The container must reach the web, and by default it also reaches the internal
network of the host. The server refuses private addresses, but only when the
assistant opens one and when a page or a frame goes to one. A page can still
ask them for pictures and data. So limit the network of the container with a
firewall or a proxy. The browser uses the variable `http_proxy`. With a proxy,
the server does not ask the name server, so the proxy must refuse the private
addresses. This is **not tested** in a container.

The browser blocks ads. For this it gets lists from `easylist.to`,
`ublockorigin.github.io` and `secure.fanboy.co.nz` at the first start and then
each week. The last one hides the questions about cookies. The first page of a
new profile waits for these lists, but not more than 20 seconds.
If the container cannot reach these hosts, use the option `--mcp-ads`.

## What does not work

Nobody can see the browser, so a CAPTCHA or a login that needs the user ends the
task.

## Errors at the start

The server writes these lines to the standard error output and ends:

- `the browser needs Xvfb, and it did not start: No such file or directory`:
  install `Xvfb`.
- `a different MCP server uses the profile ...`: a different server uses the
  volume.
- `--mcp needs an X display for its window, and DISPLAY is not set;
  --mcp-hidden needs none`: use `--mcp-hidden`.

If the certificates are missing, `open` gives this error for each https page:
`Unacceptable TLS certificate`.
