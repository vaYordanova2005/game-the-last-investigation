"""
Downloads the wood of the opening scene (Tools/make_opening_film.py) from Poly Haven, all CC0, as
Blender files with 1k textures, into Art/Source/OpeningTrees/<name>/. About 350 MB.

    python Tools/fetch_opening_trees.py
"""
import hashlib
import json
import os
import urllib.request
from concurrent.futures import ThreadPoolExecutor

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Art", "Source", "OpeningTrees")
NAMES = ("fir_tree_01", "fir_sapling_medium", "fern_02", "shrub_02", "grass_medium_01")
AGENT = {"User-Agent": "asset-fetch/1.0"}


def read(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=120) as r:
        return r.read()


def fetch(job):
    path, url, md5 = job
    if not os.path.abspath(path).startswith(OUT + os.sep):
        raise ValueError("outside the folder: " + path)
    if not url.startswith("https://dl.polyhaven.org/"):
        raise ValueError("not Poly Haven: " + url)
    if os.path.exists(path) and hashlib.md5(open(path, "rb").read()).hexdigest() == md5:
        return 0
    data = read(url)
    if hashlib.md5(data).hexdigest() != md5:
        raise ValueError("bad checksum: " + path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    return len(data)


def main():
    jobs = []
    for name in NAMES:
        entry = json.loads(read("https://api.polyhaven.com/files/" + name))["blend"]["1k"]["blend"]
        jobs.append((os.path.join(OUT, name, name + ".blend"), entry["url"], entry["md5"]))
        for relative, item in entry.get("include", {}).items():
            jobs.append((os.path.join(OUT, name, relative.replace("/", os.sep)), item["url"], item["md5"]))
    with ThreadPoolExecutor(6) as pool:
        print("fetched {} files, {:.0f} MB".format(len(jobs), sum(pool.map(fetch, jobs)) / 1e6))


if __name__ == "__main__":
    main()
