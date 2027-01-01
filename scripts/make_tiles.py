#!/usr/bin/env python3
"""Render offline raster tiles from OpenStreetMap data.

This script does not download tiles from tile.openstreetmap.org.
The OSMF tile usage policy forbids bulk download and offline prefetch
from those servers. Instead it reads OSM XML (Overpass or the OSM map
API) and draws a simple high-contrast raster suitable for a bike computer.

Usage:
  python3 scripts/make_tiles.py --preset aarhus --out tiles
  python3 scripts/make_tiles.py --bbox 10.15,56.12,10.26,56.19 --zoom 13-15 --out tiles

Output layout matches the simulator and the microSD card:
  tiles/{z}/{x}/{y}.png
"""

from __future__ import annotations

import argparse
import math
import os
import sys
import time
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageDraw

USER_AGENT = "JakobBikeComputer/1.0 (offline OSM renderer; not a tile scraper)"
TILE = 256

PRESETS = {
    "aarhus": {
        # Sample loop plus a margin around Aarhus C.
        "bbox": (10.175, 56.125, 10.245, 56.175),
        "zoom": (13, 15),
    }
}


def lonlat_to_world(lon: float, lat: float, zoom: int) -> tuple[float, float]:
    n = 2 ** zoom
    x = (lon + 180.0) / 360.0 * n * TILE
    lat = max(min(lat, 85.0511), -85.0511)
    s = math.sin(math.radians(lat))
    y = (0.5 - math.log((1 + s) / (1 - s)) / (4 * math.pi)) * n * TILE
    return x, y


