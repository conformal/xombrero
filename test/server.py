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

"""The web server of the tests.  It runs inside the test process.

It listens on 127.0.0.1, on free ports.  It serves the test pages below,
records each request, and is also an HTTP proxy.  A page puts the result of a
script into its title, because a test can read the title of the window.

Each page accepts "id=TEXT" in its address and appends TEXT to its title.  With
different ids, a test can tell a new page from the page before it.
"""

import base64
import contextlib
import dataclasses
import html
import http.server
import socket
import ssl
import struct
import threading
import time
import urllib.parse

# Two sites.  isolate.c gives all names below .test the address 127.0.0.1.
SITE = "localhost"
OTHER = "other.test"
ADDRESS = "127.0.0.1"

# A button that covers the page, so a test can click without a position.
BUTTON = ('<style>body{margin:0}button,a{display:block;width:100vw;'
          'height:100vh;background:#ddd}</style>')


@dataclasses.dataclass
class Request:
    """One recorded request."""

    path: str           # without the query
    query: dict
    address: str        # the complete request target
    headers: object
    port: int
    tls: str            # the TLS version, or None
    proxied: bool       # the browser used this server as a proxy
    time: float
    data: bytes = b""   # of a form

    @property
    def id(self):
        return self.query.get("id", "")

    @property
    def cookie(self):
        return self.headers.get("Cookie") or ""


@dataclasses.dataclass
class Reply:
    """The answer to one request."""

    body: object = b""
    type: str = "text/html; charset=utf-8"
    status: int = 200
    headers: tuple = ()


PAGES = {}
BROKEN = set()      # the servers that sent the start of /broken.bin
SHOWN = set()       # the servers that sent the page /once.bin
FREE = set()        # the pages /login?late=1 that were sent without a login


def page(path):
    """Register the function that makes the page at the path."""
    def register(function):
        PAGES[path] = function
        return function
    return register


def document(request, title, body="", script=""):
    """Return a page that shows its title when the load is complete.

    A page without permission for scripts has " without scripts" at the end of
    its title.  With scripts, the title changes after the browser knows that
    the load is complete.  The script of the page can change T, the final
    title, or can call show() to set a title now.
    """
    if request.id:
        title += " " + request.id
    return Reply(f"""<!DOCTYPE html>{body}
        <title>{html.escape(title)} without scripts</title>
        <script>
        let T={quote(title)},shown=false;
        const show=text=>{{shown=true;document.title=text}};
        addEventListener("load",()=>setTimeout(()=>{{
            if(!shown)document.title=T}}));
        {script}
        </script>""")


# Pages for all tests

@page("/script")
def script_page(request):
    """A long page with two links."""
    lines = "".join(f"<p>line {i} needle{i}</p>" for i in range(300))
    return document(request, "Script",
                    f'<h1>Script</h1><a href="/form">form</a> '
                    f'<a href="/download">download</a>{lines}')


@page("/form")
def form_page(request):
    return document(request, "Form",
                    '<h1>Form</h1><form action="/headers">'
                    '<input name=q id=q style="width:300px">'
                    '<input type=submit></form><a href="/script">script</a>',
                    'q.onfocus=()=>show("Focus");'
                    'q.onblur=()=>show(T);')


@page("/single")
def single_page(request):
    """A page with one link: a hint command follows it immediately."""
    return document(request, "Single", '<a href="/form">form</a>')


@page("/headers")
def headers_page(request):
    return document(request, "Headers")


@page("/plain")
def plain_page(request):
    return document(request, "Plain", "<p>plain text</p>" * 200)


@page("/recorded")
def recorded_page(request):
    """The browser knows the title before the load is complete."""
    return document(request, "Recorded", '<img src="/slow-image">')


@page("/slow-image")
def slow_image(request):
    time.sleep(0.5)
    return image(request)


# Input and movement

