#!/usr/bin/env python3
"""Build T.A.S.K. Deck 'United States by state' PMTiles sub-catalogs from maps/c/united-states.txt.

State and territory bounding boxes come from US Census Bureau Cartographic Boundary Files
(cb_2018_us_state_20m / TIGER/Line, public domain). Each state lists every existing
United-States-*.pmtiles pack from geekgarage/dualmesh kort-3 whose bounding box intersects
the state's bounding box.
"""
import os
import re

ROOT = "/workspace/tdeck-dualmesh-home"
US_FILE = f"{ROOT}/maps/c/united-states.txt"
OUT_INDEX = f"{ROOT}/maps/us-states.txt"
OUT_DIR = f"{ROOT}/maps/us"
os.makedirs(OUT_DIR, exist_ok=True)

# Format: (name, slug, min_lat, max_lat, min_lon, max_lon)
# Source: US Census Bureau Cartographic Boundary (cb_2018_us_state_20m, public domain).
# Alaska includes an extra eastern-hemisphere Aleutian Islands box handled below.
STATES = [
    ("Alabama", "alabama", 30.2233, 35.0080, -88.4732, -84.8891),
    ("Alaska", "alaska", 51.2142, 71.3651, -179.1489, -129.9795),
    ("Arizona", "arizona", 31.3322, 37.0043, -114.8165, -109.0452),
    ("Arkansas", "arkansas", 33.0041, 36.4996, -94.6179, -89.6443),
    ("California", "california", 32.5342, 42.0095, -124.4096, -114.1312),
    ("Colorado", "colorado", 36.9924, 41.0034, -109.0603, -102.0415),
    ("Connecticut", "connecticut", 40.9801, 42.0506, -73.7278, -71.7870),
    ("Delaware", "delaware", 38.4510, 39.8390, -75.7887, -75.0489),
    ("District of Columbia", "district-of-columbia", 38.7916, 38.9955, -77.1198, -76.9094),
    ("Florida", "florida", 24.5231, 31.0009, -87.6349, -80.0314),
    ("Georgia", "georgia", 30.3579, 35.0007, -85.6052, -80.8397),
    ("Hawaii", "hawaii", 18.9104, 22.2356, -160.2471, -154.8068),
    ("Idaho", "idaho", 41.9881, 49.0011, -117.2430, -111.0436),
    ("Illinois", "illinois", 36.9703, 42.5085, -91.5131, -87.4948),
    ("Indiana", "indiana", 37.7717, 41.7606, -88.0978, -84.7846),
    ("Iowa", "iowa", 40.3755, 43.5012, -96.6397, -90.1401),
    ("Kansas", "kansas", 36.9930, 40.0032, -102.0517, -94.5884),
    ("Kentucky", "kentucky", 36.4971, 39.1475, -89.5715, -81.9650),
    ("Louisiana", "louisiana", 28.9286, 33.0195, -94.0431, -88.8170),
    ("Maine", "maine", 43.0584, 47.4597, -71.0839, -66.9499),
    ("Maryland", "maryland", 37.9117, 39.7230, -79.4877, -75.0489),
    ("Massachusetts", "massachusetts", 41.2380, 42.8866, -73.5081, -69.9284),
    ("Michigan", "michigan", 41.6961, 48.2388, -90.4181, -82.4135),
    ("Minnesota", "minnesota", 43.4994, 49.3844, -97.2392, -89.4917),
    ("Mississippi", "mississippi", 30.1739, 34.9961, -91.6550, -88.0979),
    ("Missouri", "missouri", 35.9957, 40.6136, -95.7747, -89.0988),
    ("Montana", "montana", 44.3582, 49.0014, -116.0500, -104.0391),
    ("Nebraska", "nebraska", 39.9999, 43.0017, -104.0535, -95.3083),
    ("Nevada", "nevada", 35.0019, 42.0022, -120.0057, -114.0396),
    ("New Hampshire", "new-hampshire", 42.6970, 45.3055, -72.5572, -70.6106),
    ("New Jersey", "new-jersey", 38.9285, 41.3574, -75.5596, -73.8940),
    ("New Mexico", "new-mexico", 31.3323, 37.0002, -109.0502, -103.0020),
    ("New York", "new-york", 40.4961, 45.0159, -79.7622, -71.8562),
    ("North Carolina", "north-carolina", 33.8423, 36.5881, -84.3219, -75.4606),
    ("North Dakota", "north-dakota", 45.9351, 49.0006, -104.0489, -96.5545),
    ("Ohio", "ohio", 38.4032, 41.9775, -84.8203, -80.5187),
    ("Oklahoma", "oklahoma", 33.6158, 37.0023, -103.0026, -94.4307),
    ("Oregon", "oregon", 41.9918, 46.2920, -124.5662, -116.4635),
    ("Pennsylvania", "pennsylvania", 39.7198, 42.2699, -80.5199, -74.6895),
    ("Rhode Island", "rhode-island", 41.1463, 42.0188, -71.8628, -71.1206),
    ("South Carolina", "south-carolina", 32.0346, 35.2154, -83.3539, -78.5420),
    ("South Dakota", "south-dakota", 42.4796, 45.9455, -104.0577, -96.4366),
    ("Tennessee", "tennessee", 34.9830, 36.6781, -90.3103, -81.6469),
    ("Texas", "texas", 25.8374, 36.5007, -106.6456, -93.5083),
    ("Utah", "utah", 36.9979, 42.0016, -114.0530, -109.0411),
    ("Vermont", "vermont", 42.7269, 45.0167, -73.4377, -71.4646),
    ("Virginia", "virginia", 36.5407, 39.4660, -83.6754, -75.2423),
    ("Washington", "washington", 45.5435, 49.0025, -124.7631, -116.9160),
    ("West Virginia", "west-virginia", 37.2015, 40.6388, -82.6447, -77.7195),
    ("Wisconsin", "wisconsin", 42.4919, 47.0806, -92.8881, -86.8054),
    ("Wyoming", "wyoming", 40.9947, 45.0059, -111.0569, -104.0522),
    # US Territories (covered by part-5, part-6, part-7 packs in kort-3)
    ("American Samoa", "american-samoa", -14.55, -11.04, -171.10, -168.10),
    ("Guam & N. Mariana Is.", "guam-cnmi", 13.23, 20.56, 144.61, 146.07),
    ("Puerto Rico & USVI", "puerto-rico-usvi", 17.67, 18.52, -67.95, -64.56),
]

