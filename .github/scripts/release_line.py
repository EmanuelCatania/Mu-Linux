#!/usr/bin/env python3
"""A qué línea pertenece un tag y si le toca mover `latest` en Docker Hub.

Cada línea (0.97, 0.98, 0.99...) publica en sus propios repos de Docker Hub:

    0.97.xx -> mu-linux-97k, mu-linux-97k-mysql, mu-linux-97k-web, ...
    0.98.xx -> mu-linux-98,  mu-linux-98-mysql,  mu-linux-98-web,  ...

Así la lista de tags de cada repo queda en orden y `latest` nunca cambia de
línea: un arreglo de la 0.97 publicado después de la 0.98 sólo mueve el de la
0.97. Dentro de una línea, `latest` sólo avanza: volver a publicar un tag viejo
no lo hace retroceder.

Escribe base=, name=, line= y latest= en $GITHUB_OUTPUT. Sin dependencias.
"""
import argparse
import json
import os
import re
import sys
import urllib.request

TAG_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")


def parse(tag):
    m = TAG_RE.match(tag)
    if not m:
        raise ValueError("el tag %r no es una versión (por ejemplo 0.97.59)" % tag)
    return tuple(int(n) for n in m.groups())


def line_of(tag):
    """(línea, base de las imágenes, nombre que se muestra)."""
    major, minor, _ = parse(tag)
    line = "%d.%02d" % (major, minor)
    if line == "0.97":
        return line, "mu-linux-97k", "0.97k"
    digits = "%02d" % minor if major == 0 else "%d%02d" % (major, minor)
    return line, "mu-linux-" + digits, line


def is_newest(tag, releases):
    """True si ninguna Release estable de la misma línea es más nueva que tag."""
    mine = parse(tag)
    for r in releases:
        if r.get("draft") or r.get("prerelease") or not TAG_RE.match(r["tag_name"]):
            continue
        other = parse(r["tag_name"])
        if other[:2] == mine[:2] and other > mine:
            return False
    return True


def fetch_releases(repo, token):
    out, page = [], 1
    while True:
        request = urllib.request.Request(
            "https://api.github.com/repos/%s/releases?per_page=100&page=%d" % (repo, page),
            headers={"Accept": "application/vnd.github+json", "User-Agent": "mu-linux-release"})
        if token:
            request.add_header("Authorization", "Bearer " + token)
        with urllib.request.urlopen(request, timeout=60) as response:
            data = json.load(response)
        if not data:
            return out
        out.extend(data)
        page += 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--tag", required=True)
    ap.add_argument("--latest", choices=["true", "false"], required=True,
                    help="false: no mover latest (prerelease o pedido a mano)")
    ap.add_argument("--repo", default=os.environ.get("GITHUB_REPOSITORY", ""))
    a = ap.parse_args()
    try:
        line, base, name = line_of(a.tag)
    except ValueError as e:
        sys.exit(str(e))
    latest = a.latest == "true" and is_newest(a.tag, fetch_releases(a.repo, os.environ.get("GITHUB_TOKEN")))
    text = "base=%s\nname=%s\nline=%s\nlatest=%s\n" % (base, name, line, "true" if latest else "false")
    sys.stdout.write(text)
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f:
            f.write(text)


if __name__ == "__main__":
    main()