@page("/entry")
def entry_page(request):
    """The upper half is a text entry, the lower half is plain text."""
    return document(request, "Entry",
                    '<body style="margin:0"><form action="/headers">'
                    '<input name=q id=q style="width:95vw;height:50vh"></form>'
                    "<p>plain text",
                    'q.onfocus=()=>show("Focus");q.onblur=()=>show("Blur")')


@page("/scroll")
def scroll_page(request):
    """An inner element scrolls, not the page."""
    return document(request, "Scroll",
                    '<body style="margin:0;height:100vh;overflow:hidden">'
                    '<div id=d style="height:100vh;overflow:auto">'
                    + "<p>x</p>" * 300 + "</div>",
                    'd.onscroll=()=>show("S"+Math.round(d.scrollTop))')


@page("/position")
def position_page(request):
    """The title is the position of the page in the document."""
    lines = "".join(f"<p>line {i}{' needle' if i % 50 == 40 else ''}</p>"
                    for i in range(300))
    return document(request, "Position", lines,
                    'onscroll=()=>show("P"+Math.round(scrollY))')


@page("/zoom")
def zoom_page(request):
    return document(request, "Zoom", "", 'const w=innerWidth;'
                    'onresize=()=>show(innerWidth<w?"Larger":T)')


@page("/autofocus")
def autofocus_page(request):
    return document(request, "Autofocus", "<input id=x autofocus>",
                    'x.oninput=()=>show("V:"+x.value)')


@page("/latefocus")
def latefocus_page(request):
    """A script takes the focus after the load."""
    return document(request, "Latefocus", "<input id=x>",
                    'x.oninput=()=>show("V:"+x.value);'
                    'onload=()=>setTimeout('
                    '()=>{x.focus();show("Focused")},150)')


@page("/keys")
def keys_page(request):
    """The title lists the keys.

    The page needs busy=MS for each key, then it sends the request /ran.
    """
    return document(request, "Keys", "<p>keys",
                    'let k="Keys";onkeydown=e=>{'
                    f'const end=Date.now()+{int(request.query.get("busy", 0))};'
                    'while(Date.now()<end);k+=" "+e.key;show(k);'
                    'fetch("/ran?id=key")}')


@page("/follow")
def follow_page(request):
    """The page goes to=ADDRESS at the request /go."""
    return document(request, "Follow", "<p>follow",
                    'fetch("/go").then(()=>location='
                    f'{quote(request.query["to"])})')


@page("/login")
def login_page(request):
    """A page for the user "me" with the password "pa55word".

    The browser knows the title before the load is complete.  With late=1 the
    first request needs no login.
    """
    login = base64.b64encode(b"me:pa55word").decode()
    if "late" in request.query and request.id not in FREE:
        FREE.add(request.id)
        return document(request, "Login")
    if request.headers.get("Authorization") != f"Basic {login}":
        return Reply(status=401, headers=(
            ("WWW-Authenticate", 'Basic realm="test"'),))
    return document(request, "Login", '<img src="/slow-image">')


# Links and windows

@page("/link")
def link_page(request):
    """One link that covers the page: to=ADDRESS, target=NAME."""
    target = html.escape(request.query.get("target", ""))
    to = html.escape(request.query.get("to", ""))
    return document(request, "Link",
                    f'{BUTTON}<a target="{target}" href="{to}">link</a>')


@page("/framed")
def framed_page(request):
    """A frame with the name "box" that shows the page /link: sandbox=TOKENS."""
    query = html.escape(urllib.parse.urlencode(request.query))
    sandbox = html.escape(request.query.get("sandbox", ""))
    sandbox = f'sandbox="{sandbox}"' if sandbox else ""
    return document(request, "Framed", '<style>body{margin:0}</style>'
                    f'<iframe name=box {sandbox} src="/link?{query}" '
                    'style="border:0;width:100vw;height:90vh"></iframe>')


