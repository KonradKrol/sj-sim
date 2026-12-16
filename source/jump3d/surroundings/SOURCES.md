# Map data of the 3D surroundings

The files here are made by `scripts/fetch-hill-surroundings.py`.

- `<hill>-fine.png`: heights 2 m apart close to the hill, from the national laser scans of the ground:
  - Wisła, Zakopane: Główny Urząd Geodezji i Kartografii, Numeryczny Model Terenu (https://www.geoportal.gov.pl),
    open data free of charge.
  - Engelberg: Federal Office of Topography swisstopo, swissALTI3D (https://www.swisstopo.admin.ch),
    open government data.
  - Lillehammer: © Kartverket, hoydedata.no, CC BY 4.0.
  The near heights of these hills come from the same scans.
- `<hill>-trees.png`: how tall the trees stand, 2 m apart, the laser scan of the surface (tops of the trees and
  roofs) less the scan of the ground, from the same offices: GUGiK Numeryczny Model Pokrycia Terenu,
  swisstopo swissSURFACE3D Raster, Kartverket Digital overflatemodell.
- `<hill>-photo.jpg`: the aerial photograph of the land near the hill, 1 m a pixel:
  - Wisła, Zakopane: Główny Urząd Geodezji i Kartografii, ortofotomapa (https://www.geoportal.gov.pl),
    open data free of charge.
  - Engelberg: Federal Office of Topography swisstopo, SWISSIMAGE (https://www.swisstopo.admin.ch),
    open government data.
  The aerial photographs of Norway may not be passed on, and the Slovenian server was down: Lillehammer and
  Planica have none.
- `<hill>-near.png`, `<hill>-far.png`: otherwise heights from Terrain Tiles on AWS Open Data
  (https://registry.opendata.aws/terrain-tiles/), Terrarium format by Mapzen, built from SRTM, EU-DEM,
  national elevation models and other sources listed there.
- `<hill>.json`: buildings, forests, roads, water and land use from OpenStreetMap.
  © OpenStreetMap contributors, available under the Open Database License (ODbL):
  https://www.openstreetmap.org/copyright
