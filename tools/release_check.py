"""The number of the newest release of one of the two projects, asked of GitHub.

The same file is in both: the mod's dsloader/releasecheck.py and Dark Sun Recompiled's tools/release_check.py
(its tests compare them). Change both together.

What is asked is the address of the "latest release" page, which GitHub answers with where that page is
(.../releases/tag/v3.0.1). The page itself isn't fetched, nothing is downloaded, and nothing is sent about the
player, their version or their PC. The answer is not trusted: only one that is an address of that very project's
releases counts, and only its three numbers are used. Whatever goes wrong, there is no answer (None), never an error."""
import re
import sys

OWNER = "https://github.com/daaki85/"
MOD, RECOMPILED = "darksun-obsidian-edition", "darksun-recompiled"
TIMEOUT = 8  # seconds without a word from GitHub
# (where Linux systems keep the certificates, for a Python made to look in another place)
CERTIFICATES = ("/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem")


def page(project):
    """PROJECT's page of its newest release: what is asked, and what a player is sent to."""
    return f"{OWNER}{project}/releases/latest"


def numbers(text):
    """The version TEXT names ("3.0.1") as three numbers, or None."""
    found = re.fullmatch(r"([0-9]{1,4})\.([0-9]{1,4})\.([0-9]{1,4})", text or "")
    return tuple(int(n) for n in found.groups()) if found else None


def in_address(project, address):
    """The version in ADDRESS, "3.0.1", when it is the page of a release of PROJECT; else None."""
    found = re.fullmatch(re.escape(f"{OWNER}{project}/releases/tag/v") + r"([0-9.]{5,14})(?:-alpha)?", address or "")
    return ".".join(map(str, numbers(found[1]))) if found and numbers(found[1]) else None


def _open(address):
    """What ADDRESS is answered with: the Location it sends to, or None."""
    import ssl  # (here: a Python without it has no answer, and no other start is slower for them)
    import urllib.error
    import urllib.request

    class Stay(urllib.request.HTTPRedirectHandler):
        def redirect_request(self, *_args):  # (the answer wanted is the address itself: not followed)
            return None
    trust = ssl.create_default_context()
    for path in CERTIFICATES:
        try:
            trust.load_verify_locations(path)
        except OSError:  # (not there, or not readable; ssl.SSLError is one too)
            pass
    ask = urllib.request.Request(address, method="HEAD", headers={"User-Agent": "Dark-Sun-release-check"})
    opener = urllib.request.build_opener(Stay, urllib.request.HTTPSHandler(context=trust))
    try:
        opener.open(ask, timeout=TIMEOUT).close()
    except urllib.error.HTTPError as answer:
        with answer:
            return answer.headers.get("Location") if answer.code in (301, 302, 303, 307, 308) else None
    return None


def newest(project):
    """PROJECT's newest release, "3.0.1"; None with no internet, no answer in time or an answer that isn't one."""
    try:
        return in_address(project, _open(page(project)))
    except Exception:  # (whatever the net sends: a missing answer is never the player's trouble)
        return None


def newer(project, mine):
    """PROJECT's newest release when it is newer than the version MINE; else None."""
    here, there = numbers(mine), newest(project) if numbers(mine) else None
    return there if there and numbers(there) > here else None


if __name__ == "__main__":  # (Dark Sun Recompiled's picker: PROJECT MINE; the newer version is the one line written)
    import os
    import threading
    clock = threading.Timer(20, os._exit, (0,))  # (an answer that comes a byte at a time never runs into TIMEOUT)
    clock.daemon = True
    clock.start()
    found = newer(sys.argv[1], sys.argv[2])
    if found:
        print(found, flush=True)