def tiles_for_bbox(bbox, zoom: int):
    west, south, east, north = bbox
    x0, y0 = lonlat_to_world(west, north, zoom)
    x1, y1 = lonlat_to_world(east, south, zoom)
    tx0, ty0 = int(x0 // TILE), int(y0 // TILE)
    tx1, ty1 = int(x1 // TILE), int(y1 // TILE)
    for ty in range(ty0, ty1 + 1):
        for tx in range(tx0, tx1 + 1):
            yield tx, ty


def fetch(url: str, data: bytes | None = None) -> bytes:
    req = urllib.request.Request(url, data=data, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=90) as resp:
        return resp.read()


def download_osm(bbox, cache: Path) -> ET.Element:
    if cache.exists() and cache.stat().st_size > 100:
        print(f"Using cached OSM extract {cache}")
        return ET.parse(cache).getroot()

    west, south, east, north = bbox
    # Split into small map-API windows so each request stays under the node cap.
    step = 0.02
    roots = []
    lat = south
    while lat < north:
        lon = west
        while lon < east:
            w, s = lon, lat
            e, n = min(lon + step, east), min(lat + step, north)
            url = (
                "https://api.openstreetmap.org/api/0.6/map?bbox="
                f"{w:.5f},{s:.5f},{e:.5f},{n:.5f}"
            )
            print(f"GET {url}")
            try:
                xml = fetch(url)
                roots.append(ET.fromstring(xml))
            except Exception as exc:
                print(f"  map API failed ({exc}); trying Overpass")
                query = f"""
                [out:xml][timeout:60];
                (
                  way["highway"]({s},{w},{n},{e});
                  way["waterway"]({s},{w},{n},{e});
                  way["natural"="water"]({s},{w},{n},{e});
                  way["leisure"="park"]({s},{w},{n},{e});
                );
                (._;>;);
                out body;
                """
                xml = fetch(
                    "https://overpass.kumi.systems/api/interpreter",
                    data=urllib.parse.urlencode({"data": query}).encode(),
                )
                roots.append(ET.fromstring(xml))
            time.sleep(1.1)  # be polite
            lon += step
        lat += step

    merged = ET.Element("osm")
    seen = set()
    for root in roots:
        for child in list(root):
            key = (child.tag, child.attrib.get("id"))
            if key in seen:
                continue
            seen.add(key)
            merged.append(child)
    cache.parent.mkdir(parents=True, exist_ok=True)
    ET.ElementTree(merged).write(cache, encoding="utf-8", xml_declaration=True)
    print(f"Wrote {cache} ({len(seen)} objects)")
    return merged


def way_style(tags: dict) -> tuple[tuple[int, int, int], int] | None:
    if tags.get("natural") == "water" or tags.get("waterway") == "riverbank":
        return (40, 90, 150), 0
    if "waterway" in tags:
        return (50, 110, 180), 2
    if tags.get("leisure") == "park" or tags.get("landuse") in {"forest", "grass", "recreation_ground"}:
        return (28, 70, 36), 0
    highway = tags.get("highway")
    if not highway:
        return None
    if highway in {"motorway", "trunk", "primary"}:
        return (230, 190, 70), 4
    if highway in {"secondary", "tertiary"}:
        return (220, 220, 210), 3
    if highway in {"cycleway", "path", "footway", "bridleway"}:
        return (80, 200, 120), 2
    return (150, 150, 150), 2


def render(root: ET.Element, bbox, zmin: int, zmax: int, out: Path) -> int:
    nodes = {}
    for node in root.findall("node"):
        nodes[node.attrib["id"]] = (float(node.attrib["lon"]), float(node.attrib["lat"]))

    ways = []
    for way in root.findall("way"):
        tags = {t.attrib["k"]: t.attrib["v"] for t in way.findall("tag")}
        style = way_style(tags)
        if style is None:
            continue
        pts = [nodes[nd.attrib["ref"]] for nd in way.findall("nd") if nd.attrib["ref"] in nodes]
        if len(pts) >= 2:
            ways.append((pts, style, "area" if style[1] == 0 else "line"))

    count = 0
    for zoom in range(zmin, zmax + 1):
        for tx, ty in tiles_for_bbox(bbox, zoom):
            img = Image.new("RGB", (TILE, TILE), (12, 16, 14))
            draw = ImageDraw.Draw(img)
            origin_x = tx * TILE
            origin_y = ty * TILE
            for pts, (color, width), kind in ways:
                pix = []
                for lon, lat in pts:
                    wx, wy = lonlat_to_world(lon, lat, zoom)
                    pix.append((wx - origin_x, wy - origin_y))
                if kind == "area" and len(pix) >= 3:
                    draw.polygon(pix, fill=color)
                else:
                    draw.line(pix, fill=color, width=max(1, width + zoom - 14))
            dest = out / str(zoom) / str(tx)
            dest.mkdir(parents=True, exist_ok=True)
            img.save(dest / f"{ty}.png", optimize=True)
            count += 1
    return count


def parse_zoom(text: str) -> tuple[int, int]:
    if "-" in text:
        a, b = text.split("-", 1)
        return int(a), int(b)
    z = int(text)
    return z, z


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--preset", choices=sorted(PRESETS))
    ap.add_argument("--bbox", help="west,south,east,north")
    ap.add_argument("--zoom", default="13-15")
    ap.add_argument("--out", default="tiles")
    ap.add_argument("--osm", help="Existing .osm XML extract")
    args = ap.parse_args()

    if args.preset:
        preset = PRESETS[args.preset]
        bbox = preset["bbox"]
        zmin, zmax = preset["zoom"]
    elif args.bbox:
        parts = [float(x) for x in args.bbox.split(",")]
        if len(parts) != 4:
            print("bbox must be west,south,east,north", file=sys.stderr)
            return 2
        bbox = tuple(parts)
        zmin, zmax = parse_zoom(args.zoom)
    else:
        print("Give --preset aarhus or --bbox", file=sys.stderr)
        return 2

    out = Path(args.out)
    if args.osm:
        root = ET.parse(args.osm).getroot()
    else:
        cache = Path("data") / "osm" / f"{args.preset or 'custom'}.osm"
        root = download_osm(bbox, cache)

    n = render(root, bbox, zmin, zmax, out)
    print(f"Wrote {n} tiles under {out}/{{z}}/{{x}}/{{y}}.png")
    print("Copy the tiles folder to the microSD card root for the device.")
    print("Attribution: © OpenStreetMap contributors, ODbL.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