def parse_coord(val, hemi):
    v = float(val)
    if hemi in ("S", "W"):
        v = -v
    return v

PACK_RE = re.compile(
    r"^(\S+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(.+?)\s*\((\d+(?:\.\d+)?)([NS])-(\d+(?:\.\d+)?)([NS])\s+(\d+(?:\.\d+)?)([EW])-(\d+(?:\.\d+)?)([EW])\)\s*$"
)

packs = []
with open(US_FILE) as f:
    for raw in f:
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        m = PACK_RE.match(line)
        if not m:
            raise ValueError(f"Unparsed pack line: {line}")
        fname, bstr, zoom, url, label = m.group(1), m.group(2), m.group(3), m.group(4), m.group(5)
        lat1, lat2 = parse_coord(m.group(6), m.group(7)), parse_coord(m.group(8), m.group(9))
        lon1, lon2 = parse_coord(m.group(10), m.group(11)), parse_coord(m.group(12), m.group(13))
        min_lat, max_lat = min(lat1, lat2), max(lat1, lat2)
        min_lon, max_lon = min(lon1, lon2), max(lon1, lon2)
        # Note: part-7-01 has (14S-14S 171W-169W) rounded to integer; give 0.6 deg pad for rounded labels
        if min_lat == max_lat:
            min_lat -= 0.6
            max_lat += 0.6
        packs.append({
            "file": fname,
            "bytes": int(bstr),
            "zoom": zoom,
            "url": url,
            "raw_label": f"{label} ({m.group(6)}{m.group(7)}-{m.group(8)}{m.group(9)} {m.group(10)}{m.group(11)}-{m.group(12)}{m.group(13)})",
            "min_lat": min_lat, "max_lat": max_lat,
            "min_lon": min_lon, "max_lon": max_lon,
        })

