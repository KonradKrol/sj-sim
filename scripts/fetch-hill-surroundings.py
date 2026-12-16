#!/usr/bin/env python3
"""Fetches the real ground and map around ski jumping hills for the 3D view.

For every hill listed below it writes, into source/jump3d/surroundings:
  <id>.json      where the hill lies, its axis, buildings, forests, roads and water, in metres east and north
  <id>-near.png  heights around the hill, 16-bit, about 6 m apart
  <id>-far.png   heights of the mountains around, 16-bit, about 100 m apart

The game reads these files only; it never goes to the network. Run this script again to refresh them.

Sources: Terrain Tiles on AWS Open Data (Terrarium format, made by Mapzen from SRTM, EU-DEM and national
models) and OpenStreetMap through the Overpass API. Map data (c) OpenStreetMap contributors, ODbL.

Usage: scripts/fetch-hill-surroundings.py [hill-id ...]
"""
import io, json, math, os, sys, time, urllib.parse, urllib.request
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'source', 'jump3d', 'surroundings')
CACHE = os.path.join(os.environ.get('XDG_CACHE_HOME', os.path.expanduser('~/.cache')), 'sjsim-terrain')
AGENT = 'sjsim-terrain-tool/1.0'
OVERPASS = ['https://overpass-api.de/api/interpreter', 'https://maps.mail.ru/osm/tools/overpass/api/interpreter',
            'https://overpass.private.coffee/api/interpreter']

# Roughly where each hill is; the script finds the hill itself on the map. "judges": the side of the
# judges' tower seen from the top of the inrun, as in reality.
HILLS = {
    'zakopane-hs140':    {'near': (49.2795, 19.9640), 'judges': 'right'},
    'wisla-hs134':       {'near': (49.6291, 18.9153), 'judges': 'left'},
    'planica-hs240':     {'near': (46.4775, 13.7215), 'judges': 'left'},
    'engelberg-hs140':   {'near': (46.8110, 8.4075), 'judges': 'right'},
    'lillehammer-hs140': {'near': (61.1235, 10.4925), 'judges': 'left'},
}
NEAR_SIZE, NEAR_STEP = 2400.0, 6.0      # metres
FAR_SIZE, FAR_STEP = 40000.0, 100.0
MAP_RADIUS = 1100.0                     # buildings, forests, roads and water this far from the hill


def fetch(url, data=None, tries=7):
    wait = 4.0
    for attempt in range(tries):
        try:
            request = urllib.request.Request(url, data=data, headers={'User-Agent': AGENT})
            with urllib.request.urlopen(request, timeout=180) as response:
                return response.read()
        except Exception as error:  # busy servers answer 429, 502 or 504: try again later
            if attempt == tries - 1:
                raise
            print(f'  retry in {wait:.0f} s: {error}', file=sys.stderr)
            time.sleep(wait)
            wait *= 2
    return b''


def overpass(query):
    body = urllib.parse.urlencode({'data': query}).encode()
    last = None
    for server in OVERPASS:
        try:
            raw = fetch(server, body, tries=4)
            if raw.lstrip().startswith(b'{'):
                return json.loads(raw)
            last = raw[:200]
        except Exception as error:
            last = error
    raise RuntimeError(f'Overpass failed: {last}')