@page("/write-popup")
def write_popup_page(request):
    """A click opens a window and writes a page with a script into it."""
    return document(
        request, "Opener", f"{BUTTON}<button id=b>click</button>",
        'b.onclick=()=>{const w=open("");w.document.write("<title>Written'
        '</title><p>popup text<script>document.title=\\"Written script\\"'
        '<\\/script>");w.document.close()}')


@page("/move-popup")
def move_popup_page(request):
    """A click opens a window.  The opener moves it at the request /go."""
    return document(
        request, "Opener", f"{BUTTON}<button id=b>click</button>",
        'b.onclick=async()=>{const w=open("/form?id=popup","w");'
        'await fetch("/go");w.location="/single?id=moved"}')


@page("/many-frames")
def many_frames_page(request):
    """20 frames with the address to=ADDRESS and a number.

    With click=1 a click makes the frames, not the load.
    """
    make = ('for(let i=0;i<20;i++){const f=document.createElement("iframe");'
            f'f.src={quote(request.query["to"])}+i;document.body.append(f)}}')
    if request.query.get("click"):
        make = f"b.onclick=()=>{{{make}}}"
    return document(request, "Frames",
                    f"{BUTTON}<button id=b>click</button>", make)


@page("/image-of")
def image_of_page(request):
    """The title tells if the image to=ADDRESS loads."""
    return document(request, "Image", "",
                    'const i=new Image();'
                    'i.onload=()=>show("Image ok");'
                    'i.onerror=()=>show("Image bad");'
                    f'i.src={quote(request.query["to"])}')


@page("/image")
def image(request):
    return Reply(b"GIF89a\x01\x00\x01\x00\x80\x00\x00\x00\x00\x00\xff\xff\xff!"
                 b"\xf9\x04\x01\x00\x00\x00\x00,\x00\x00\x00\x00\x01\x00\x01"
                 b"\x00\x00\x02\x02D\x01\x00;", "image/gif")


@page("/red-icon")
def red_icon_page(request):
    """The page has a favicon of 16 x 16 red pixels."""
    return document(request, "Icon", '<link rel=icon href="/red.png">')


@page("/red.png")
def red_png(request):
    return Reply(base64.b64decode(
        "iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAMAAAAoLQ9TAAAAA1BMVEX/AAAZ4gk3AAAA"
        "DUlEQVQY02NgGAXIAAABEAAB7JfjegAAAABJRU5ErkJggg=="), "image/png")


# Loads that do not end with a new page

@page("/no-content")
def no_content(request):
    return Reply(status=204)


@page("/redirect")
def redirect(request):
    return Reply(status=302, headers=(("Location", request.query["to"]),))


@page("/slow")
def slow_page(request):
    """The server sends the headers after seconds=N."""
    time.sleep(float(request.query["seconds"]))
    return document(request, "Slow")


@page("/slow-body")
def slow_body(request):
    """The server sends the headers now and the body after seconds=N."""
    def parts():
        time.sleep(float(request.query["seconds"]))
        yield b"<title>Slow body</title>"
    return Reply(parts())


@page("/document")
def document_file(request):
    """A type that the browser gives to a program (mime_type setting)."""
    return Reply("document", "application/x-doc")


@page("/attachment")
def attachment(request):
    return Reply("<title>Attachment</title>", headers=(
        ("Content-Disposition", "attachment; filename=page.html"),))


@page("/download")
def download_page(request):
    return document(request, "Download", '<a href="/file.bin">file</a>')


