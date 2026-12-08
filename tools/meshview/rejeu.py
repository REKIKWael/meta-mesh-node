#!/usr/bin/env python3
"""Rejoue les documents relevés sur les nœuds, pour essayer meshview sans QEMU.

Chaque nœud du fichier d'échantillons répond sur 127.0.0.1:<port de base + numéro>,
comme mesh-statusd derrière la redirection de QEMU. Les compteurs des ports avancent
au rythme des flux vidéo abonnés (1 Mbit/s par abonnement), relevés toutes les 5 s
comme le fait le démon.

  python3 rejeu.py                       # nœuds sur les ports 2401 à 2404
  python3 rejeu.py --panne 3:20:40       # node-3 en panne de t=20 s à t=40 s
  meshview --nodes 1=127.0.0.1:2401,2=127.0.0.1:2402,3=127.0.0.1:2403,4=127.0.0.1:2404
"""

import argparse
import asyncio
import copy
import json
import pathlib
import time

FLUX = 125_000          # octets/s d'un flux vidéo simulé (1 Mbit/s)
RELEVE = 5.0            # le démon relance ses outils toutes les 5 s au plus
DELAI_PERTE = 7.0       # meshd déclare un pair perdu 7 s après son dernier message
DELAI_RETOUR = 5.0      # et le voit revenir quelques secondes après son redémarrage


def charger(fichier):
    """Premier document de chaque nœud dans le fichier d'échantillons."""
    docs = {}
    for ligne in pathlib.Path(fichier).read_text(encoding="utf-8").splitlines():
        if ligne.strip():
            doc = json.loads(ligne)["doc"]
            docs.setdefault(doc["id"], doc)
    return docs


ULA = "fd25:803c:29e7"  # préfixe IPv6 du maillage (node-identity, étape 3)


def inventaire(noeud):
    """Équipements de mesh-lan-sim et leurs adresses sur le nœud (image de dev)."""
    n = noeud

    def adresses(vlan, k):
        return [f"10.{vlan}.{n}.{k}/16", f"{ULA}:{vlan}::{n}:{k}/64"]

    return [
        {"device": "cam1", "port": "vid-cam1", "addresses": adresses(20, 1)},
        {"device": "cam2", "port": "vid-cam2", "addresses": adresses(20, 2)},
        {"device": "calc", "port": "cmd-calc", "addresses": adresses(10, 1)},
    ] + [
        {"device": f"poste{k}", "port": f"trk-poste{k}",
         "addresses": adresses(10, 10 + k) + adresses(20, 10 + k)}
        for k in (1, 2, 3)
    ]


class Rejeu:
    def __init__(self, docs, panne):
        self.docs = docs
        self.panne = panne          # (nœud, début, fin) ou None
        self.debut = time.monotonic()

    def en_panne(self, noeud, t):
        return self.panne is not None and noeud == self.panne[0] and self.panne[1] <= t < self.panne[2]

    def document(self, noeud):
        t = time.monotonic() - self.debut
        doc = copy.deepcopy(self.docs[noeud])

        # Adresses du nœud et inventaire : absents des échantillons, relevés
        # avant qu'ils existent ; ceux que donnent node-identity et mesh-lan-sim
        doc.setdefault("addresses", [
            {"family": "inet", "local": f"10.99.0.{noeud}", "prefixlen": 24, "scope": "global"},
            {"family": "inet6", "local": f"{ULA}::{noeud}", "prefixlen": 64, "scope": "global"},
            {"family": "inet6", "local": f"fe80::ff:fe00:{noeud}00", "prefixlen": 64, "scope": "link"},
        ])
        doc.setdefault("devices", inventaire(noeud))

        # Sorties des outils : relevées toutes les RELEVE secondes
        t_releve = RELEVE * int(t // RELEVE)
        doc["tools_age_ms"] = int((t - t_releve) * 1000)

        # Compteurs : chaque abonnement envoie un flux sur son port ; une source
        # vidéo envoie dès qu'un poste du nœud est abonné à son groupe
        abonnements = [a for m in doc["mdb"] for a in m["mdb"]]
        for port in doc["ports"]:
            stats = port["stats64"]
            n_tx = sum(1 for a in abonnements if a["port"] == port["ifname"])
            stats["tx"]["bytes"] += int(FLUX * n_tx * t_releve)
            if port["ifname"].startswith("vid-cam"):
                groupe = "239.1.1." + port["ifname"][len("vid-cam"):]
                if any(a["grp"] == groupe for a in abonnements):
                    stats["rx"]["bytes"] += int(FLUX * t_releve)

        # Ce que les autres nœuds disent du nœud en panne
        if self.panne is not None and doc["meshd"]:
            p_noeud, p_debut, p_fin = self.panne
            for pair in doc["meshd"]["peers"]:
                if pair["id"] != p_noeud:
                    continue
                if p_debut + DELAI_PERTE <= t < p_fin + DELAI_RETOUR:
                    pair["state"] = "lost"
                elif t >= p_fin + DELAI_RETOUR:
                    pair["boot"] = (pair["boot"] + 1) % 2**32        # meshd a redémarré
                    pair["uptime"] = int(t - p_fin)
        return doc

    async def servir(self, noeud, lecteur, ecrivain):
        t = time.monotonic() - self.debut
        if not self.en_panne(noeud, t):     # en panne : fermeture sans données, comme QEMU
            ecrivain.write(json.dumps(self.document(noeud), separators=(",", ":")).encode() + b"\n")
            await ecrivain.drain()
        ecrivain.close()


async def principal(args):
    rejeu = Rejeu(charger(args.fichier), args.panne)
    serveurs = []
    for noeud in sorted(rejeu.docs):
        port = args.port_base + noeud
        serveurs.append(await asyncio.start_server(
            lambda l, e, n=noeud: rejeu.servir(n, l, e), "127.0.0.1", port))
        print(f"node-{noeud} : 127.0.0.1:{port}", flush=True)
    await asyncio.gather(*(s.serve_forever() for s in serveurs))


def panne(texte):
    noeud, debut, fin = (int(x) for x in texte.split(":"))
    return noeud, debut, fin


if __name__ == "__main__":
    ici = pathlib.Path(__file__).resolve().parent
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--fichier", default=ici / "tests" / "data" / "echantillons.jsonl")
    p.add_argument("--port-base", type=int, default=2400)
    p.add_argument("--panne", type=panne, help="nœud:début:fin, en secondes depuis le lancement")
    try:
        asyncio.run(principal(p.parse_args()))
    except KeyboardInterrupt:
        pass
