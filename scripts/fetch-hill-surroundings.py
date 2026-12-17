#!/usr/bin/env python3
"""Fetches the real ground and map around ski jumping hills for the 3D view.

Hills that stand together make one site. For every site it writes, into data/surroundings:
  <site>.json      where the hills lie, buildings, forests, roads and water, in metres east and north
  <site>-near.png  heights around the hills, 16-bit, 6 m apart
  <site>-fine.png  heights close to the hills, 16-bit, 2 m apart, where a national laser scan is open
  <site>-trees.png how tall the trees stand, 8-bit, 2 m apart
  <site>-photo.jpg the aerial photograph of the land near the hills, 1 m a pixel, where it may be passed on
  <site>-far.png   heights of the mountains around, 16-bit, 100 m apart
  <site>-land.png  what covers the land around, 100 m apart: red forest, green bare rock and snow, blue water
  <site>-cover.png what covers the land near the hills, 10 m apart: the classes of ESA WorldCover
and data/surroundings/index.json, which says at which site each hill stands.

The hills, where they stand and where they point come from the built-in hill pack (data/defaults/Packs/Hills).
The game reads these files only; it never goes to the network. Run this script again to refresh them.

Sources, named with their licences in data/surroundings/SOURCES.md: national laser scans and aerial
photographs where they are open, Terrain Tiles on AWS Open Data elsewhere, ESA WorldCover 2021 for the land
cover, the canopy height map of Meta and WRI for the trees, OpenStreetMap through the Overpass API.

Usage: fetch-hill-surroundings.py profiles.json [site-or-hill ...]
  profiles.json: the landing profiles of the hills, written by tools/hill-profiles (see there)
"""
import fcntl, hashlib, io, json, math, os, struct, sys, time, urllib.parse, urllib.request, zipfile, zlib
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'data', 'surroundings')
PACKS = os.path.join(ROOT, 'data', 'defaults', 'Packs', 'Hills')
CACHE = os.path.join(os.environ.get('XDG_CACHE_HOME', os.path.expanduser('~/.cache')), 'sjsim-terrain')
AGENT = 'sjsim-terrain-tool/1.0'
OVERPASS = ['https://overpass-api.de/api/interpreter', 'https://overpass.openstreetmap.fr/api/interpreter',
            'https://maps.mail.ru/osm/tools/overpass/api/interpreter']
NEAR_SIZE, NEAR_STEP = 2400.0, 6.0      # metres
FINE_SIZE, FINE_STEP = 1200.0, 2.0
PHOTO_SIZE, PHOTO_STEP = 1200.0, 1.0   # the aerial photograph of the land near the hill
FAR_SIZE, FAR_STEP = 40000.0, 100.0
COVER_SIZE, COVER_STEP = 2400.0, 10.0
MAP_RADIUS = 1100.0                     # buildings, forests, roads and water this far from the hill
SITE = 420.0                            # hills closer to each other than this share one site


def fetch(url, data=None, tries=7, kind=None):
    wait = 4.0
    for attempt in range(tries):
        try:
            request = urllib.request.Request(url, data=data, headers={'User-Agent': AGENT, **({'Content-Type': kind} if kind else {})})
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
    """The busy public servers answer some of the time: asks them in turn, ever more slowly."""
    path = os.path.join(CACHE, 'osm', hashlib.sha1(query.encode()).hexdigest()[:20] + '.json')
    if os.path.exists(path):
        with open(path) as f:
            return json.load(f)
    body, last = urllib.parse.urlencode({'data': query}).encode(), None
    for attempt in range(24):
        server = OVERPASS[attempt % len(OVERPASS)]
        try:
            raw = fetch(server, body, tries=1)
            if raw.lstrip().startswith(b'{'):
                answer = json.loads(raw)
                if 'remark' not in answer or 'error' not in answer['remark']:
                    os.makedirs(os.path.dirname(path), exist_ok=True)
                    with open(path, 'wb') as f:
                        f.write(raw)
                    return answer
            last = raw[:120]
        except Exception as error:
            last = error
        time.sleep(min(120, 5 + 4 * attempt))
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


def unpacked(raw, deep=0):
    """The texts of all grids in a zip file, also of those packed once more inside it."""
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        for entry in archive.infolist():
            if entry.file_size > 400e6:
                raise RuntimeError(f'{entry.filename}: too big')
            if entry.filename.lower().endswith('.zip') and deep < 2:
                yield from unpacked(archive.read(entry), deep + 1)
            elif entry.filename.lower().endswith('.asc'):
                yield archive.read(entry).decode('ascii', 'replace').replace('\r', '')


def ascii_grid(path):
    """An ESRI ASCII grid, a file or its text: the heights with north at the top, its north-west corner and its step."""
    if '\n' in path:
        lines = path.split('\n')
    else:
        with open(path) as f:
            lines = f.read().split('\n')
    head, k = {}, 0
    while k < len(lines) and lines[k].split() and lines[k].split()[0].lower() in (
            'ncols', 'nrows', 'xllcorner', 'yllcorner', 'xllcenter', 'yllcenter', 'cellsize', 'nodata_value'):
        key, value = lines[k].split()[:2]
        head[key.lower()] = float(value)
        k += 1
    if 'ncols' not in head or 'cellsize' not in head:
        raise RuntimeError(f'{path}: not a grid of heights')
    grid = np.array(' '.join(lines[k:]).split(), dtype=np.float64).reshape(int(head['nrows']), int(head['ncols']))
    if 'nodata_value' in head:
        grid[grid == head['nodata_value']] = np.nan
    step = head['cellsize']
    west = head['xllcorner'] if 'xllcorner' in head else head['xllcenter'] - step / 2
    south = head['yllcorner'] if 'yllcorner' in head else head['yllcenter'] - step / 2
    return grid, west, south + grid.shape[0] * step, step


# Windows of cloud optimised GeoTIFFs, read piece by piece over HTTP.
class Source:
    def __init__(s,url):
        s.url,s.cache=url,os.path.join(CACHE,'ranges')
        os.makedirs(s.cache,exist_ok=True);s.key=hashlib.sha1(url.encode()).hexdigest()[:16]
    def get(s,a,n):
        path=os.path.join(s.cache,f'{s.key}-{a}-{n}')
        if os.path.exists(path):return open(path,'rb').read()
        wait=2
        for t in range(6):
            try:
                r=urllib.request.Request(s.url,headers={'User-Agent':AGENT,'Range':f'bytes={a}-{a+n-1}'})
                with urllib.request.urlopen(r,timeout=120) as f:
                    if f.status!=206:raise RuntimeError('no range answers')
                    d=f.read()
                open(path,'wb').write(d);return d
            except urllib.error.HTTPError as e:
                if e.code in (403,404) or t==5:raise
            except Exception:
                if t==5:raise
            time.sleep(wait);wait*=2