@page("/own-download")
def own_download_page(request):
    """A page that starts a download without the user: way=NAME.

    With click=1 a click starts five of them.
    """
    way = request.query["way"]
    start = {
        "refresh": "",
        "location": 'location="/file.bin"',
        "link": 'const a=document.createElement("a");a.download="";'
                'a.href="/file.bin?"+i;document.body.append(a);a.click()',
        "frame": 'const f=document.createElement("iframe");'
                 'f.src="/file.bin";document.body.append(f)',
        "redirect": 'const f=document.createElement("iframe");'
                    'f.src="/redirect?to=/file.bin";document.body.append(f)',
        "window": 'open("/numbered.bin?id="+i)',
    }[way]
    if request.query.get("click"):
        script = f"b.onclick=()=>{{for(let i=0;i<5;i++){{{start}}}}}"
    else:
        script = f'onload=()=>{{const i=0;{start}}}'
    refresh = '<meta http-equiv=refresh content="0;url=/file.bin">' \
        if way == "refresh" else ""
    return document(request, f"Own {way}",
                    f"{refresh}{BUTTON}<button id=b>click</button>", script)


@page("/spam")
def spam_page(request):
    """The page or its frames ask for to=ADDRESS and a number all the time."""
    ask = {
        "frame": 'const f=document.createElement("iframe");f.src=to+n;'
                 'document.body.append(f);setTimeout(()=>f.remove(),400)',
        "page": "location=to+n",
    }[request.query["way"]]
    return document(request, "Spam", "<p>spam",
                    f'const to={quote(request.query["to"])};let n=0;'
                    f'setInterval(()=>{{n++;{ask}}},10)')


@page("/typing")
def typing_page(request):
    """A text entry; the page starts a download at the request /go."""
    return document(request, "Typing", '<style>input{display:block;width:'
                    '100vw;height:100vh}</style><input id=x>',
                    'x.oninput=()=>show("V:"+x.value);'
                    'fetch("/go").then(()=>{location="/file.bin"})')


@page("/once.bin")
def once_bin(request):
    """A page at the first request, a file after it."""
    if request.port in SHOWN:
        return file_bin(request)
    SHOWN.add(request.port)
    return document(request, "Once")


@page("/download-link")
def download_link(request):
    """A link with the attribute download that covers the page."""
    return document(request, "Download link",
                    f'{BUTTON}<a download href="/file.bin">file</a>')


@page("/shown.txt")
def shown_text(request):
    """A type that WebKit can show."""
    return Reply("shown text", "text/plain")


@page("/file.bin")
def file_bin(request):
    """The name of the file tries to leave the download folder."""
    return Reply(b"x" * 5000, "application/octet-stream", headers=(
        ("Content-Disposition", 'attachment; filename="../../evil.bin"'),))


@page("/numbered.bin")
def numbered_bin(request):
    """Each id=NUMBER has its own file name."""
    return Reply(b"x" * 5000, "application/octet-stream", headers=(
        ("Content-Disposition",
         f'attachment; filename="{int(request.id)}.bin"'),))


@page("/broken.bin")
def broken_bin(request):
    """The first download never ends, the next one is complete."""
    if request.port in BROKEN:
        return Reply(b"x" * 5000, "application/octet-stream")
    BROKEN.add(request.port)
    return endless_bin(request)


@page("/markup.bin")
def markup_bin(request):
    return Reply(b"x", "application/octet-stream", headers=(
        ("Content-Disposition", 'attachment; filename="<xi>&\'x.bin"'),))


@page("/endless.bin")
def endless_bin(request):
    def parts():
        for _ in range(3000):
            yield b"x" * 100
            time.sleep(0.1)
    return Reply(parts(), "application/octet-stream",
                 headers=(("Content-Length", "1000000"),))


# Script permission

@page("/watch")
def watch_page(request):
    """A page with a frame that reloads itself, and that goes to=ADDRESS.

    The frame runs a script at each load (request /ran).  So the server sees
    if the browser changes the script permission while the page is shown.
    The start of the other load cancels a frame load, so the first frame
    waits until the other load has started.
    """
    query = {"id": request.id}
    refresh = ""
    if "to" in request.query:
        to = html.escape(request.query["to"])
        refresh = f'<meta http-equiv=refresh content="1;url={to}">'
        query["first"] = "2"
    query = html.escape(urllib.parse.urlencode(query))
    return document(request, "Watch",
                    f'{refresh}<iframe src="/watch-frame?{query}"></iframe>')


