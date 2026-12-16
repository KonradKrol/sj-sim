#!/usr/bin/env python3
"""Fetches the real ground and map around ski jumping hills for the 3D view.

For every hill listed below it writes, into source/jump3d/surroundings:
  <id>.json      where the hill lies, its axis, buildings, forests, roads and water, in metres east and north
  <id>-near.png  heights around the hill, 16-bit, about 6 m apart
  <id>-fine.png  heights close to the hill, 16-bit, 2 m apart, from the national laser scans (where they are open)
  <id>-far.png   heights of the mountains around, 16-bit, about 100 m apart

The game reads these files only; it never goes to the network. Run this script again to refresh them.

Sources: the national laser scans of the ground (Poland: GUGiK NMT; Switzerland: swisstopo swissALTI3D;
Norway: Kartverket hoydedata), Terrain Tiles on AWS Open Data (Terrarium format, made by Mapzen from SRTM,
EU-DEM and national models) where there is no scan, and OpenStreetMap through the Overpass API.
Map data (c) OpenStreetMap contributors, ODbL.

Usage: scripts/fetch-hill-surroundings.py [--heights-only] [hill-id ...]
  --heights-only  fetch the heights again and keep the map of the files already made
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
    'zakopane-hs140':    {'near': (49.2795, 19.9640), 'judges': 'right', 'scan': 'pl'},
    'wisla-hs134':       {'near': (49.6291, 18.9153), 'judges': 'left', 'scan': 'pl'},
    'planica-hs240':     {'near': (46.4775, 13.7215), 'judges': 'left'},  # the Slovenian scans could not be reached
    'engelberg-hs140':   {'near': (46.8110, 8.4075), 'judges': 'right', 'scan': 'ch'},
    'lillehammer-hs140': {'near': (61.1235, 10.4925), 'judges': 'left', 'scan': 'no'},
}
NEAR_SIZE, NEAR_STEP = 2400.0, 6.0      # metres
FINE_SIZE, FINE_STEP = 1200.0, 2.0
FAR_SIZE, FAR_STEP = 40000.0, 100.0
MAP_RADIUS = 1100.0                     # buildings, forests, roads and water this far from the hill
HEIGHTS_ONLY = False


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


def store(grid, path, scale=.1):
    low = float(np.floor(grid.min()))
    values = np.clip(np.round((grid - low) / scale), 0, 65535).astype(np.uint16)
    Image.fromarray(values[::-1].copy(), mode='I;16').save(path, optimize=True)  # north at the top
    return low


# Map projections of the national grids. Transverse Mercator after Snyder, on GRS 80.
def transverse_mercator(lat, lon, lon0, k0, east, north):
    a, f = 6378137.0, 1 / 298.257222101
    e2 = f * (2 - f)
    ep2 = e2 / (1 - e2)
    phi, lam = np.radians(lat), np.radians(lon - lon0)
    n = a / np.sqrt(1 - e2 * np.sin(phi) ** 2)
    t, c, x = np.tan(phi) ** 2, ep2 * np.cos(phi) ** 2, lam * np.cos(phi)
    m = a * ((1 - e2 / 4 - 3 * e2 ** 2 / 64 - 5 * e2 ** 3 / 256) * phi
             - (3 * e2 / 8 + 3 * e2 ** 2 / 32 + 45 * e2 ** 3 / 1024) * np.sin(2 * phi)
             + (15 * e2 ** 2 / 256 + 45 * e2 ** 3 / 1024) * np.sin(4 * phi) - (35 * e2 ** 3 / 3072) * np.sin(6 * phi))
    e = k0 * n * (x + (1 - t + c) * x ** 3 / 6 + (5 - 18 * t + t * t + 72 * c - 58 * ep2) * x ** 5 / 120)
    y = k0 * (m + n * np.tan(phi) * (x * x / 2 + (5 - t + 9 * c + 4 * c * c) * x ** 4 / 24
                                     + (61 - 58 * t + t * t + 600 * c - 330 * ep2) * x ** 6 / 720))
    return east + e, north + y


def swiss(lat, lon):
    """LV95 after the approximate formulas of swisstopo, about 1 m."""
    p, l = (lat * 3600 - 169028.66) / 10000, (lon * 3600 - 26782.5) / 10000
    e = 2600072.37 + 211455.93 * l - 10938.51 * l * p - 0.36 * l * p * p - 44.54 * l ** 3
    n = 1200147.07 + 308807.95 * p + 3745.25 * l * l + 76.63 * p * p - 194.56 * l * l * p + 119.79 * p ** 3
    return e, n


SCANS = {
    'pl': lambda lat, lon: transverse_mercator(lat, lon, 19, .9993, 500000, -5300000),  # EPSG:2180
    'no': lambda lat, lon: transverse_mercator(lat, lon, 15, .9996, 500000, 0),         # EPSG:25833
    'ch': swiss,                                                                         # EPSG:2056
}
SCAN_STEP = 2.0
SCAN_CREDITS = {'pl': 'GUGiK', 'no': '© Kartverket', 'ch': 'swisstopo'}  # named in the game
SCAN_SOURCES = {
    'pl': 'GUGiK, Numeryczny Model Terenu (laser scan, 1 m)',
    'no': 'Kartverket, hoydedata.no (laser scan), CC BY 4.0',
    'ch': 'swisstopo, swissALTI3D',
}


def cached(name, url):
    path = os.path.join(CACHE, 'scans', name)
    if not os.path.exists(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        raw = fetch(url)
        with open(path, 'wb') as f:
            f.write(raw)
    return path


def tiff(path):
    image = Image.open(path)
    if image.mode != 'F':
        raise RuntimeError(f'{path}: not a grid of heights')
    return np.asarray(image, dtype=np.float64)


def scan(kind, west, south, east, north, degrees):
    """Heights of a national laser scan: a grid with north at the top, its north-west corner and its step."""
    west, south = math.floor(west / 100) * 100, math.floor(south / 100) * 100
    east, north = math.ceil(east / 100) * 100, math.ceil(north / 100) * 100
    w, h = int((east - west) / SCAN_STEP), int((north - south) / SCAN_STEP)
    box = f'{west:.0f},{south:.0f},{east:.0f},{north:.0f}'
    if kind == 'pl':
        url = ('https://mapy.geoportal.gov.pl/wss/service/PZGIK/NMT/GRID1/WCS/DigitalTerrainModelFormatTIFF?SERVICE=WCS'
               f'&VERSION=1.0.0&REQUEST=GetCoverage&COVERAGE=DTM_PL-KRON86-NH_TIFF&CRS=EPSG:2180&BBOX={box}&WIDTH={w}&HEIGHT={h}&FORMAT=image/tiff')
        return tiff(cached(f'pl-{box}.tif', url)), west, north
    if kind == 'no':
        url = ('https://hoydedata.no/arcgis/services/NHM_DTM_25833/ImageServer/WCSServer?SERVICE=WCS&VERSION=1.0.0'
               f'&REQUEST=GetCoverage&COVERAGE=nhm_dtm_topo_25833&CRS=EPSG:25833&BBOX={box}&WIDTH={w}&HEIGHT={h}&FORMAT=GeoTIFF')
        return tiff(cached(f'no-{box}.tif', url)), west, north
    if kind == 'ch':
        # Tiles of one square kilometre, named after their south-west corner in kilometres; the newest of each.
        grid = np.full((h, w), np.nan)
        tiles = {}
        url = ('https://data.geo.admin.ch/api/stac/v0.9/collections/ch.swisstopo.swissalti3d/items?limit=100&bbox='
               + ','.join(f'{v:.5f}' for v in degrees))
        while url:
            page = json.loads(fetch(url))
            for item in page.get('features', []):
                for key, asset in item.get('assets', {}).items():
                    parts = key.split('_')
                    if len(parts) == 6 and parts[3] == '2' and key.endswith('.tif'):
                        e, n = (int(v) for v in parts[2].split('-'))
                        if (e, n) not in tiles or tiles[(e, n)][0] < parts[1]:
                            tiles[(e, n)] = (parts[1], asset['href'])
            url = next((link['href'] for link in page.get('links', []) if link.get('rel') == 'next'), None)
        for e in range(int(west // 1000), int(math.ceil(east / 1000))):
            for n in range(int(south // 1000), int(math.ceil(north / 1000))):
                if (e, n) not in tiles:
                    continue
                href = tiles[(e, n)][1]
                tile = tiff(cached(os.path.basename(href), href))
                size = int(1000 / SCAN_STEP)
                if tile.shape != (size, size):
                    raise RuntimeError(f'swissALTI3D tile {e}-{n}: unexpected size {tile.shape}')
                col, row = int((e * 1000 - west) / SCAN_STEP), int((north - (n + 1) * 1000) / SCAN_STEP)
                c0, r0 = max(col, 0), max(row, 0)
                c1, r1 = min(col + size, w), min(row + size, h)
                if c1 > c0 and r1 > r0:
                    grid[r0:r1, c0:c1] = tile[r0 - row:r1 - row, c0 - col:c1 - col]
        return grid, west, north
    raise ValueError(kind)


def scanned(frame, size, step, kind, blur):
    """Heights of the laser scan at the points of a grid like the one of heights(); None where it has none."""
    count = int(round(size / step)) + 1
    half = size / 2
    i, j = np.meshgrid(np.arange(count), np.arange(count))
    lat = frame.lat + (-half + j * step) / frame.ky
    lon = frame.lon + (-half + i * step) / frame.kx
    e, n = SCANS[kind](lat, lon)
    grid, west, north = scan(kind, e.min() - 20, n.min() - 20, e.max() + 20, n.max() + 20,
                             (lon.min() - .001, lat.min() - .001, lon.max() + .001, lat.max() + .001))
    grid = np.where((grid < -500) | (grid > 9000), np.nan, grid)  # empty cells of the scan
    if blur > 1:
        # As many cells of the scan as fall into one cell of the grid, so that nothing flickers between them.
        r = blur // 2
        padded = np.pad(grid, r, mode='edge')
        total = np.zeros_like(grid)
        for dy in range(blur):
            for dx in range(blur):
                total += padded[dy:dy + grid.shape[0], dx:dx + grid.shape[1]]
        grid = total / blur ** 2
    fx, fy = (e - west) / SCAN_STEP - .5, (north - n) / SCAN_STEP - .5
    ix = np.clip(np.floor(fx).astype(int), 0, grid.shape[1] - 2)
    iy = np.clip(np.floor(fy).astype(int), 0, grid.shape[0] - 2)
    ax, ay = np.clip(fx - ix, 0, 1), np.clip(fy - iy, 0, 1)
    return (grid[iy, ix] * (1 - ax) * (1 - ay) + grid[iy, ix + 1] * ax * (1 - ay)
            + grid[iy + 1, ix] * (1 - ax) * ay + grid[iy + 1, ix + 1] * ax * ay)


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
        old = None
        if HEIGHTS_ONLY:
            with open(os.path.join(OUT, f'{hill}.json')) as f:
                old = json.load(f)
            centre = (old['centre']['lat'], old['centre']['lon'])
            frame = Frame(*centre)
            a, b, way = np.array(old['hill']['top']), np.array(old['hill']['bottom']), old['hill']['way']
            length = float(np.hypot(*(a - b)))
        else:
            first = Frame(*info['near'])
            length, a, b, way = hill_axis(first, info['near'])
            middle = (a + b) / 2
            centre = first.degrees(*middle)
            frame = Frame(*centre)
            a, b = np.array(frame.metres(*first.degrees(*a))), np.array(frame.metres(*first.degrees(*b)))
        near = heights(frame, NEAR_SIZE, NEAR_STEP, 14)
        far = heights(frame, FAR_SIZE, FAR_STEP, 10)
        fine = None
        if 'scan' in info:
            # The laser scan shows the real flat outrun, the river bed and the banks that the coarse models
            # smooth into slopes. It stands on another height datum: the coarse heights are moved to it.
            exact = scanned(frame, NEAR_SIZE, NEAR_STEP, info['scan'], int(NEAR_STEP / SCAN_STEP))
            known = ~np.isnan(exact)
            if known.mean() > .5:
                shift = float(np.median(exact[known] - near[known]))
                far += shift
                near = np.where(known, exact, near + shift)
                fine = scanned(frame, FINE_SIZE, FINE_STEP, info['scan'], 1)
                gaps = np.isnan(fine)
                if gaps.any():
                    coarse = heights(frame, FINE_SIZE, FINE_STEP, 14) + shift
                    fine = np.where(gaps, coarse, fine)
                print(f'  laser scan: {known.mean() * 100:.0f}% of the area, moved by {shift:+.1f} m')
            else:
                print('  laser scan: too little of the area, coarse heights kept')
        # The top of the inrun is the higher end of the hill.
        def at(p):
            i = int(round((p[0] + NEAR_SIZE / 2) / NEAR_STEP))
            j = int(round((p[1] + NEAR_SIZE / 2) / NEAR_STEP))
            return near[min(max(j, 0), near.shape[0] - 1), min(max(i, 0), near.shape[1] - 1)]
        if at(a) < at(b) and old is None:
            a, b = b, a
        nearLow = store(near, os.path.join(OUT, f'{hill}-near.png'))
        farLow = store(far, os.path.join(OUT, f'{hill}-far.png'))
        fineLow = store(fine, os.path.join(OUT, f'{hill}-fine.png'), .02) if fine is not None else None
        if fine is None and os.path.exists(os.path.join(OUT, f'{hill}-fine.png')):
            os.remove(os.path.join(OUT, f'{hill}-fine.png'))
        if old is not None:
            buildings, forests, roads, rivers, water, parking, open_, lifts = (old[k] for k in ('buildings', 'forests', 'roads', 'rivers', 'water', 'parking', 'open', 'lifts'))
        else:
            buildings, forests, roads, rivers, water, parking, open_, lifts = features(frame, centre, MAP_RADIUS)
        result = {
            'format': 'sjsim-surroundings', 'version': 1, 'id': hill,
            'source': ('Heights: ' + (SCAN_SOURCES[info['scan']] + ' near the hill; ' if fine is not None else '')
                       + 'Terrain Tiles on AWS Open Data (Mapzen Terrarium). Map: (c) OpenStreetMap contributors, ODbL.'),
            'centre': {'lat': round(centre[0], 7), 'lon': round(centre[1], 7)},
            'hill': {'top': [round(a[0], 1), round(a[1], 1)], 'bottom': [round(b[0], 1), round(b[1], 1)], 'way': way, 'judges': info['judges']},
            'near': {'size': NEAR_SIZE, 'step': NEAR_STEP, 'low': nearLow, 'scale': .1},
            'far': {'size': FAR_SIZE, 'step': FAR_STEP, 'low': farLow, 'scale': .1},
            **({'fine': {'size': FINE_SIZE, 'step': FINE_STEP, 'low': fineLow, 'scale': .02}, 'scan': SCAN_CREDITS[info['scan']]}
               if fine is not None else {}),
            'buildings': buildings, 'forests': forests, 'roads': roads, 'rivers': rivers, 'water': water, 'parking': parking, 'open': open_, 'lifts': lifts,
        }
        with open(os.path.join(OUT, f'{hill}.json'), 'w') as f:
            json.dump(result, f, separators=(',', ':'))
        print(f'  axis {length:.0f} m, {len(buildings)} buildings, {len(forests)} forests, {len(roads)} roads, '
              f'{len(rivers)} rivers, {len(water)} lakes, {len(open_)} open areas, {len(lifts)} lifts, heights {near.min():.0f}..{near.max():.0f} m')


if __name__ == '__main__':
    HEIGHTS_ONLY = '--heights-only' in sys.argv
    main(set(a for a in sys.argv[1:] if not a.startswith('--')))