SIZES={1:1,2:1,3:2,4:4,5:8,6:1,7:1,8:2,9:4,10:8,11:4,12:8,13:4,16:8,17:8,18:8}
CODES={1:'B',3:'H',4:'I',16:'Q',12:'d',11:'f',2:'s',8:'h',9:'i'}
def rows_of(s,t,th,ty,H):return th if s.one(t,322) else min(th,H-ty*th)
def unlzw(data,size):
    """Unpacks one LZW tile with Pillow: the bytes wrapped as a TIFF picture of one grey row a kilobyte wide."""
    w=1024 if size%1024==0 else size;h=size//w
    entries=[(256,4,1,w),(257,4,1,h),(258,3,1,8),(259,3,1,5),(262,3,1,1),(273,4,1,8),(277,3,1,1),(278,4,1,h),(279,4,1,len(data))]
    pad=b'\0'*(len(data)%2)
    ifd=struct.pack('<H',len(entries))+b''.join(struct.pack('<HHII',*e) for e in entries)+struct.pack('<I',0)
    im=Image.open(io.BytesIO(b'II*\0'+struct.pack('<I',8+len(data)+len(pad))+data+pad+ifd))
    return im.tobytes()
class Cog:
    def __init__(s,url):
        s.src=Source(url);h=s.src.get(0,65536);s.e='<' if h[:2]==b'II' else '>'
        s.big=struct.unpack(s.e+'H',h[2:4])[0]==43;s.head=h
        off=struct.unpack(s.e+('Q' if s.big else 'I'),h[8:16] if s.big else h[4:8])[0];s.levels=[]
        while off:
            tags,off=s.ifd(off);s.levels.append(tags)
    def raw(s,a,n):return s.head[a:a+n] if a+n<=len(s.head) else s.src.get(a,n)
    def ifd(s,off):
        if s.big:n=struct.unpack(s.e+'Q',s.raw(off,8))[0];size,start=20,off+8
        else:n=struct.unpack(s.e+'H',s.raw(off,2))[0];size,start=12,off+2
        d=s.raw(start,n*size+8);tags={}
        for k in range(n):
            q=d[k*size:(k+1)*size];tag,typ=struct.unpack(s.e+'HH',q[:4])
            cnt=struct.unpack(s.e+('Q' if s.big else 'I'),q[4:12] if s.big else q[4:8])[0];val=q[12:] if s.big else q[8:]
            tags[tag]=(typ,cnt,val)
        nxt=struct.unpack(s.e+('Q' if s.big else 'I'),d[n*size:n*size+(8 if s.big else 4)])[0]
        return tags,nxt
    def value(s,tags,tag,default=None,first=0,count=None):
        if tag not in tags:return default
        typ,cnt,val=tags[tag];sz=SIZES[typ];whole=cnt*sz;room=8 if s.big else 4
        count=cnt-first if count is None else count
        if whole<=room:d=val[first*sz:(first+count)*sz]
        else:
            at=struct.unpack(s.e+('Q' if s.big else 'I'),val[:room])[0];d=s.raw(at+first*sz,count*sz)
        if typ==2:return d
        return struct.unpack(s.e+str(count)+CODES[typ],d)
    def one(s,t,tag,d=None):
        v=s.value(t,tag);return d if v is None else v[0]
    def place(s,level,offs,cnts,k):
        if not hasattr(s,'places'):s.places={}
        if level not in s.places:s.places[level]=(s.value(s.levels[level],offs),s.value(s.levels[level],cnts))
        return s.places[level][0][k],s.places[level][1][k]
    def gather(s,part,run):
        if not part:return
        d=s.src.get(part[0][1],part[-1][1]+part[-1][2]-part[0][1])
        for ty,a,n in part:run[ty]=d[a-part[0][1]:a-part[0][1]+n]
    def info(s,level=0):
        t=s.levels[level];return s.one(t,256),s.one(t,257)
    def geo(s):
        t=s.levels[0];sc=s.value(t,33550);tp=s.value(t,33922)
        return tp[3]-tp[0]*sc[0],tp[4]+tp[1]*sc[1],sc[0],sc[1]  # west, north, step x, step y
    def window(s,x0,y0,x1,y1,level=0,band=0):
        t=s.levels[level];W,H=s.info(level);tw,th=s.one(t,322),s.one(t,323)
        if tw is None:tw,th=W,s.one(t,278,H);offs,cnts=273,279
        else:offs,cnts=324,325
        bits=s.value(t,258,(8,))[0];fmt=s.one(t,339,1);comp=s.one(t,259,1);pred=s.one(t,317,1);spp=s.one(t,277,1);planar=s.one(t,284,1)
        dt={(8,1):'u1',(16,1):'u2',(16,2):'i2',(32,3):'f4',(32,1):'u4',(64,3):'f8'}[(bits,fmt)]
        across=(W+tw-1)//tw;nod=s.value(t,42113);nod=float(nod.split(b'\0')[0]) if nod else None
        out=np.full((y1-y0,x1-x0),nod if nod is not None else 0,dtype=dt)
        run={}
        if s.one(t,322) is None: # strips lie one after another: read all the rows of the window in pieces of some megabytes
            rows_=range(max(0,y0)//th,(min(H,y1)-1)//th+1);part=[]
            for ty in rows_:
                a,n=s.place(level,offs,cnts,ty)
                if part and (a!=part[-1][1]+part[-1][2] or a-part[0][1]>6000000):s.gather(part,run);part=[]
                part.append((ty,a,n))
            s.gather(part,run)
        for ty in range(max(0,y0)//th,(min(H,y1)-1)//th+1):
            for tx in range(max(0,x0)//tw,(min(W,x1)-1)//tw+1):
                k=ty*across+tx;a,n=s.place(level,offs,cnts,k)
                if n==0:continue
                d=run[ty] if ty in run else s.src.get(a,n)
                if comp in (8,32946):d=zlib.decompress(d)
                elif comp==5:d=unlzw(d,rows_of(s,t,th,ty,H)*tw*(spp if planar==1 else 1)*(bits//8))
                elif comp!=1:raise RuntimeError(f'compression {comp}')
                ch=spp if planar==1 else 1;rows=th if s.one(t,322) else min(th,H-ty*th)
                if pred==3:
                    b=np.frombuffer(d,'u1').reshape(rows,tw*ch*(bits//8)).copy();b=np.cumsum(b,axis=1,dtype=np.uint8) if ch==1 else b
                    g=b.reshape(rows,bits//8,tw*ch).transpose(0,2,1);p=np.ascontiguousarray(g).view('>'+dt).reshape(rows,tw,ch).astype(dt)
                else:
                    p=np.frombuffer(d,s.e+dt)[:rows*tw*ch].reshape(rows,tw,ch).astype(dt)
                    if pred==2:p=np.cumsum(p,axis=1,dtype=dt)
                p=p[:,:,band if ch>1 else 0]
                X,Y=tx*tw,ty*th;a0,b0,a1,b1=max(X,x0),max(Y,y0),min(X+tw,x1),min(Y+rows,y1)
                if a1>a0 and b1>b0:out[b0-y0:b1-y0,a0-x0:a1-x0]=p[b0-Y:b1-Y,a0-X:a1-X]
        return out,nod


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


def features(frame, centre, radius):
    lat, lon = centre
    around = f'(around:{radius:.0f},{lat},{lon})'
    query = (f'[out:json][timeout:120];('
             f'way["building"]{around};relation["building"]{around};'
             f'way["landuse"~"forest"]{around};way["natural"~"wood|scrub"]{around};relation["landuse"="forest"]{around};relation["natural"="wood"]{around};'
             f'way["leisure"="bleachers"]{around};way["highway"]{around};way["waterway"~"river|stream|canal"]{around};way["natural"="water"]{around};'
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
            elif tags.get('leisure') == 'bleachers' and closed and 'building' not in tags:
                buildings.append({'ring': ring(frame, geometry, .6), 'height': 0, 'kind': 'grandstand', 'roof': ''})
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


# ---- Map projections of the sources: latitude and longitude to metres east and north.
def utm(zone):
    return lambda lat, lon: transverse_mercator(lat, lon, zone * 6 - 183, .9996, 500000, 0)


def poland(lat, lon):  # EPSG:2180
    return transverse_mercator(lat, lon, 19, .9993, 500000, -5300000)


def finland(lat, lon):  # EPSG:3067
    return transverse_mercator(lat, lon, 27, .9996, 500000, 0)


def web(lat, lon):  # EPSG:3857
    return 6378137 * np.radians(lon), 6378137 * np.arcsinh(np.tan(np.radians(lat)))


def ellipsoid():
    f = 1 / 298.257222101
    e2 = f * (2 - f)
    return 6378137.0, e2, math.sqrt(e2)


def europe(lat, lon):  # EPSG:3035, Lambert azimuthal equal area
    a, e2, e = ellipsoid()
    def q(phi):
        s = np.sin(phi)
        return (1 - e2) * (s / (1 - e2 * s * s) - np.log((1 - e * s) / (1 + e * s)) / (2 * e))
    p0, l0 = math.radians(52), math.radians(10)
    qp = q(math.pi / 2)
    b, b0 = np.arcsin(q(np.radians(lat)) / qp), math.asin(q(p0) / qp)
    rq = a * math.sqrt(qp / 2)
    d = a * math.cos(p0) / math.sqrt(1 - e2 * math.sin(p0) ** 2) / (rq * math.cos(b0))
    dl = np.radians(lon) - l0
    B = rq * np.sqrt(2 / (1 + math.sin(b0) * np.sin(b) + math.cos(b0) * np.cos(b) * np.cos(dl)))
    return 4321000 + B * d * np.cos(b) * np.sin(dl), 3210000 + B / d * (math.cos(b0) * np.sin(b) - math.sin(b0) * np.cos(b) * np.cos(dl))


def conic(p1, p2, p0, l0, east, north):
    """Lambert conformal conic with two parallels."""
    a, e2, e = ellipsoid()
    def m(p): return math.cos(p) / math.sqrt(1 - e2 * math.sin(p) ** 2)
    def t(p): return np.tan(math.pi / 4 - p / 2) / ((1 - e * np.sin(p)) / (1 + e * np.sin(p))) ** (e / 2)
    p1, p2, p0, l0 = (math.radians(v) for v in (p1, p2, p0, l0))
    n = (math.log(m(p1)) - math.log(m(p2))) / (math.log(t(p1)) - math.log(t(p2)))
    F = m(p1) / (n * t(p1) ** n)
    def project(lat, lon):
        r, r0 = a * F * t(np.radians(lat)) ** n, a * F * t(p0) ** n
        g = n * (np.radians(lon) - l0)
        return east + r * np.sin(g), north + r0 - r * np.cos(g)
    return project


france = conic(44, 49, 46.5, 3, 700000, 6600000)                             # EPSG:2154, Lambert 93
estonia = conic(58, 59 + 1 / 3, 57.51755393055556, 24, 500000, 6375000)      # EPSG:3301


# ---- National laser scans. Each gives a grid with north at the top, its north-west corner and its step.
SCAN_STEP = 2.0


def image(name, url):
    path = cached(name, url)
    try:
        picture = Image.open(path)
        picture.load()
    except Exception:
        os.remove(path)
        raise RuntimeError(f'{name}: not a picture')
    return picture


def wcs_grid(kind, surface, west, south, east, north):
    """Scans that a service cuts out: one request for the whole square."""
    w, h = int((east - west) / SCAN_STEP), int((north - south) / SCAN_STEP)
    box = f'{west:.0f},{south:.0f},{east:.0f},{north:.0f}'
    if kind == 'pl' and surface:
        url = ('https://mapy.geoportal.gov.pl/wss/service/PZGIK/NMPT/GRID1/WCS/DigitalSurfaceModel?SERVICE=WCS'
               f'&VERSION=1.0.0&REQUEST=GetCoverage&COVERAGE=DSM_PL-KRON86-NH&CRS=EPSG:2180&BBOX={box}&WIDTH={w}&HEIGHT={h}&FORMAT=image/x-aaigrid')
        return ascii_grid(cached(f'pl-surface-{box}.asc', url))
    if kind == 'pl':
        url = ('https://mapy.geoportal.gov.pl/wss/service/PZGIK/NMT/GRID1/WCS/DigitalTerrainModelFormatTIFF?SERVICE=WCS'
               f'&VERSION=1.0.0&REQUEST=GetCoverage&COVERAGE=DTM_PL-KRON86-NH_TIFF&CRS=EPSG:2180&BBOX={box}&WIDTH={w}&HEIGHT={h}&FORMAT=image/tiff')
    elif kind == 'no':
        model = 'dom' if surface else 'dtm'
        url = (f'https://hoydedata.no/arcgis/services/NHM_{model.upper()}_25833/ImageServer/WCSServer?SERVICE=WCS&VERSION=1.0.0'
               f'&REQUEST=GetCoverage&COVERAGE=nhm_{model}_topo_25833&CRS=EPSG:25833&BBOX={box}&WIDTH={w}&HEIGHT={h}&FORMAT=GeoTIFF')
    elif kind == 'cz':
        url = (f'https://ags.cuzk.cz/arcgis2/rest/services/{"dmp1g" if surface else "dmr5g"}/ImageServer/exportImage?bbox={box}&bboxSR=32633'
               f'&imageSR=32633&size={w},{h}&format=tiff&pixelType=F32&interpolation=RSP_BilinearInterpolation&f=image')
    elif kind.startswith('us'):
        url = (f'https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage?bbox={box}&bboxSR=326{kind[2:]}'
               f'&imageSR=326{kind[2:]}&size={w},{h}&format=tiff&pixelType=F32&interpolation=RSP_BilinearInterpolation&f=image')
    elif kind == 'fr':
        layer = f'IGNF_LIDAR-HD_{"MNS" if surface else "MNT"}_ELEVATION.ELEVATIONGRIDCOVERAGE.LAMB93'
        url = (f'https://data.geopf.fr/wms-r?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS={layer}&STYLES=normal&CRS=EPSG:2154'
               f'&BBOX={box}&WIDTH={w}&HEIGHT={h}&FORMAT=image/geotiff')
    elif kind == 'fi':
        url = ('https://paituli.csc.fi/geoserver/wcs?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage&COVERAGEID=paituli__mml_dem_2m_2018'
               f'&FORMAT=image/tiff&SUBSET=E({west:.0f},{east:.0f})&SUBSET=N({south:.0f},{north:.0f})')
    elif kind == 'he':
        url = ('https://inspire-hessen.de/raster/dgm1/ows?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage&COVERAGEID=he_dgm1&FORMAT=image/tiff'
               f'&SUBSET=E({west:.0f},{east:.0f})&SUBSET=N({south:.0f},{north:.0f})')
    elif kind == 'bw':
        url = ('https://owsproxy.lgl-bw.de/owsproxy/wcs/WCS_INSP_BW_Hoehe_Coverage_DGM1?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage'
               f'&COVERAGEID=EL.ElevationGridCoverage&FORMAT=image/tiff&SUBSET=E({west:.0f},{east:.0f})&SUBSET=N({south:.0f},{north:.0f})')
    elif kind == 'ee':
        url = ('https://teenus.maaamet.ee/ows/wcs-dtm?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage&COVERAGEID=dtm-1&FORMAT=image/tiff'
               f'&SUBSET=x({west:.0f},{east:.0f})&SUBSET=y({south:.0f},{north:.0f})')
    elif kind == 'sk':
        url = ('https://inspirews.skgeodesy.sk/geoserver/el/ows?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage&COVERAGEID=el__EL.GridCoverage'
               f'&FORMAT=image/tiff&SUBSET=E({west:.0f},{east:.0f})&SUBSET=N({south:.0f},{north:.0f})')
    picture = image(f'{kind}-{"surface-" if surface else ""}{box}.tif', url)
    if picture.mode.startswith('I;16'):  # whole metres: smoothed over nine metres
        grid = np.frombuffer(picture.tobytes(), dtype='>i2' if picture.mode.endswith('B') else '<i2').reshape(picture.size[::-1]).astype(np.float64)
        grid[grid <= 0] = np.nan
        for _ in range(2):
            grid = box_blur(grid, 2)
    elif picture.mode == 'F':
        grid = np.asarray(picture, dtype=np.float64)
    else:
        raise RuntimeError(f'{kind}: not a grid of heights')
    return grid, west, north, (east - west) / grid.shape[1]


def box_blur(grid, r):
    n = 2 * r + 1
    padded = np.pad(grid, r, mode='edge')
    total = np.zeros_like(grid)
    for dy in range(n):
        for dx in range(n):
            total += padded[dy:dy + grid.shape[0], dx:dx + grid.shape[1]]
    return total / n ** 2


def tiled_grid(kind, surface, west, south, east, north, degrees):
    """Scans published as tiles: the pieces of them that the square needs."""
    w, h = int((east - west) / SCAN_STEP), int((north - south) / SCAN_STEP)
    grid = np.full((h, w), np.nan)
    def put(tile, x, y):  # x, y: the north-west corner of the tile in metres
        col, row = int(round((x - west) / SCAN_STEP)), int(round((north - y) / SCAN_STEP))
        c0, r0, c1, r1 = max(col, 0), max(row, 0), min(col + tile.shape[1], w), min(row + tile.shape[0], h)
        if c1 > c0 and r1 > r0:
            grid[r0:r1, c0:c1] = tile[r0 - row:r1 - row, c0 - col:c1 - col]
    if kind == 'at':
        size = 50000
        for e in range(int(west // size) * size, int(east) + 1, size):
            for n in range(int(south // size) * size, int(north) + 1, size):
                name = 'DSM' if surface else 'DTM'
                cog = Cog(f'https://data.bev.gv.at/download/ALS/{name}/20230915/ALS_{name}_CRS3035RES50000mN{n}E{e}.tif')
                x0, y0, step, _ = cog.geo()
                step *= cog.info(0)[0] / cog.info(1)[0]  # the first overview, two metres fine
                a, b = int((max(west, e) - x0) / step), int((y0 - min(north, n + size)) / step)
                c, d = int((min(east, e + size) - x0) / step) + 1, int((y0 - max(south, n)) / step) + 1
                piece, none = cog.window(a, b, c, d, 1)
                piece = piece.astype(np.float64)
                if none is not None:
                    piece[piece == none] = np.nan
                put(piece, x0 + a * step, y0 - b * step)
    elif kind == 'by':
        for e in range(int(west // 1000), int(east // 1000) + 1):
            for n in range(int(south // 1000), int(north // 1000) + 1):
                cog = Cog(f'https://download1.bayernwolke.de/a/dgm/dgm1/{e}_{n}.tif')
                piece, none = cog.window(0, 0, 1000, 1000)
                piece = piece.astype(np.float64)
                if none is not None:
                    piece[piece == none] = np.nan
                put(piece.reshape(500, 2, 500, 2).mean(axis=(1, 3)), e * 1000, n * 1000 + 1000)
    elif kind == 'tn':
        # Tiles of half a kilometre: the service lists those of a square and packs the chosen ones together.
        layer, page = 'inqlid2014_dsmf_asc' if surface else 'inqlid2014_dtm_asc', 'https://siat.provincia.tn.it/stem/services/'
        listed = json.loads(fetch('https://siat.provincia.tn.it/geoserver/stem/wfs?service=WFS&version=1.1.0&request=GetFeature&outputFormat=application/json'
                                  f'&typeName=stem:{layer}&srsName=EPSG:25832&bbox={west:.0f},{south:.0f},{east:.0f},{north:.0f},EPSG:25832'))
        for item in listed['features']:
            place = item['properties']['location']
            path = os.path.join(CACHE, 'scans', 'tn-' + os.path.basename(place))
            if not os.path.exists(path):
                time.sleep(3)  # the service asks for slow work (HTTP 429)
                order = json.loads(fetch(page + 'merge', json.dumps({'files': [place]}).encode(), kind='application/json'))
                ticket = f'id={order["id"]}&token={order["token"]}'
                for _ in range(60):
                    state = json.loads(fetch(page + 'file/info?' + ticket))['state']
                    if state:
                        break
                    time.sleep(3)
                raw = fetch(page + 'file?' + ticket)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'wb') as f:
                    f.write(raw)
            for text in unpacked(open(path, 'rb').read()):
                tile, x, y, step = ascii_grid(text)
                k = int(round(SCAN_STEP / step))
                tile = tile[:tile.shape[0] // k * k, :tile.shape[1] // k * k].reshape(tile.shape[0] // k, k, tile.shape[1] // k, k)
                put(tile.max(axis=(1, 3)) if surface else tile.mean(axis=(1, 3)), x, y)
    elif kind == 'ch':
        # Tiles of one square kilometre, named after their south-west corner in kilometres; the newest of each.
        tiles = {}
        collection, resolution = ('swisssurface3d-raster', '0.5') if surface else ('swissalti3d', '2')
        url = (f'https://data.geo.admin.ch/api/stac/v0.9/collections/ch.swisstopo.{collection}/items?limit=100&bbox='
               + ','.join(f'{v:.5f}' for v in degrees))
        while url:
            page = json.loads(fetch(url))
            for item in page.get('features', []):
                for key, asset in item.get('assets', {}).items():
                    parts = key.split('_')
                    if len(parts) == 6 and parts[3] == resolution and key.endswith('.tif'):
                        e, n = (int(v) for v in parts[2].split('-'))
                        if (e, n) not in tiles or tiles[(e, n)][0] < parts[1]:
                            tiles[(e, n)] = (parts[1], asset['href'])
            url = next((link['href'] for link in page.get('links', []) if link.get('rel') == 'next'), None)
        for (e, n), (_, href) in tiles.items():
            tile = tiff(cached(os.path.basename(href), href))
            if surface:  # half a metre fine: the highest point in every cell of two metres
                tile = tile.reshape(tile.shape[0] // 4, 4, tile.shape[1] // 4, 4).max(axis=(1, 3))
            put(tile, e * 1000, n * 1000 + 1000)
    return grid, west, north, SCAN_STEP


PROJECTIONS = {'pl': poland, 'no': utm(33), 'ch': swiss, 'at': europe, 'by': utm(32), 'he': utm(32), 'bw': utm(32), 'cz': utm(33),
               'fr': france, 'fi': finland, 'ee': estonia, 'sk': utm(34), 'tn': utm(32), **{f'us{z}': utm(z) for z in range(10, 20)}}
WITH_SURFACE = ('pl', 'no', 'ch', 'at', 'cz', 'fr', 'tn')  # also a scan of the tops of the trees and the roofs
CREDITS = {
    'pl': 'GUGiK', 'no': '© Kartverket', 'ch': 'swisstopo', 'at': 'BEV', 'by': 'Bayerische Vermessungsverwaltung', 'he': 'HVBG',
    'bw': 'LGL, www.lgl-bw.de', 'cz': 'ČÚZK', 'fr': 'IGN', 'fi': 'Maanmittauslaitos', 'jp': 'GSI Japan', 'us': 'USGS', 'ee': 'Maa- ja Ruumiamet', 'sk': 'ÚGKK SR',
    'tn': 'Provincia autonoma di Trento',
    'sn': 'GeoSN', 'th': 'GDI-Th', 'at-photo': 'basemap.at'}


def japan(lat, lon):
    """The tiles of the Japanese survey: five metres fine from the laser scan, ten metres elsewhere."""
    result = np.full(lat.shape, np.nan)
    for layer, z in (('dem5a_png', 15), ('dem_png', 14)):
        n = 256 * 2 ** z
        x = (lon + 180) / 360 * n - .5
        y = (1 - np.arcsinh(np.tan(np.radians(lat))) / math.pi) / 2 * n - .5
        x0, y0 = int(x.min() // 256), int(y.min() // 256)
        mosaic = np.full(((int(y.max() // 256) - y0 + 2) * 256, (int(x.max() // 256) - x0 + 2) * 256), np.nan)
        for ty in range(y0, y0 + mosaic.shape[0] // 256):
            for tx in range(x0, x0 + mosaic.shape[1] // 256):
                try:
                    rgb = np.asarray(image(f'jp-{layer}-{z}-{tx}-{ty}.png', f'https://cyberjapandata.gsi.go.jp/xyz/{layer}/{z}/{tx}/{ty}.png').convert('RGB'), dtype=np.float64)
                except Exception:
                    continue
                v = rgb[..., 0] * 65536 + rgb[..., 1] * 256 + rgb[..., 2]
                v = np.where(v == 8388608, np.nan, np.where(v > 8388608, v - 16777216, v)) * .01
                mosaic[(ty - y0) * 256:(ty - y0 + 1) * 256, (tx - x0) * 256:(tx - x0 + 1) * 256] = v
        found = bilinear(mosaic, x - x0 * 256, y - y0 * 256)
        result = np.where(np.isnan(result), found, result)
    return result


def bilinear(grid, fx, fy):
    ix = np.clip(np.floor(fx).astype(int), 0, grid.shape[1] - 2)
    iy = np.clip(np.floor(fy).astype(int), 0, grid.shape[0] - 2)
    ax, ay = np.clip(fx - ix, 0, 1), np.clip(fy - iy, 0, 1)
    value = (grid[iy, ix] * (1 - ax) * (1 - ay) + grid[iy, ix + 1] * ax * (1 - ay)
             + grid[iy + 1, ix] * (1 - ax) * ay + grid[iy + 1, ix + 1] * ax * ay)
    return np.where((fx < -1) | (fy < -1) | (fx > grid.shape[1]) | (fy > grid.shape[0]), np.nan, value)


def places(frame, size, step, centred=False):
    """Latitudes and longitudes of a grid, rows from south to north: its corners, or the middles of its cells."""
    count = int(round(size / step)) + (0 if centred else 1)
    i, j = np.meshgrid(np.arange(count), np.arange(count))
    shift = .5 if centred else 0
    return (frame.lat + (-size / 2 + (j + shift) * step) / frame.ky, frame.lon + (-size / 2 + (i + shift) * step) / frame.kx)


def scanned(frame, size, step, kind, surface=False):
    """Heights of a laser scan at the points of a grid; NaN where it has none."""
    lat, lon = places(frame, size, step)
    if kind == 'jp':
        return japan(lat, lon)
    e, n = PROJECTIONS[kind](lat, lon)
    west, south = math.floor((e.min() - 20) / 100) * 100, math.floor((n.min() - 20) / 100) * 100
    east, north = math.ceil((e.max() + 20) / 100) * 100, math.ceil((n.max() + 20) / 100) * 100
    if kind in ('at', 'by', 'ch', 'tn'):
        degrees = (lon.min() - .001, lat.min() - .001, lon.max() + .001, lat.max() + .001)
        grid, west, north, cell = tiled_grid(kind, surface, west, south, east, north, degrees)
    else:
        grid, west, north, cell = wcs_grid(kind, surface, west, south, east, north)
    grid = np.where((grid < -500) | (grid > 9000), np.nan, grid)
    if kind.startswith('us') or kind in ('cz', 'fr'):
        grid = np.where(grid == 0, np.nan, grid)  # outside the country
    blur = int(step / cell) // 2
    if blur:
        grid = box_blur(grid, blur)
    return bilinear(grid, (e - west) / cell - .5, (north - n) / cell - .5)


# ---- What covers the land, everywhere in the world.
def worldcover(lat, lon, level):
    """Classes of ESA WorldCover: 10 trees, 20 shrubs, 30 grass, 40 crops, 50 built, 60 bare, 70 snow, 80 water, 90 wetland."""
    result = np.zeros(lat.shape, dtype=np.uint8)
    for a in range(int(lat.min() // 3) * 3, int(lat.max()) + 1, 3):
        for o in range(int(lon.min() // 3) * 3, int(math.floor(lon.max())) + 1, 3):
            inside = (lat >= a) & (lat < a + 3) & (lon >= o) & (lon < o + 3)
            if not inside.any():
                continue
            name = f'{"N" if a >= 0 else "S"}{abs(a):02d}{"E" if o >= 0 else "W"}{abs(o):03d}'
            try:
                cog = Cog(f'https://esa-worldcover.s3.eu-central-1.amazonaws.com/v200/2021/map/ESA_WorldCover_10m_2021_v200_{name}_Map.tif')
            except Exception:
                continue  # sea
            x0, y0, step, _ = cog.geo()
            step *= cog.info(0)[0] / cog.info(level)[0]
            x, y = ((lon[inside] - x0) / step).astype(int), ((y0 - lat[inside]) / step).astype(int)
            grid, _ = cog.window(x.min(), y.min(), x.max() + 1, y.max() + 1, level)
            result[inside] = grid[y - y.min(), x - x.min()]
    return result


def crowns(frame):
    """Heights of the trees everywhere, about a metre fine, from the canopy height map of Meta and WRI."""
    lat, lon = places(frame, FINE_SIZE, FINE_STEP)
    result = np.zeros(lat.shape)
    n = 2 ** 9
    tx = np.floor((lon + 180) / 360 * n).astype(int)
    ty = np.floor((1 - np.arcsinh(np.tan(np.radians(lat))) / math.pi) / 2 * n).astype(int)
    mx, my = web(lat, lon)
    for x, y in set(zip(tx.ravel().tolist(), ty.ravel().tolist())):
        key = ''.join(str(((x >> i) & 1) + 2 * ((y >> i) & 1)) for i in range(8, -1, -1))
        inside = (tx == x) & (ty == y)
        try:
            cog = Cog(f'https://dataforgood-fb-data.s3.amazonaws.com/forests/v1/alsgedi_global_v6_float/chm/{key}.tif')
        except Exception:
            return None
        x0, y0, sx, sy = cog.geo()
        a, b = ((mx[inside] - x0) / sx).astype(int), ((y0 - my[inside]) / sy).astype(int)
        w, h = cog.info(0)
        grid, _ = cog.window(max(0, a.min() - 1), max(0, b.min() - 1), min(w, a.max() + 2), min(h, b.max() + 2))
        ox, oy = max(0, a.min() - 1), max(0, b.min() - 1)
        values = np.zeros(a.shape)
        for dy in (0, 1):  # the taller of the points of one cell
            for dx in (0, 1):
                values = np.maximum(values, grid[np.clip(b - oy + dy, 0, grid.shape[0] - 1), np.clip(a - ox + dx, 0, grid.shape[1] - 1)])
        result[inside] = np.where(values > 60, 0, values)
    return result


# ---- Aerial photographs that may be passed on: pictures cut out by a service, or tiles of a web map.
PHOTOS = {
    'pl': ('https://mapy.geoportal.gov.pl/wss/service/PZGIK/ORTO/WMS/HighResolution', 'Raster', 2180, poland),
    'ch': ('https://wms.geo.admin.ch/', 'ch.swisstopo.swissimage', 2056, swiss),
    'by': ('https://geoservices.bayern.de/od/wms/dop/v1/dop20', 'by_dop20c', 25832, utm(32)),
    'bw': ('https://owsproxy.lgl-bw.de/owsproxy/ows/WMS_LGL-BW_ATKIS_DOP_20_C', 'IMAGES_DOP_20_RGB', 25832, utm(32)),
    'he': ('https://www.gds-srv.hessen.de/cgi-bin/lika-services/ogc-free-images.ows', 'he_dop20_rgb', 25832, utm(32)),
    'th': ('https://www.geoproxy.geoportal-th.de/geoproxy/services/DOP20', 'th_dop', 25832, utm(32)),
    'sn': ('https://geodienste.sachsen.de/wms_geosn_dop-rgb/guest', 'sn_dop_020', 25833, utm(33)),
    'cz': ('https://ags.cuzk.cz/arcgis1/services/ORTOFOTO/MapServer/WMSServer', '0', 3857, web),
    'fr': ('https://data.geopf.fr/wms-r', 'HR.ORTHOIMAGERY.ORTHOPHOTOS', 2154, france),
}
TILES = {'at': 'https://mapsneu.wien.gv.at/basemap/bmaporthofoto30cm/normal/google3857/{z}/{y}/{x}.jpeg',
         'jp': 'https://cyberjapandata.gsi.go.jp/xyz/seamlessphoto/{z}/{x}/{y}.jpg'}


def photo(frame, kind):
    """The photograph of the square of PHOTO_SIZE around the hill, north at the top, PHOTO_STEP a pixel."""
    lat, lon = places(frame, PHOTO_SIZE, PHOTO_STEP, centred=True)
    lat, lon = lat[::-1], lon[::-1]
    if kind in TILES:
        z = 18 if kind == 'at' else 17
        n = 256 * 2 ** z
        x, y = (lon + 180) / 360 * n - .5, (1 - np.arcsinh(np.tan(np.radians(lat))) / math.pi) / 2 * n - .5
        x0, y0 = int(x.min() // 256), int(y.min() // 256)
        rgb = np.zeros(((int(y.max() // 256) - y0 + 1) * 256, (int(x.max() // 256) - x0 + 1) * 256, 3))
        for ty in range(y0, y0 + rgb.shape[0] // 256):
            for tx in range(x0, x0 + rgb.shape[1] // 256):
                tile = image(f'{kind}-photo-{z}-{tx}-{ty}.jpg', TILES[kind].format(x=tx, y=ty, z=z)).convert('RGB')
                rgb[(ty - y0) * 256:(ty - y0 + 1) * 256, (tx - x0) * 256:(tx - x0 + 1) * 256] = np.asarray(tile)
        fx, fy = x - x0 * 256, y - y0 * 256
        near = 360 / n * frame.kx  # metres a pixel
    else:
        if kind.startswith('us'):
            service, layer, code, project = 'us', '', 32600 + int(kind[2:]), PROJECTIONS[kind]
        else:
            service, layer, code, project = PHOTOS[kind]
        e, n = project(lat, lon)
        near = PHOTO_STEP / 2 * (1 / math.cos(math.radians(frame.lat)) if code == 3857 else 1)
        x0, y0 = np.floor(e.min() - 8), np.floor(n.min() - 8)
        w, h = int(np.ceil((e.max() + 8 - x0) / near)), int(np.ceil((n.max() + 8 - y0) / near))
        box = f'{x0:.2f},{y0:.2f},{x0 + w * near:.2f},{y0 + h * near:.2f}'
        rgb = np.zeros((h, w, 3))
        half = (h + 1) // 2  # some services refuse pictures over two thousand pixels: four pieces
        wide = (w + 1) // 2
        for r0, r1 in ((0, half), (half, h)):
            for c0, c1 in ((0, wide), (wide, w)):
                part = f'{x0 + c0 * near:.2f},{y0 + (h - r1) * near:.2f},{x0 + c1 * near:.2f},{y0 + (h - r0) * near:.2f}'
                if service == 'us':
                    url = ('https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox='
                           f'{part}&bboxSR={code}&imageSR={code}&size={c1 - c0},{r1 - r0}&format=jpg&f=image')
                else:
                    version = 'VERSION=1.3.0&CRS' if kind == 'fr' else 'VERSION=1.1.1&SRS'
                    url = (f'{service}?SERVICE=WMS&REQUEST=GetMap&LAYERS={layer}&STYLES=&{version}=EPSG:{code}'
                           f'&BBOX={part}&WIDTH={c1 - c0}&HEIGHT={r1 - r0}&FORMAT=image/jpeg')
                piece = image(f'{kind}-photo-{part}.jpg', url).convert('RGB')
                if piece.size != (c1 - c0, r1 - r0):
                    raise RuntimeError(f'{kind}: not the photograph asked for')
                rgb[r0:r1, c0:c1] = np.asarray(piece)
        fx, fy, near = (e - x0) / near - .5, (y0 + h * near - n) / near - .5, PHOTO_STEP / 2
    reach = PHOTO_STEP / near / 4
    result = sum(np.stack([bilinear(rgb[..., c], fx + dx * reach, fy + dy * reach) for c in range(3)], axis=-1)
                 for dy in (-1, 1) for dx in (-1, 1)) / 4  # four samples a pixel, so that nothing shimmers
    result = np.clip(np.nan_to_num(result), 0, 255)
    if (result.sum(axis=2) > 750).mean() > .4 or (result.sum(axis=2) < 6).mean() > .2:
        raise RuntimeError(f'{kind}: an empty photograph')
    return Image.fromarray(np.round(result).astype(np.uint8), mode='RGB')


# ---- Where every hill stands on its site.
def ski_jumps(frame, centre):
    """The ski jumps drawn on the map, as pairs of points."""
    lat, lon = centre
    answer = overpass(f'[out:json][timeout:60];(way["piste:type"="ski_jump"](around:900,{lat},{lon});'
                      f'way["man_made"="ski_jump"](around:900,{lat},{lon});way["building"="ski_jump"](around:900,{lat},{lon}););out geom;')
    lines = []
    for way in answer['elements']:
        points = np.array([frame.metres(p['lat'], p['lon']) for p in way.get('geometry', [])])
        if len(points) < 2:
            continue
        middle = points.mean(axis=0)
        _, _, axes = np.linalg.svd(points - middle)
        along = (points - middle) @ axes[0]
        if along.max() - along.min() > 40:
            lines.append((middle + axes[0] * along.min(), middle + axes[0] * along.max()))
    return lines


def settle(at, profile, starts):
    """Moves the landing hill over the ground from each of the starts (point, direction, reach along, across
    and turn, and how strongly it keeps to the point and to the direction) and keeps the place where the ground has its shape and lies level across."""
    xs, ys, widths = (np.array(profile[k], dtype=float) for k in ('xs', 'ys', 'widths'))
    best = (1e30, None, None, 0, 0, 0)
    def search(point, turns, alongs, acrosses, home, known, stiff):
        nonlocal best
        for turn in turns:
            a = np.array([math.sin(turn), math.cos(turn)])
            r = np.array([a[1], -a[0]])
            A, C = np.meshgrid(alongs, acrosses)
            e0, n0 = point[0] + a[0] * A + r[0] * C, point[1] + a[1] * A + r[1] * C
            e, n = e0[..., None] + a[0] * xs, n0[..., None] + a[1] * xs
            d = at(e, n) - ys
            mean = d.mean(axis=2)
            lean = at(e + r[0] * widths, n + r[1] * widths) - at(e - r[0] * widths, n - r[1] * widths)
            cost = (d * d).mean(axis=2) - mean ** 2 + .25 * (lean ** 2).mean(axis=2) + home * ((e0 - point[0]) ** 2 + (n0 - point[1]) ** 2) + stiff * (turn - known) ** 2
            cost = np.where(np.isnan(cost), 1e29, cost)
            k = np.unravel_index(np.argmin(cost), cost.shape)
            if cost[k] < best[0]:
                best = (float(cost[k]), np.array([e0[k], n0[k]]), turn, float(mean[k]), known, stiff)
    for point, turn, along, across, swing, home, stiff in starts:
        search(point, np.arange(-swing, swing + .001, .0873) + turn if swing else [turn],
               np.arange(-along, along + 1, 8), np.arange(-across, across + 1, 8), home, turn, stiff)
    for step, swing in ((2, .035), (1, .012)):
        _, point, turn, _, known, stiff = best
        if point is None:
            break
        best = (1e30, None, None, 0, 0, 0)
        search(point, np.linspace(turn - swing * 2, turn + swing * 2, 9), np.arange(-5 * step, 5 * step + .1, step), np.arange(-5 * step, 5 * step + .1, step), 0, known, stiff)
    return best[:4]


def hills_of_the_pack(profiles):
    """The built-in hills that have a shape in the 3D view and a place on the map, hills close together as one site."""
    by_key = {(p['name'], float(p['k']), float(p['hs'])): p for p in profiles if 'certificate' in p}
    hills = []
    for name in sorted(os.listdir(PACKS)):
        if not name.endswith('.json'):
            continue
        with open(os.path.join(PACKS, name)) as f:
            for hill in json.load(f)['profiles']:
                where, profile = hill.get('location') or {}, by_key.get((hill['name'], float(hill['k']), float(hill['hs'])))
                if profile and 'latitude' in where and all(h['id'] != profile['certificate'] for h in hills):
                    hills.append({'id': profile['certificate'], 'country': hill['country'], 'name': hill['name'], 'where': where, 'profile': profile})
    sites = []
    for hill in sorted(hills, key=lambda h: -h['profile']['k']):
        frame = Frame(hill['where']['latitude'], hill['where']['longitude'])
        for site in sites:
            if any(math.hypot(*frame.metres(h['where']['latitude'], h['where']['longitude'])) < SITE for h in site):
                site.append(hill)
                break
        else:
            sites.append([hill])
    return sites


GERMANY = {'Oberstdorf': 'by', 'Garmisch-Partenkirchen': 'by', 'Berchtesgaden': 'by', 'Bischofsgrun': 'by', 'Titisee-Neustadt': 'bw', 'Hinterzarten': 'bw',
           'Baiersbronn': 'bw', 'Degenfeld': 'bw', 'Schonach': 'bw', 'Willingen': 'he'}
GERMAN_PHOTOS = {'Oberhof': 'th', 'Brotterode': 'th', 'Lauscha': 'th', 'Klingenthal': 'sn', 'Oberwiesenthal': 'sn'}


def sources(hill):
    """The laser scan and the photograph for this hill, where they are open."""
    country, name = hill['country'], hill['name'].replace(' (OLD)', '')
    if country == 'GER':
        return GERMANY.get(name), GERMANY.get(name) or GERMAN_PHOTOS.get(name)
    if name == 'Predazzo':
        return 'tn', None
    if country == 'USA':
        kind = f'us{int((hill["where"]["longitude"] + 180) // 6) + 1}'
        return kind, kind
    scan = {'POL': 'pl', 'NOR': 'no', 'SUI': 'ch', 'AUT': 'at', 'CZE': 'cz', 'FRA': 'fr', 'FIN': 'fi', 'JPN': 'jp', 'EST': 'ee', 'SVK': 'sk'}.get(country)
    return scan, scan if scan in PHOTOS or scan in TILES else None


def make(site):
    name = site[0]['id']
    print(f'{name}: {", ".join(h["id"] for h in site)}', flush=True)
    kind, seen = sources(site[0])
    lat = sum(h['where']['latitude'] for h in site) / len(site)
    lon = sum(h['where']['longitude'] for h in site) / len(site)
    # The middle of the picture lies some way down the landing hills, where the stadium is.
    turns = [math.radians(h['where']['direction']) for h in site if 'direction' in h['where']]
    if turns:
        lat, lon = Frame(lat, lon).degrees(110 * sum(map(math.sin, turns)) / len(turns), 110 * sum(map(math.cos, turns)) / len(turns))
    frame = Frame(lat, lon)
    near, far = heights(frame, NEAR_SIZE, NEAR_STEP, 14), heights(frame, FAR_SIZE, FAR_STEP, 10)
    fine = trees = None
    if kind:
        try:
            exact = scanned(frame, NEAR_SIZE, NEAR_STEP, kind)
            known = ~np.isnan(exact)
            if known.mean() > .4:
                # The scan stands on another height datum: the coarse heights are moved to it.
                shift = float(np.median(exact[known] - near[known]))
                far += shift
                near = np.where(known, exact, near + shift)
                fine = scanned(frame, FINE_SIZE, FINE_STEP, kind)
                gaps = np.isnan(fine)
                print(f'  laser scan {kind}: {known.mean() * 100:.0f}% of the area, moved by {shift:+.1f} m')
                if kind in WITH_SURFACE:
                    # Over the ground the surface has the trees themselves, every crown and every gap. Single
                    # high cells are poles and wires, not trees.
                    top = scanned(frame, FINE_SIZE, FINE_STEP, kind, surface=True)
                    rise = np.where(np.isnan(top) | gaps, 0, top - fine)
                    around = box_blur((rise > 2.5).astype(np.float64), 1)
                    trees = np.where((around > .4) & (rise > 1.5), np.clip(rise, 0, 50), 0)
                if gaps.any():
                    fine = np.where(gaps, heights(frame, FINE_SIZE, FINE_STEP, 14) + shift, fine)
            else:
                print(f'  laser scan {kind}: only {known.mean() * 100:.0f}% of the area')
        except Exception as error:
            fine = None
            print(f'  laser scan {kind} failed: {error}')
    try:
        high = crowns(frame)
        if high is not None:
            # From pictures of the summer: also the beeches and maples that a scan in winter looks through.
            trees = high if trees is None else np.where(trees > 0, trees, np.where(high > 5, high, 0))
    except Exception as error:
        print(f'  canopy heights failed: {error}')
    classes = worldcover(*places(frame, COVER_SIZE, COVER_STEP, centred=True), 0)
    a, o = places(frame, FAR_SIZE, FAR_STEP / 3, centred=True)
    land = worldcover(a, o, 2)
    cells = int(FAR_SIZE / FAR_STEP)
    share = lambda *kinds: (np.isin(land, kinds)[:cells * 3, :cells * 3].reshape(cells, 3, cells, 3).mean(axis=(1, 3)) * 255).round().astype(np.uint8)
    cover = np.stack([share(10), share(60, 70, 100), share(80)], axis=-1)

    grid, step, size = (fine, FINE_STEP, FINE_SIZE) if fine is not None else (near, NEAR_STEP, NEAR_SIZE)
    at = lambda e, n: bilinear(grid, (e + size / 2) / step, (n + size / 2) / step)
    lines = ski_jumps(frame, (lat, lon)) if any('direction' not in h['where'] for h in site) else []
    placed = {}
    for hill in site:
        profile, where = hill['profile'], hill['where']
        point = np.array(frame.metres(where['latitude'], where['longitude']))
        if 'direction' in where:
            starts = [(point, math.radians(where['direction']), 64, 24, .0873, .001, 40 if fine is not None else 2000)]
        else:
            starts = []
            for a, b in lines:
                for p, q in ((a, b), (b, a)):
                    d = (q - p) / np.hypot(*(q - p))
                    starts.append(((p + q) / 2, math.atan2(d[0], d[1]), np.hypot(*(q - p)) / 2 + 40, 16, .0873, 0, 40))
            if not starts:
                starts = [(point, 0, 240, 240, math.pi, .00004, 0)]
        cost, edge, turn, lift = settle(at, profile, starts)
        if edge is None:
            print(f'  {hill["id"]}: no place found')
            continue
        d = np.array([math.sin(turn), math.cos(turn)])
        top, bottom = edge - d * profile['inrun'], edge + d * profile['xEnd']
        found = frame.degrees(*edge)
        placed[hill['id']] = {'top': [round(float(v), 1) for v in top], 'bottom': [round(float(v), 1) for v in bottom],
                              'latitude': round(found[0], 6), 'longitude': round(found[1], 6), 'direction': round(math.degrees(turn) % 360, 1),
                              'altitude': round(lift), 'rms': round(math.sqrt(max(cost, 0)), 2)}
        if 'judges' in where:
            placed[hill['id']]['judges'] = where['judges']
        moved = math.hypot(*(edge - point))
        old = where.get('direction')
        print(f'  {hill["id"]}: off the ground by {placed[hill["id"]]["rms"]:.2f} m, {"direction found " + str(placed[hill["id"]]["direction"]) if old is None else f"turned by {(math.degrees(turn) - old + 180) % 360 - 180:+.1f}"}, '
              f'moved by {moved:.0f} m, {lift:.0f} m above the sea', flush=True)
    buildings, forests, roads, rivers, water, parking, open_, lifts = features(frame, (lat, lon), MAP_RADIUS)

    path = lambda part: os.path.join(OUT, f'{name}-{part}')
    nearLow, farLow = store(near, path('near.png'), .1), store(far, path('far.png'), 1.0)
    result = {'format': 'sjsim-surroundings', 'version': 2, 'id': name,
              'centre': {'lat': round(lat, 7), 'lon': round(lon, 7)}, 'hills': placed,
              'near': {'size': NEAR_SIZE, 'step': NEAR_STEP, 'low': nearLow, 'scale': .1},
              'far': {'size': FAR_SIZE, 'step': FAR_STEP, 'low': farLow, 'scale': 1.0},
              'cover': {'size': COVER_SIZE, 'step': COVER_STEP}, 'land': {'size': FAR_SIZE, 'step': FAR_STEP}}
    Image.fromarray(classes[::-1].copy(), mode='L').save(path('cover.png'), optimize=True)
    Image.fromarray(cover[::-1].copy(), mode='RGB').save(path('land.png'), optimize=True)
    for part in ('fine.png', 'trees.png', 'photo.jpg'):
        if os.path.exists(path(part)):
            os.remove(path(part))
    if fine is not None:
        result['fine'] = {'size': FINE_SIZE, 'step': FINE_STEP, 'low': store(fine, path('fine.png'), .05), 'scale': .05}
        result['scan'] = CREDITS[kind[:2]]
    if trees is not None:
        Image.fromarray(np.clip(np.round(trees[::-1]), 0, 50).astype(np.uint8), mode='L').save(path('trees.png'), optimize=True)
        result['trees'] = {'size': FINE_SIZE, 'step': FINE_STEP, 'scale': 1.0}
    if seen:
        try:
            photo(frame, seen).save(path('photo.jpg'), quality=74, optimize=True, progressive=True)
            result['photo'] = {'size': PHOTO_SIZE, 'step': PHOTO_STEP, 'credit': CREDITS.get(f'{seen}-photo') or CREDITS[seen[:2]]}
        except Exception as error:
            print(f'  photograph {seen} failed: {error}')
    result.update({'buildings': buildings, 'forests': forests, 'roads': roads, 'rivers': rivers, 'water': water, 'parking': parking, 'open': open_, 'lifts': lifts})
    with open(path('map.json').replace('-map.json', '.json'), 'w') as f:
        json.dump(result, f, separators=(',', ':'))
    files = [f for f in os.listdir(OUT) if f.startswith(name + '-') or f == name + '.json']
    print(f'  {len(buildings)} buildings, {len(forests)} forests, {len(roads)} roads, {len(rivers)} rivers, {len(water)} lakes, {len(lifts)} lifts; '
          f'trees on {(trees > 3).mean() * 100 if trees is not None else 0:.0f}%; photograph {"yes" if "photo" in result else "no"}; '
          f'{sum(os.path.getsize(os.path.join(OUT, f)) for f in files) / 1e6:.2f} MB', flush=True)


def main(arguments):
    os.makedirs(OUT, exist_ok=True)
    with open(arguments[0]) as f:
        profiles = json.load(f)
    wanted, part, parts = set(), 0, 1
    for argument in arguments[1:]:
        if '/' in argument:  # 1/3: only every third site, for several processes at once
            part, parts = (int(v) for v in argument.split('/'))
        else:
            wanted.add(argument)
    sites = [site for site in hills_of_the_pack(profiles) if not wanted or any(h['id'] in wanted for h in site)]
    for site in sites[part % parts::parts]:
        try:
            make(site)
        except Exception as error:
            print(f'! {site[0]["id"]} failed: {error}', flush=True)
            continue
        # The index: which data belong to which hill.
        with open(os.path.join(OUT, '.lock'), 'w') as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            index = {}
            for name in sorted(os.listdir(OUT)):
                if name.endswith('.json') and name != 'index.json':
                    with open(os.path.join(OUT, name)) as f:
                        index.update({hill: name[:-5] for hill in json.load(f)['hills']})
            with open(os.path.join(OUT, 'index.json'), 'w') as f:
                json.dump({'format': 'sjsim-surroundings-index', 'version': 1, 'hills': dict(sorted(index.items()))}, f, indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