@page("/watch-frame")
def watch_frame(request):
    ident = urllib.parse.quote(request.id)
    delay = request.query.get("first", "0.25")
    return Reply(f'<meta http-equiv=refresh content="{delay};'
                 f'url=/watch-frame?id={ident}">'
                 f'<script>new Image().src="/ran?id={ident}&r="+Math.random()'
                 f'</script><img src="data:," onerror=\'new Image().src='
                 f'"/ran?id={ident}&a="+Math.random()\'>')


@page("/ran")
def ran(request):
    return Reply("x", "text/plain")


# Scripts of other hosts

def beacon(request, name):
    """Return a script that sends the request /ran with a name."""
    query = urllib.parse.urlencode({"id": request.id, "name": name})
    return f"new Image().src={quote('/ran?' + query)};"


def ran_js(request, name, host):
    """Return the address of a script that sends the request /ran."""
    query = urllib.parse.urlencode({"id": request.id, "name": name})
    scheme = "https" if request.tls else "http"
    return f"{scheme}://{host}:{request.port}/ran.js?{query}"


@page("/ran.js")
def ran_js_file(request):
    return Reply(beacon(request, request.query["name"]), "text/javascript",
                 headers=(("Access-Control-Allow-Origin", "*"),))


@page("/script-names")
def script_names_page(request):
    """The page uses one script of each host in of=HOST,HOST."""
    return document(request, "Names", "".join(
        f'<script src="{html.escape(ran_js(request, host, host))}"></script>'
        for host in request.query["of"].split(",")))


@page("/script-ways")
def script_ways_page(request):
    """The page runs scripts of the host of=HOST in all ways."""
    def source(name, kind="text/javascript"):
        address = html.escape(ran_js(request, name, request.query["of"]))
        return f'<script type={kind} src="{address}"></script>'

    query = urllib.parse.urlencode({"id": request.id,
                                    "of": request.query["of"]})
    frame = ran_js(request, "", request.query["of"]).partition("/ran.js")[0]
    to = urllib.parse.quote(ran_js(request, "redirect", request.query["of"]))
    return document(
        request, "Ways",
        source("source") + source("module", "module")
        + f'<script src="/redirect?to={to}"></script>'
        f'<iframe srcdoc="{html.escape(source("srcdoc"))}"></iframe>'
        f'<iframe src="{frame}/script-frame?{html.escape(query)}"></iframe>'
        "<iframe id=w></iframe>",
        f"w.contentDocument.write({quote(source('written'))});"
        "w.contentDocument.close();addEventListener('load',()=>"
        f"import({quote(ran_js(request, 'import', request.query['of']))})"
        ".catch(()=>0).then(()=>show(T)))")


@page("/script-frame")
def script_frame(request):
    address = html.escape(ran_js(request, "frame-source", request.query["of"]))
    return Reply(f'<script>{beacon(request, "frame-inline")}</script>'
                 f'<script src="{address}"></script>')


@page("/open-window")
def open_window_page(request):
    """A click opens to=ADDRESS in a new window: how=open, link, ..."""
    to = request.query["to"]
    how = request.query["how"]
    if how == "link":
        return document(request, "Opener", f'{BUTTON}<a target=_blank '
                        f'href="{html.escape(to)}">link</a>')
    action = {"open": f"open({quote(to)})",
              "noopener": f"open({quote(to)},'_blank','noopener')",
              "later": "const w=open('');setTimeout(()=>w.location="
                       f"{quote(to)},300)"}[how]
    return document(request, "Opener", f"{BUTTON}<button id=b>click</button>",
                    f"b.onclick=()=>{{{action}}}")


