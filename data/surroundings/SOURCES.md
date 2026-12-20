# Map data of the 3D surroundings

The files here are made by `scripts/fetch-hill-surroundings.py` for every hill whose place is known. `index.json` tells
which map belongs to which hill: hills that stand beside each other share one. The `scan` and `photo` entries of every
`<place>.json` name the office whose data that map holds.

- `<place>-fine.png`: heights close to the hill from national laser scans of the ground,
  `<place>-trees.png`: how tall the trees stand, the scan of the surface less the scan of the ground:
  - Poland: Główny Urząd Geodezji i Kartografii (https://www.geoportal.gov.pl), open data free of charge.
  - Norway: © Kartverket, hoydedata.no, CC BY 4.0.
  - Switzerland: Federal Office of Topography swisstopo (https://www.swisstopo.admin.ch), open government data.
  - Austria: Bundesamt für Eich- und Vermessungswesen (BEV, https://www.bev.gv.at), CC BY 4.0.
  - Bavaria: Bayerische Vermessungsverwaltung (https://www.geodaten.bayern.de), CC BY 4.0.
  - Hesse: Hessische Verwaltung für Bodenmanagement und Geoinformation (HVBG), open data.
  - Baden-Württemberg: LGL, www.lgl-bw.de, dl-de/by-2-0.
  - Czechia: ČÚZK (https://geoportal.cuzk.cz), CC BY 4.0.
  - France: IGN (https://geoservices.ign.fr), Licence Ouverte 2.0.
  - Finland: Maanmittauslaitos, National Land Survey of Finland, CC BY 4.0.
  - Japan: Geospatial Information Authority of Japan (GSI tiles, https://maps.gsi.go.jp/development/ichiran.html).
  - United States: U.S. Geological Survey, 3D Elevation Program, public domain.
  - Estonia: elevation data, Maa- ja Ruumiamet (Republic of Estonia Land and Spatial Development Board), taken 2026-12-17,
    Open Data Licence of the board (https://geoportaal.maaamet.ee/opendata-licence).
  - Slovakia: ÚGKK SR, products of airborne laser scanning (https://www.geoportal.sk), CC BY 4.0.
  - Trentino: Provincia autonoma di Trento, LiDAR PAT 2014 with the flights of 2018 (https://siat.provincia.tn.it/stem),
    Creative Commons Attribution.
- `<place>-photo.jpg`: aerial photographs of the land near the hill: GUGiK, swisstopo (SWISSIMAGE), basemap.at
  (CC BY 4.0), Bayerische Vermessungsverwaltung, HVBG, LGL, GeoSN (dl-de/by-2-0), GDI-Th (dl-de/by-2-0), ČÚZK, IGN,
  GSI and USGS/USDA (NAIP). Countries whose photographs may not be passed on have none.
- Where no scan of the trees is open: their heights from the High Resolution Canopy Height Maps by Meta and the World
  Resources Institute, CC BY 4.0.
- `<place>-cover.png`, `<place>-land.png`: what covers the land, from ESA WorldCover 2021 (© ESA WorldCover project,
  contains modified Copernicus Sentinel data), CC BY 4.0.
- `<place>-near.png`, `<place>-far.png`: otherwise heights from Terrain Tiles on AWS Open Data
  (https://registry.opendata.aws/terrain-tiles/), Terrarium format by Mapzen, built from SRTM, EU-DEM, national
  elevation models and other sources listed there.
- `<place>.json`: buildings, forests, roads, water, lifts and land use from OpenStreetMap.
  © OpenStreetMap contributors, available under the Open Database License (ODbL):
  https://www.openstreetmap.org/copyright
