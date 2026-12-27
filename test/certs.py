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

"""Make the certificates of the test servers.  They live as long as the run."""

import os
import subprocess

# The name of the certificate, its host names, and who signs it.
CERTIFICATES = {
    # signed by the test authority
    "signed": (["localhost", "other.test", "127.0.0.1"], "ca"),
    # signed by itself: the browser has no reason to trust it
    "self": (["localhost"], None),
    # more than 64 KB as text, to find a buffer that is too small
    "large": (["localhost"] + [f"host-with-a-long-name-{i:05}.example.test"
                               for i in range(1500)], None),
    # a host name with markup, for the page about the certificate
    "markup": (["localhost", "<xi>x"], None),
}


def openssl(directory, *arguments):
    result = subprocess.run(["openssl", *arguments], cwd=directory,
                            capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(f"openssl {arguments[0]} failed:\n{result.stderr}")


def write_config(path, name, extensions):
    with open(path, "w", encoding="utf-8") as file:
        file.write("[req]\ndistinguished_name=dn\nx509_extensions=ext\n"
                   f"prompt=no\n[dn]\nCN={name}\n[ext]\n" + extensions)


def der(tag, data):
    """Return one DER element."""
    size = len(data)
    if size < 128:
        return bytes([tag, size]) + data
    length = size.to_bytes((size.bit_length() + 7) // 8, "big")
    return bytes([tag, 128 + len(length)]) + length + data


def alternative_names(hosts):
    """Return the extension as bytes: LibreSSL refuses markup in a name."""
    names = b"".join(
        der(0x87, bytes(map(int, host.split(".")))) if host[0].isdigit()
        else der(0x82, host.encode()) for host in hosts)
    return "DER:" + der(0x30, names).hex(":")


def make(directory):
    """Write NAME.crt (certificate) and NAME.pem (with the key)."""
    write_config(os.path.join(directory, "ca.cnf"), "Test Authority",
                 "basicConstraints=critical,CA:TRUE\n"
                 "keyUsage=critical,keyCertSign,cRLSign\n"
                 "subjectKeyIdentifier=hash\n")
    openssl(directory, "req", "-x509", "-newkey", "rsa:2048", "-nodes",
            "-sha256", "-days", "30", "-config", "ca.cnf", "-keyout",
            "ca.key", "-out", "ca.crt")

    for name, (hosts, signer) in CERTIFICATES.items():
        config = f"{name}.cnf"
        write_config(os.path.join(directory, config), hosts[0],
                     f"subjectAltName={alternative_names(hosts)}\n"
                     "extendedKeyUsage=serverAuth\n")
        request = ["req", "-newkey", "rsa:2048", "-nodes", "-sha256",
                   "-config", config, "-keyout", f"{name}.key"]
        if signer:
            openssl(directory, *request, "-new", "-out", f"{name}.csr")
            openssl(directory, "x509", "-req", "-in", f"{name}.csr", "-sha256",
                    "-days", "30", "-CA", f"{signer}.crt", "-CAkey",
                    f"{signer}.key", "-CAcreateserial", "-extfile", config,
                    "-extensions", "ext", "-out", f"{name}.crt")
        else:
            openssl(directory, *request, "-x509", "-days", "30", "-out",
                    f"{name}.crt")
        with open(os.path.join(directory, f"{name}.pem"), "wb") as pem:
            for part in (f"{name}.crt", f"{name}.key"):
                with open(os.path.join(directory, part), "rb") as file:
                    pem.write(file.read())