@page("/script-popup")
def script_popup_page(request):
    """A click writes a page with a script of of=HOST into a window."""
    address = html.escape(ran_js(request, "source", request.query["of"]))
    text = (f'<title>Popup</title><script src="{address}"></script><script>'
            f'{beacon(request, "inline")}document.title="Written"</script>')
    return document(request, "Opener", f"{BUTTON}<button id=b>click</button>",
                    "b.onclick=()=>{const w=open('');"
                    f"w.document.write({quote(text)});w.document.close()}}")


# Cookies, storage and transport security

@page("/cookie")
def cookie_page(request):
    reply = document(request, "Cookie")
    reply.headers = (("Set-Cookie", "sess=1"),
                     ("Set-Cookie", "keep=2; Max-Age=99999"))
    return reply


@page("/cookie-names")
def cookie_names_page(request):
    """Cookies with markup in the name and in the value."""
    reply = document(request, "Cookie names")
    reply.headers = (
        ("Set-Cookie", "m=1; Max-Age=9999"),
        ("Set-Cookie", "z&'<xi>=<xi>&'v; Max-Age=9999; Path=/"))
    return reply


@page("/cookie-a")
def cookie_a_page(request):
    reply = document(request, "Cookie a")
    reply.headers = (("Set-Cookie", "a=1; Max-Age=9999"),)
    return reply


@page("/cookie-list")
def cookie_list_page(request):
    """The title lists the cookies that the browser sent."""
    names = sorted(part.strip() for part in request.cookie.split(";"))
    return document(request, "Sent", "", f"T+=' '+{quote('|'.join(names))}")


@page("/cache-storage")
def cache_storage_page(request):
    return document(request, "Storage", "", """(async()=>{
        if(!("caches" in window)){show("Cache none");return}
        const c=await caches.open("x"),m=await c.match("/id");
        if(m){show("Cache "+await m.text());return}
        await c.put("/id",new Response("old"));show("Cache new")
        })().catch(e=>show("Cache error "+e))""")


@page("/other-storage")
def other_storage_page(request):
    return document(request, "Storage", "", """(async()=>{let r=[];
        try{const d=await navigator.storage.getDirectory();
        await d.getFileHandle("x",{create:true});r.push("files")}
        catch(e){r.push("no files")}
        try{await new Promise((a,b)=>{const q=indexedDB.open("d");
        q.onsuccess=a;q.onerror=b});r.push("database")}
        catch(e){r.push("no database")}
        show(r.join(", "))})()""")


@page("/hsts")
def hsts_page(request):
    reply = document(request, "Transport")
    reply.headers = (("Strict-Transport-Security", "max-age=9999"),)
    return reply


@page("/insecure-parts")
def insecure_parts_page(request):
    """A script and an image from an address without TLS: from=ADDRESS."""
    address = html.escape(request.query["from"])
    return document(request, "Parts",
                    f'<script src="{address}/insecure.js"></script>'
                    f'<img src="{address}/image?id=insecure">')


@page("/insecure.js")
def insecure_js(request):
    return Reply('addEventListener("load",()=>T+=" insecure")',
                 "text/javascript")


# Colours

@page("/colors")
def colors_page(request):
    """The page has its own colours for a dark theme."""
    return document(
        request, "Colors",
        "<style>body{background:#eee}@media(prefers-color-scheme:dark){"
        "body{background:#123456;color:#fff}}</style><p>text",
        'T=matchMedia("(prefers-color-scheme:dark)").matches?"Dark":"Light"')


@page("/slow-colors")
def slow_colors_page(request):
    time.sleep(1.5)
    return colors_page(request)


@page("/scheme")
def scheme_page(request):
    """The page accepts the default colours of a dark theme."""
    return document(request, "Scheme",
                    '<meta name=color-scheme content="light dark">'
                    "<p>scheme text<p><input value=field>")


@page("/dark-link")
def dark_link_page(request):
    return document(request, "Dark link",
                    '<style>:root{color-scheme:dark}</style>'
                    '<p><a href="/form">visited link here</a>')


# Titles with special characters