def intersects(a_lat0, a_lat1, a_lon0, a_lon1, b_lat0, b_lat1, b_lon0, b_lon1):
    return (a_lat0 <= b_lat1 and a_lat1 >= b_lat0 and a_lon0 <= b_lon1 and a_lon1 >= b_lon0)

def fmt_size(b):
    gb = b / (1024 ** 3)
    if gb >= 0.95:
        return f"{gb:.1f} GB"
    mb = max(1, round(b / (1024 ** 2)))
    return f"{mb} MB"

index_lines = [
    "# T.A.S.K. Deck US Map Packs by State (50 states, DC & territories)",
    "# State bounding boxes: US Census Bureau Cartographic Boundary (cb_2018_us_state_20m, public domain).",
    "# Packs hosted by DualMesh (geekgarage/dualmesh kort-3). Map data © OpenStreetMap contributors (ODbL).",
]

summary = {}
for name, slug, lat0, lat1, lon0, lon1 in STATES:
    matched = []
    for p in packs:
        hit = intersects(lat0, lat1, lon0, lon1, p["min_lat"], p["max_lat"], p["min_lon"], p["max_lon"])
        # Alaska Aleutian Islands extend across the 180° meridian into 172E-180E
        if not hit and slug == "alaska":
            hit = intersects(51.2, 55.0, 172.0, 180.0, p["min_lat"], p["max_lat"], p["min_lon"], p["max_lon"])
        if hit:
            matched.append(p)
    total_b = sum(p["bytes"] for p in matched)
    summary[name] = (len(matched), total_b, [p["file"] for p in matched])
    index_lines.append(f"> us/{slug}.txt {name} ({len(matched)}p, {fmt_size(total_b)})")

    st_lines = [
        f"# {name} — {len(matched)} pack(s), total {fmt_size(total_b)}",
        "# Bounds: US Census Bureau Cartographic Boundary (public domain).",
        "# Packs hosted by DualMesh (geekgarage/dualmesh kort-3). Map data © OpenStreetMap contributors (ODbL).",
    ]
    for p in matched:
        st_lines.append(f'{p["file"]} {p["bytes"]} {p["zoom"]} {p["url"]} {p["raw_label"]}')
    with open(f"{OUT_DIR}/{slug}.txt", "w") as sf:
        sf.write("\n".join(st_lines) + "\n")

with open(OUT_INDEX, "w") as f:
    f.write("\n".join(index_lines) + "\n")

# Add US by state to top of maps/catalog.txt (idempotent)
cat_path = f"{ROOT}/maps/catalog.txt"
with open(cat_path) as f:
    cat_lines = f.read().splitlines()
if not any("us-states.txt" in l for l in cat_lines):
    out_cat = []
    inserted = False
    for l in cat_lines:
        out_cat.append(l)
        if not inserted and l.startswith("# Map data"):
            out_cat.append("> us-states.txt United States (by state)")
            inserted = True
    if not inserted:
        out_cat.insert(0, "> us-states.txt United States (by state)")
    with open(cat_path, "w") as f:
        f.write("\n".join(out_cat) + "\n")

print(f"Built {len(STATES)} state/territory catalogs from {len(packs)} US packs.")
for sample in ["New York", "Texas", "California", "Florida", "Alaska", "Hawaii", "District of Columbia", "Puerto Rico & USVI"]:
    cnt, tb, fns = summary[sample]
    print(f"  {sample}: {cnt} packs, {fmt_size(tb)} -> {', '.join(fns)}")
