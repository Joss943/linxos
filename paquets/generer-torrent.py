#!/usr/bin/env python3
"""Générateur autonome de fichier .torrent (BEP-3 / BEP-19) et lien magnet pour Lynx OS.

Aucune dépendance externe : bibliothèque standard Python 3 uniquement.
Lit l'ISO par blocs de 2 Mio (mémoire constante < 5 Mio même pour une ISO de 4 Gio).
"""
import argparse
import hashlib
import os
import sys
import tempfile
import time
import urllib.parse

TRACKERS_DEFAUT = [
    "udp://tracker.opentrackr.org:1337/announce",
    "udp://open.stealth.si:80/announce",
    "udp://tracker.torrent.eu.org:451/announce",
    "https://tracker.tamersunion.org:443/announce",
]


def bencode(obj) -> bytes:
    if isinstance(obj, bool):
        raise TypeError("bool non supporté en bencode")
    if isinstance(obj, int):
        return f"i{obj}e".encode("ascii")
    if isinstance(obj, bytes):
        return f"{len(obj)}:".encode("ascii") + obj
    if isinstance(obj, str):
        b = obj.encode("utf-8")
        return f"{len(b)}:".encode("ascii") + b
    if isinstance(obj, list):
        return b"l" + b"".join(bencode(x) for x in obj) + b"e"
    if isinstance(obj, dict):
        items = []
        for k, v in obj.items():
            kb = k.encode("utf-8") if isinstance(k, str) else k
            items.append((kb, v))
        items.sort(key=lambda kv: kv[0])
        out = [b"d"]
        for kb, v in items:
            out.append(bencode(kb))
            out.append(bencode(v))
        out.append(b"e")
        return b"".join(out)
    raise TypeError(f"Type non bincodable : {type(obj)!r}")


def generer_torrent(
    chemin_iso: str,
    chemin_torrent: str,
    chemin_magnet: str | None = None,
    piece_len: int = 2 * 1024 * 1024,
    trackers: list[str] | None = None,
    webseeds: list[str] | None = None,
    commentaire: str = "Lynx OS (Debian 13 Trixie) — ISO officielle",
) -> tuple[str, int, int]:
    if not os.path.isfile(chemin_iso):
        raise FileNotFoundError(f"Fichier introuvable : {chemin_iso}")
    taille = os.path.getsize(chemin_iso)
    if taille <= 0:
        raise ValueError(f"Fichier vide : {chemin_iso}")
    nom = os.path.basename(chemin_iso)
    trackers = list(trackers) if trackers else list(TRACKERS_DEFAUT)

    pieces = bytearray()
    nb_pieces = 0
    with open(chemin_iso, "rb") as f:
        while True:
            bloc = f.read(piece_len)
            if not bloc:
                break
            pieces.extend(hashlib.sha1(bloc).digest())
            nb_pieces += 1

    info = {
        "length": taille,
        "name": nom,
        "piece length": piece_len,
        "pieces": bytes(pieces),
    }
    info_bencode = bencode(info)
    info_hash = hashlib.sha1(info_bencode).hexdigest()

    meta = {
        "announce": trackers[0],
        "announce-list": [[t] for t in trackers],
        "comment": commentaire,
        "created by": "Lynx OS (generer-torrent.py)",
        "creation date": int(time.time()),
        "info": info,
    }
    if webseeds:
        meta["url-list"] = list(webseeds)

    with open(chemin_torrent, "wb") as out:
        out.write(bencode(meta))

    params = [
        ("xt", f"urn:btih:{info_hash}"),
        ("dn", nom),
        ("xl", str(taille)),
    ]
    for t in trackers:
        params.append(("tr", t))
    for w in (webseeds or []):
        params.append(("ws", w))
    magnet = "magnet:?" + "&".join(
        f"{k}={urllib.parse.quote(v, safe=':' if k == 'xt' else '')}" for k, v in params
    )

    if chemin_magnet:
        with open(chemin_magnet, "w", encoding="utf-8", newline="\n") as mf:
            mf.write(magnet + "\n")

    return info_hash, nb_pieces, taille


def autotest() -> None:
    assert bencode(42) == b"i42e"
    assert bencode("lynx") == b"4:lynx"
    assert bencode([1, "a"]) == b"li1e1:ae"
    assert bencode({"b": 2, "a": 1}) == b"d1:ai1e1:bi2ee"
    with tempfile.TemporaryDirectory() as td:
        iso = os.path.join(td, "lynxos-test.iso")
        tor = os.path.join(td, "lynxos-test.iso.torrent")
        mag = os.path.join(td, "MAGNET.txt")
        contenu = b"LynxOS" * 10000
        with open(iso, "wb") as f:
            f.write(contenu)
        ih, np, sz = generer_torrent(
            iso,
            tor,
            mag,
            piece_len=16384,
            webseeds=["https://example.invalid/lynxos-test.iso"],
        )
        assert len(ih) == 40
        assert sz == len(contenu)
        assert np == (len(contenu) + 16383) // 16384
        raw = open(tor, "rb").read()
        assert raw.startswith(b"d") and raw.endswith(b"e")
        assert b"url-list" in raw
        m = open(mag, encoding="utf-8").read().strip()
        assert m.startswith(f"magnet:?xt=urn:btih:{ih}&dn=lynxos-test.iso")
        assert "&ws=https%3A" in m
    print("generer-torrent.py : autotest OK")


def main() -> int:
    p = argparse.ArgumentParser(description="Génère un .torrent et un lien magnet pour une ISO Lynx OS")
    p.add_argument("iso", nargs="?", help="Chemin du fichier ISO")
    p.add_argument("--sortie", help="Fichier .torrent de sortie (défaut : <iso>.torrent)")
    p.add_argument("--magnet", help="Fichier texte où écrire le lien magnet")
    p.add_argument("--piece-kio", type=int, default=2048, help="Taille des pièces en Kio (défaut : 2048)")
    p.add_argument("--webseed", action="append", default=[], help="URL HTTP WebSeed (BEP-19), répétable")
    p.add_argument("--commentaire", default="Lynx OS (Debian 13 Trixie) — ISO officielle")
    p.add_argument("--test", action="store_true", help="Exécute les tests internes")
    args = p.parse_args()

    if args.test:
        autotest()
        return 0
    if not args.iso:
        p.error("Fichier ISO requis (ou --test)")
    sortie = args.sortie or (args.iso + ".torrent")
    ih, np, sz = generer_torrent(
        args.iso,
        sortie,
        args.magnet,
        piece_len=args.piece_kio * 1024,
        webseeds=args.webseed,
        commentaire=args.commentaire,
    )
    print(f"Torrent : {sortie} ({sz} octets, {np} pièces de {args.piece_kio} Kio, btih={ih})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