@page("/title-markup")
def title_markup_page(request):
    return document(request, "<xi>&amp;'\" #1 C\\")


@page("/title-hash")
def title_hash_page(request):
    return document(request, "Two # <xi>")


@page("/title-lines")
def title_lines_page(request):
    return Reply("<title>line&#10;two</title>")


@page("/title-script")
def title_script_page(request):
    """The title is markup that runs a script if a page does not escape it."""
    return document(request,
                    "<img src=x onerror=\"document.title='ESCAPED'\">",
                    '<img src="/slow-image">')


@page("/quote'onmouseover='document.title=/ESCAPED/.source'x='")
def address_script_page(request):
    """The address leaves an attribute if a page does not escape it."""
    return document(request, "Quote", '<img src="/slow-image">')


@page("/internal-frames")
def internal_frames_page(request):
    return document(request, "Internal frames",
                    '<iframe src="xxxt://1"></iframe>'
                    '<iframe src="xxxt://6"></iframe>')


def quote(text):
    """Return the text as a JavaScript string for a script element."""
    return '"' + "".join(f"\\u{ord(char):04x}" if char in '<>&"\\' else char
                         for char in text) + '"'


def connect(port):
    """Return a connection to a listener of the tests.

    On OpenBSD, connect() without a time limit can sleep forever, also when
    the connection is there.  With a limit, Python uses poll() instead.
    """
    peer = socket.create_connection((ADDRESS, port), 60)
    peer.settimeout(None)
    return peer


class Handler(http.server.BaseHTTPRequestHandler):
    """Send a page, or forward a proxy request to this server."""

    def do_POST(self):
        self.do_GET(self.rfile.read(int(self.headers["Content-Length"])))

    def do_GET(self, data=b""):
        parts = urllib.parse.urlsplit(self.path)
        request = Request(
            path=urllib.parse.unquote(parts.path),
            query=dict(urllib.parse.parse_qsl(parts.query)),
            address=self.path, headers=self.headers,
            port=self.server.server_address[1],
            tls=getattr(self.connection, "version", lambda: None)(),
            proxied=bool(parts.scheme), time=time.time(), data=data)
        self.server.log.append(request)

        if request.path == "/go":
            self.server.go.wait(60)
        make = PAGES.get(request.path)
        reply = make(request) if make else Reply(status=404)
        with contextlib.suppress(OSError):      # the browser stopped the load
            self.send(reply)

    def send(self, reply):
        body = reply.body
        if isinstance(body, str):
            body = body.encode()
        self.send_response(reply.status)
        self.send_header("Content-Type", reply.type)
        self.send_header("Cache-Control", "no-store")
        if isinstance(body, bytes):
            self.send_header("Content-Length", str(len(body)))
            body = [body]
        for name, value in reply.headers:
            self.send_header(name, value)
        self.end_headers()
        self.wfile.flush()
        for part in body:
            self.wfile.write(part)
            self.wfile.flush()

    def do_CONNECT(self):
        self.server.log.append(Request(
            path="CONNECT", query={}, address=self.path, headers=self.headers,
            port=self.server.server_address[1],
            tls=getattr(self.connection, "version", lambda: None)(),
            proxied=True, time=time.time()))
        port = int(self.path.rpartition(":")[2])
        with connect(port) as peer:
            self.send_response(200)
            self.end_headers()
            join(self.connection, peer)
        self.close_connection = True

    def log_message(self, *arguments):
        pass


def join(one, two):
    """Copy the data between two sockets until both sides are done."""
    def copy(source, target):
        with contextlib.suppress(OSError):
            while data := source.recv(65536):
                target.sendall(data)
        with contextlib.suppress(OSError):
            target.shutdown(socket.SHUT_WR)
    back = threading.Thread(target=copy, args=(two, one), daemon=True)
    back.start()
    copy(one, two)
    back.join()