# Web Mercator tiles of the Terrarium format: height = R*256 + G + B/256 - 32768.
def tile(z, x, y):
    path = os.path.join(CACHE, f'{z}-{x}-{y}.png')
    if not os.path.exists(path):
        os.makedirs(CACHE, exist_ok=True)
        raw = fetch(f'https://s3.amazonaws.com/elevation-tiles-prod/terrarium/{z}/{x}/{y}.png')
        with open(path, 'wb') as f:
            f.write(raw)
    rgb = np.asarray(Image.open(path).convert('RGB'), dtype=np.float64)
    h = rgb[:, :, 0] * 256 + rgb[:, :, 1] + rgb[:, :, 2] / 256 - 32768
    if (h < -1000).mean() > .01 and z > 6:
        # Some tiles are empty at this zoom: take the quarter of the coarser tile instead.
        parent = tile(z - 1, x // 2, y // 2)
        quarter = parent[(y % 2) * 128:(y % 2) * 128 + 128, (x % 2) * 128:(x % 2) * 128 + 128]
        finer = np.asarray(Image.fromarray(quarter.astype(np.float32), mode='F').resize((256, 256), Image.BILINEAR), dtype=np.float64)
        h = np.where(h < -1000, finer, h)
    return h


def mercator(lat, lon, z):
    n = 256 * 2 ** z
    x = (lon + 180) / 360 * n
    y = (1 - math.log(math.tan(math.radians(lat)) + 1 / math.cos(math.radians(lat))) / math.pi) / 2 * n
    return x, y


class Frame:
    """Metres east and north of a point, flat over a few tens of kilometres."""
    def __init__(self, lat, lon):
        self.lat, self.lon = lat, lon
        self.kx = 111320 * math.cos(math.radians(lat))
        self.ky = 110574

    def metres(self, lat, lon):
        return ((lon - self.lon) * self.kx, (lat - self.lat) * self.ky)

    def degrees(self, e, n):
        return (self.lat + n / self.ky, self.lon + e / self.kx)


def heights(frame, size, step, zoom):
    count = int(round(size / step)) + 1
    half = size / 2
    lats, lons = [], []
    for j in range(count):
        for i in range(count):
            lat, lon = frame.degrees(-half + i * step, -half + j * step)
            lats.append(lat)
            lons.append(lon)
    px = np.empty(len(lats))
    py = np.empty(len(lats))
    for k, (lat, lon) in enumerate(zip(lats, lons)):
        px[k], py[k] = mercator(lat, lon, zoom)
    tiles = {}
    for tx in range(int(px.min() // 256), int(px.max() // 256) + 1):
        for ty in range(int(py.min() // 256), int(py.max() // 256) + 1):
            tiles[(tx, ty)] = tile(zoom, tx, ty)
    x0, y0 = int(px.min() // 256), int(py.min() // 256)
    x1, y1 = int(px.max() // 256), int(py.max() // 256)
    mosaic = np.zeros(((y1 - y0 + 1) * 256, (x1 - x0 + 1) * 256))
    for (tx, ty), h in tiles.items():
        mosaic[(ty - y0) * 256:(ty - y0 + 1) * 256, (tx - x0) * 256:(tx - x0 + 1) * 256] = h
    fx = px - x0 * 256 - .5
    fy = py - y0 * 256 - .5
    ix = np.clip(np.floor(fx).astype(int), 0, mosaic.shape[1] - 2)
    iy = np.clip(np.floor(fy).astype(int), 0, mosaic.shape[0] - 2)
    ax, ay = fx - ix, fy - iy
    h = (mosaic[iy, ix] * (1 - ax) * (1 - ay) + mosaic[iy, ix + 1] * ax * (1 - ay)
         + mosaic[iy + 1, ix] * (1 - ax) * ay + mosaic[iy + 1, ix + 1] * ax * ay)
    return h.reshape(count, count)  # rows from south to north, columns from west to east


def store(grid, path):
    low = float(np.floor(grid.min()))
    values = np.clip(np.round((grid - low) * 10), 0, 65535).astype(np.uint16)
    Image.fromarray(values[::-1].copy(), mode='I;16').save(path, optimize=True)  # north at the top
    return low


def simplify(points, tolerance):
    if len(points) < 3:
        return points
    a, b = np.array(points[0]), np.array(points[-1])
    line = b - a
    length = np.hypot(*line)
    worst, index = 0.0, 0
    for i in range(1, len(points) - 1):
        p = np.array(points[i]) - a
        d = abs(line[0] * p[1] - line[1] * p[0]) / length if length > 1e-9 else np.hypot(*p)
        if d > worst:
            worst, index = d, i
    if worst <= tolerance:
        return [points[0], points[-1]]
    return simplify(points[:index + 1], tolerance)[:-1] + simplify(points[index:], tolerance)


def ring(frame, geometry, tolerance=1.5):
    points = [frame.metres(p['lat'], p['lon']) for p in geometry]
    points = simplify(points, tolerance)
    return [[round(e, 1), round(n, 1)] for e, n in points]


def number(text, default):
    try:
        return float(str(text).split()[0].replace(',', '.'))
    except (ValueError, IndexError):
        return default


LIFTS = ('chair_lift', 'gondola', 'cable_car', 'mixed_lift', 'drag_lift', 't-bar', 'j-bar', 'platter', 'rope_tow', 'magic_carpet')
ROAD_WIDTH = {'motorway': 11, 'trunk': 9, 'primary': 8, 'secondary': 7, 'tertiary': 6.5, 'unclassified': 5,
              'residential': 5, 'service': 3.5, 'living_street': 4.5, 'track': 3, 'footway': 1.8, 'path': 1.4,
              'cycleway': 2.2, 'steps': 1.8, 'pedestrian': 4}


def hill_axis(frame, centre):
    lat, lon = centre
    query = f'[out:json][timeout:60];(way["piste:type"="ski_jump"](around:2500,{lat},{lon}););out geom;'
    found = overpass(query)['elements']
    best = None
    for way in found:
        points = np.array([frame.metres(p['lat'], p['lon']) for p in way.get('geometry', [])])
        if len(points) < 2:
            continue
        middle = points.mean(axis=0)
        _, _, axes = np.linalg.svd(points - middle)
        along = (points - middle) @ axes[0]
        length = along.max() - along.min()
        if best is None or length > best[0]:
            best = (length, middle + axes[0] * along.min(), middle + axes[0] * along.max(), way['id'])
    if best is None:
        raise RuntimeError('no ski jump on the map near ' + str(centre))
    return best


def features(frame, centre, radius):
    lat, lon = centre
    around = f'(around:{radius:.0f},{lat},{lon})'
    query = (f'[out:json][timeout:120];('
             f'way["building"]{around};relation["building"]{around};'
             f'way["landuse"~"forest"]{around};way["natural"~"wood|scrub"]{around};relation["landuse"="forest"]{around};relation["natural"="wood"]{around};'
             f'way["highway"]{around};way["waterway"~"river|stream|canal"]{around};way["natural"="water"]{around};'
             f'way["amenity"="parking"]{around};way["landcover"="trees"]{around};'
             f'way["aerialway"~"^(chair_lift|gondola|cable_car|mixed_lift|drag_lift|t-bar|j-bar|platter|rope_tow|magic_carpet)$"]{around};'
             f'way["landuse"~"meadow|grass|farmland|farmyard|residential|commercial|recreation_ground|village_green|allotments|orchard|construction"]{around};'
             f'way["natural"~"grassland|heath|bare_rock|scree"]{around};way["leisure"~"pitch|park|sports_centre"]{around};way["landcover"="grass"]{around};'
             f');out geom;')
    data = overpass(query)['elements']
    buildings, forests, roads, water, rivers, parking, open_, lifts = [], [], [], [], [], [], [], []
    for element in data:
        tags = element.get('tags', {})
        outers = []
        if element['type'] == 'way':
            outers = [element.get('geometry', [])]
        else:
            outers = [m.get('geometry', []) for m in element.get('members', []) if m.get('role') == 'outer']
        for geometry in outers:
            if len(geometry) < 2:
                continue
            closed = geometry[0] == geometry[-1] and len(geometry) >= 4
            if tags.get('aerialway') in LIFTS:
                lifts.append({'line': [[round(e, 1), round(n, 1)] for e, n in (frame.metres(p['lat'], p['lon']) for p in geometry)],
                              'kind': tags['aerialway']})
            elif 'building' in tags and closed:
                levels = number(tags.get('building:levels'), 0)
                height = number(tags.get('height'), levels * 3.0 + 2.0 if levels else 0)
                buildings.append({'ring': ring(frame, geometry, .6), 'height': round(height, 1),
                                  'kind': tags.get('building', 'yes'), 'roof': tags.get('roof:shape', '')})
            elif (tags.get('landuse') == 'forest' or tags.get('natural') in ('wood', 'scrub') or tags.get('landcover') == 'trees') and closed:
                forests.append({'ring': ring(frame, geometry, 2.5), 'kind': tags.get('natural', 'forest')})
            elif 'highway' in tags and (not closed or tags.get('area') == 'no'):
                kind = tags.get('highway')
                if kind not in ROAD_WIDTH:
                    continue
                width = number(tags.get('width'), ROAD_WIDTH[kind])
                roads.append({'line': ring(frame, geometry, .8), 'width': round(width, 1), 'kind': kind,
                              'paved': tags.get('surface', 'asphalt' if kind not in ('track', 'path', 'footway') else 'ground')
                              in ('asphalt', 'paved', 'concrete', 'paving_stones', 'sett')})
            elif tags.get('waterway') in ('river', 'stream', 'canal'):
                rivers.append({'line': ring(frame, geometry, 1.0), 'width': round(number(tags.get('width'), 12 if tags['waterway'] == 'river' else 3), 1)})
            elif tags.get('natural') == 'water' and closed:
                water.append({'ring': ring(frame, geometry, 1.5)})
            elif tags.get('amenity') == 'parking' and closed:
                parking.append({'ring': ring(frame, geometry, .8)})
            elif closed and ('landuse' in tags or 'natural' in tags or 'leisure' in tags or 'landcover' in tags):
                kind = tags.get('landuse') or tags.get('natural') or tags.get('leisure') or tags.get('landcover')
                open_.append({'ring': ring(frame, geometry, 2.5), 'kind': kind})
    return buildings, forests, roads, rivers, water, parking, open_, lifts


def main(wanted):
    os.makedirs(OUT, exist_ok=True)
    for hill, info in HILLS.items():
        if wanted and hill not in wanted:
            continue
        print(hill)
        first = Frame(*info['near'])
        length, a, b, way = hill_axis(first, info['near'])
        middle = (a + b) / 2
        centre = first.degrees(*middle)
        frame = Frame(*centre)
        a, b = np.array(frame.metres(*first.degrees(*a))), np.array(frame.metres(*first.degrees(*b)))
        near = heights(frame, NEAR_SIZE, NEAR_STEP, 14)
        far = heights(frame, FAR_SIZE, FAR_STEP, 10)
        # The top of the inrun is the higher end of the hill.
        def at(p):
            i = int(round((p[0] + NEAR_SIZE / 2) / NEAR_STEP))
            j = int(round((p[1] + NEAR_SIZE / 2) / NEAR_STEP))
            return near[min(max(j, 0), near.shape[0] - 1), min(max(i, 0), near.shape[1] - 1)]
        if at(a) < at(b):
            a, b = b, a
        nearLow = store(near, os.path.join(OUT, f'{hill}-near.png'))
        farLow = store(far, os.path.join(OUT, f'{hill}-far.png'))
        buildings, forests, roads, rivers, water, parking, open_, lifts = features(frame, centre, MAP_RADIUS)
        result = {
            'format': 'sjsim-surroundings', 'version': 1, 'id': hill,
            'source': 'Heights: Terrain Tiles on AWS Open Data (Mapzen Terrarium). Map: (c) OpenStreetMap contributors, ODbL.',
            'centre': {'lat': round(centre[0], 7), 'lon': round(centre[1], 7)},
            'hill': {'top': [round(a[0], 1), round(a[1], 1)], 'bottom': [round(b[0], 1), round(b[1], 1)], 'way': way, 'judges': info['judges']},
            'near': {'size': NEAR_SIZE, 'step': NEAR_STEP, 'low': nearLow, 'scale': .1},
            'far': {'size': FAR_SIZE, 'step': FAR_STEP, 'low': farLow, 'scale': .1},
            'buildings': buildings, 'forests': forests, 'roads': roads, 'rivers': rivers, 'water': water, 'parking': parking, 'open': open_, 'lifts': lifts,
        }
        with open(os.path.join(OUT, f'{hill}.json'), 'w') as f:
            json.dump(result, f, separators=(',', ':'))
        print(f'  axis {length:.0f} m, {len(buildings)} buildings, {len(forests)} forests, {len(roads)} roads, '
              f'{len(rivers)} rivers, {len(water)} lakes, {len(open_)} open areas, {len(lifts)} lifts, heights {near.min():.0f}..{near.max():.0f} m')


if __name__ == '__main__':
    main(set(sys.argv[1:]))
