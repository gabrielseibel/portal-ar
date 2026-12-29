"""Downloads the surfaces from Poly Haven (CC0, free for any use). Needs pillow and numpy. The files are already in this folder; run it only to add or renew."""
import io, json, os, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); SLUGS = sys.argv[1:] or ['asphalt_02', 'withered_grass', 'rock_face_03', 'castle_brick_07', 'weathered_planks', 'painted_plaster_wall', 'roof_slates_02', 'bark_brown_02', 'corrugated_iron', 'rusty_metal_02']
def load(u): return urllib.request.urlopen(urllib.request.Request(u, headers={'User-Agent': 'uptown-haul-game/1.0'}), timeout=30).read()
def one(slug):
    f = json.loads(load('https://api.polyhaven.com/files/' + slug)); a = None
    for kind, src in (('diff', next(f[k] for k in f if k.lower().startswith(('diff', 'col')))), ('nor', f['nor_gl']), ('arm', f['arm'])):
        im = Image.open(io.BytesIO(load(src['1k']['jpg']['url']))).convert('RGB'); im.save(os.path.join(HERE, f'{slug}_{kind}.jpg'), quality=86, optimize=True)
        if kind == 'diff': x = (np.asarray(im, float) / 255) ** 2.2; a = float((x @ [.30, .59, .11]).mean())
    print(slug, round(a, 3)); return slug, a
p = os.path.join(HERE, 'averages.json'); table = json.load(open(p)) if os.path.exists(p) else {}
with ThreadPoolExecutor(5) as ex: table.update(ex.map(one, SLUGS))
json.dump(table, open(p, 'w'), indent=1)