class Listener(http.server.ThreadingHTTPServer):
    daemon_threads = True
    request_queue_size = 128    # a page opens many connections at the same time

    def handle_error(self, request, client_address):
        pass            # a stopped load, or a certificate that is refused


class Server:
    """All listeners of one test."""

    def __init__(self, certificates):
        self.certificates = certificates
        self.log = []
        self.go = threading.Event()     # permits the answer of /go
        self.port = self.listen()
        self.tls_ports = {}

    def listen(self, certificate=None):
        listener = Listener((ADDRESS, 0), Handler)
        listener.log = self.log
        listener.go = self.go
        if certificate:
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(f"{self.certificates}/{certificate}.pem")
            listener.socket = context.wrap_socket(
                listener.socket, server_side=True,
                do_handshake_on_connect=False)
        threading.Thread(target=listener.serve_forever, daemon=True).start()
        return listener.server_address[1]

    def tls_port(self, certificate):
        if certificate not in self.tls_ports:
            self.tls_ports[certificate] = self.listen(certificate)
        return self.tls_ports[certificate]

    def url(self, path="", host=SITE, tls=None, **query):
        """Return the address of a page.  tls is the name of a certificate."""
        if tls:
            address = f"https://{host}:{self.tls_port(tls)}{path}"
        else:
            address = f"http://{host}:{self.port}{path}"
        if query:
            address += "?" + urllib.parse.urlencode(
                query, quote_via=urllib.parse.quote)
        return address

    def requests(self, path=None, **query):
        """Return the recorded requests for the path and the query."""
        return [request for request in list(self.log)
                if path in (None, request.path)
                and query.items() <= request.query.items()]


class ClosedPort:
    """A port that refuses connections until open() starts a server on it.

    No socket keeps the port: OpenBSD gives no answer on a port that has a
    socket which does not listen.
    """

    def __init__(self):
        with socket.socket() as free:
            free.bind((ADDRESS, 0))
            self.port = free.getsockname()[1]

    def open(self):
        listener = http.server.ThreadingHTTPServer(
            (ADDRESS, self.port), Handler)
        listener.log = []
        threading.Thread(target=listener.serve_forever, daemon=True).start()


class SocksProxy:
    """A SOCKS 4, 4a and 5 proxy.

    self.log holds (version, host) for each connection.  The host shows if the
    browser or the proxy looks for the address of the name.
    """

    def __init__(self):
        self.log = []
        self.socket = socket.create_server((ADDRESS, 0))
        self.port = self.socket.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            client, _ = self.socket.accept()
            threading.Thread(target=self.handle, args=(client,),
                             daemon=True).start()

    def handle(self, client):
        with client, client.makefile("rb") as stream:
            version = stream.read(1)
            if version == b"\5":
                stream.read(stream.read(1)[0])          # login methods
                client.sendall(b"\5\0")
                kind = stream.read(4)[3]
                if kind == 1:
                    host = socket.inet_ntoa(stream.read(4))
                elif kind == 3:
                    host = stream.read(stream.read(1)[0]).decode()
                else:
                    host = socket.inet_ntop(socket.AF_INET6, stream.read(16))
                port, = struct.unpack("!H", stream.read(2))
                name, accept = "5", b"\5\0\0\1" + bytes(6)
            elif version == b"\4":
                stream.read(1)
                port, = struct.unpack("!H", stream.read(2))
                address = stream.read(4)
                self.read_text(stream)                  # user name
                name, host = "4", socket.inet_ntoa(address)
                if address[:3] == b"\0\0\0" and address[3]:
                    name, host = "4a", self.read_text(stream)
                accept = b"\0\x5a" + bytes(6)
            else:
                return
            self.log.append((name, host))
            with connect(port) as peer:
                client.sendall(accept)
                join(client, peer)

    @staticmethod
    def read_text(stream):
        text = b""
        while (char := stream.read(1)) not in (b"\0", b""):
            text += char
        return text.decode()
