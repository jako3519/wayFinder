#!/usr/bin/env python3
"""Render offline raster tiles from OpenStreetMap data.

This script does not download tiles from tile.openstreetmap.org.
The OSMF tile usage policy forbids bulk download and offline prefetch
from those servers. Instead it reads OSM XML and draws a dark,
anti-aliased cartographic style sized for the 240x320 Wayfinder display.

Usage:
  python3 scripts/make_tiles.py --preset aarhus --out tiles
  python3 scripts/make_tiles.py --bbox 10.15,56.12,10.26,56.19 --zoom 13-15 --out tiles

Output layout matches the simulator and the microSD card:
  tiles/{z}/{x}/{y}.png
"""

from __future__ import annotations

import argparse
import math
import sys
import time
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

USER_AGENT = "Wayfinder/1.0 (offline OSM renderer; not a tile scraper)"
TILE = 256

# Dark navy palette. Low noise, water and parks readable, roads hierarchical.
COL_LAND = (11, 18, 32, 255)
COL_WATER = (18, 64, 104, 255)
COL_WATER_EDGE = (42, 108, 148, 255)
COL_PARK = (22, 52, 36, 255)
COL_FOREST = (16, 42, 30, 255)
COL_GRASS = (20, 46, 34, 255)
COL_MINOR = (38, 54, 72, 255)
COL_RES = (58, 76, 98, 255)
COL_TERT = (78, 98, 120, 255)
COL_SEC = (132, 152, 172, 255)
COL_PRIM = (176, 192, 208, 255)
COL_CYCLE = (34, 68, 56, 255)
COL_CASING = (8, 12, 22, 255)
COL_LABEL = (176, 188, 204, 255)
COL_HALO = (11, 18, 32, 230)

PRESETS = {
    "aarhus": {
        # Sample loop plus a margin around Aarhus C, harbour and the bay.
        "bbox": (10.175, 56.125, 10.245, 56.175),
        "zoom": (13, 15),
    }
}

def lonlat_to_world(lon: float, lat: float, zoom: int, scale: int = 1) -> tuple[float, float]:
    n = 2 ** zoom
    size = TILE * scale
    x = (lon + 180.0) / 360.0 * n * size
    lat = max(min(lat, 85.0511), -85.0511)
    s = math.sin(math.radians(lat))
    y = (0.5 - math.log((1 + s) / (1 - s)) / (4 * math.pi)) * n * size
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
    step = 0.015
    roots = []
    lat = south
    while lat < north - 1e-9:
        lon = west
        while lon < east - 1e-9:
            w, s = lon, lat
            e, n = min(lon + step, east), min(lat + step, north)
            url = (
                "https://api.openstreetmap.org/api/0.6/map?bbox="
                f"{w:.5f},{s:.5f},{e:.5f},{n:.5f}"
            )
            print(f"GET {url}")
            xml = None
            last_exc = None
            for attempt in range(4):
                try:
                    xml = fetch(url)
                    break
                except Exception as exc:
                    last_exc = exc
                    time.sleep(1.5 * (attempt + 1))
            if xml is None:
                raise RuntimeError(f"OSM map API failed: {last_exc}")
            roots.append(ET.fromstring(xml))
            time.sleep(1.1)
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


def tags_of(el: ET.Element) -> dict[str, str]:
    return {t.attrib["k"]: t.attrib["v"] for t in el.findall("tag")}


def way_points(way: ET.Element, nodes: dict) -> list[tuple[float, float]]:
    pts = []
    for nd in way.findall("nd"):
        pt = nodes.get(nd.attrib["ref"])
        if pt is not None:
            pts.append(pt)
    return pts


def stitch_rings(segments: list[list[tuple[float, float]]]) -> list[list[tuple[float, float]]]:
    unused = [list(seg) for seg in segments if len(seg) >= 2]
    rings = []
    while unused:
        ring = unused.pop()
        changed = True
        while changed:
            changed = False
            for i, seg in enumerate(unused):
                if ring[-1] == seg[0]:
                    ring.extend(seg[1:])
                elif ring[-1] == seg[-1]:
                    ring.extend(reversed(seg[:-1]))
                elif ring[0] == seg[-1]:
                    ring = seg[:-1] + ring
                elif ring[0] == seg[0]:
                    ring = list(reversed(seg[1:])) + ring
                else:
                    continue
                unused.pop(i)
                changed = True
                break
        if len(ring) >= 4:
            rings.append(ring)
    return rings


def area_kind(tags: dict[str, str]) -> str | None:
    if tags.get("natural") in {"water", "bay"} or tags.get("waterway") == "riverbank":
        return "water"
    if tags.get("landuse") == "basin":
        return "water"
    if tags.get("leisure") in {"park", "garden"}:
        return "park"
    if tags.get("landuse") == "forest":
        return "forest"
    if tags.get("landuse") in {"grass", "recreation_ground", "meadow", "village_green"}:
        return "grass"
    return None


def road_style(highway: str, zoom: int) -> tuple[tuple[int, int, int, int], float, int] | None:
    """Return fill colour, width in output pixels, and draw rank."""
    if highway in {"motorway", "trunk", "primary"}:
        return COL_PRIM, 3.4 if zoom >= 15 else 2.6, 50
    if highway == "secondary":
        return COL_SEC, 2.8 if zoom >= 15 else 2.2, 40
    if highway == "tertiary":
        return COL_TERT, 2.2 if zoom >= 15 else 1.7, 30
    if highway in {"residential", "unclassified", "living_street"}:
        if zoom < 14:
            return None
        return COL_RES, 1.5 if zoom >= 15 else 1.15, 20
    if highway in {"cycleway"}:
        if zoom < 15:
            return None
        return COL_CYCLE, 1.15, 15
    if highway in {"service"} and zoom >= 15:
        return COL_MINOR, 0.9, 10
    return None


def project(pts, zoom: int, scale: int, origin_x: float, origin_y: float):
    out = []
    for lon, lat in pts:
        wx, wy = lonlat_to_world(lon, lat, zoom, scale)
        out.append((wx - origin_x, wy - origin_y))
    return out


def draw_polyline(draw: ImageDraw.ImageDraw, pix, color, width: float):
    if len(pix) < 2:
        return
    w = max(1, int(round(width)))
    draw.line(pix, fill=color, width=w, joint="curve")
    r = w / 2.0
    for x, y in (pix[0], pix[-1]):
        draw.ellipse((x - r, y - r, x + r, y + r), fill=color)


def fill_poly(draw: ImageDraw.ImageDraw, pix, color):
    if len(pix) >= 3:
        draw.polygon(pix, fill=color)


class OsmMap:
    def __init__(self, root: ET.Element):
        self.nodes = {
            n.attrib["id"]: (float(n.attrib["lon"]), float(n.attrib["lat"]))
            for n in root.findall("node")
        }
        self.ways = {w.attrib["id"]: w for w in root.findall("way")}
        self.areas: list[tuple[str, list[tuple[float, float]]]] = []
        self.roads: list[tuple[str, str | None, list[tuple[float, float]]]] = []
        self.rivers: list[list[tuple[float, float]]] = []
        self._load_ways()
        self._load_relations(root)

    def _load_ways(self):
        for way in self.ways.values():
            tags = tags_of(way)
            pts = way_points(way, self.nodes)
            if len(pts) < 2:
                continue
            kind = area_kind(tags)
            closed = pts[0] == pts[-1] and len(pts) >= 4
            if kind and closed:
                self.areas.append((kind, pts))
                continue
            highway = tags.get("highway")
            if highway:
                self.roads.append((highway, tags.get("name"), pts))
                continue
            if tags.get("waterway") in {"river", "canal"}:
                self.rivers.append(pts)

    def _load_relations(self, root: ET.Element):
        for rel in root.findall("relation"):
            tags = tags_of(rel)
            if tags.get("type") != "multipolygon":
                continue
            kind = area_kind(tags)
            if kind is None:
                continue
            outers = []
            for member in rel.findall("member"):
                if member.attrib.get("type") != "way":
                    continue
                if member.attrib.get("role") not in {"outer", ""}:
                    continue
                way = self.ways.get(member.attrib["ref"])
                if way is None:
                    continue
                pts = way_points(way, self.nodes)
                if len(pts) >= 2:
                    outers.append(pts)
            for ring in stitch_rings(outers):
                self.areas.append((kind, ring))


def mosaic_origin(bbox, zoom: int, scale: int) -> tuple[int, int, int, int]:
    tiles = list(tiles_for_bbox(bbox, zoom))
    xs = [t[0] for t in tiles]
    ys = [t[1] for t in tiles]
    tx0, ty0, tx1, ty1 = min(xs), min(ys), max(xs), max(ys)
    return tx0, ty0, tx1, ty1


def render_zoom(osm: OsmMap, bbox, zoom: int, out: Path) -> int:
    scale = 3 if zoom >= 14 else 2
    tx0, ty0, tx1, ty1 = mosaic_origin(bbox, zoom, scale)
    width = (tx1 - tx0 + 1) * TILE * scale
    height = (ty1 - ty0 + 1) * TILE * scale
    origin_x = tx0 * TILE * scale
    origin_y = ty0 * TILE * scale
    img = Image.new("RGBA", (width, height), COL_LAND)
    draw = ImageDraw.Draw(img, "RGBA")

    area_colors = {
        "grass": COL_GRASS,
        "forest": COL_FOREST,
        "park": COL_PARK,
        "water": COL_WATER,
    }
    for kind in ("grass", "forest", "park", "water"):
        for area_kind_name, pts in osm.areas:
            if area_kind_name != kind:
                continue
            fill_poly(draw, project(pts, zoom, scale, origin_x, origin_y), area_colors[kind])

    river_w = (2.4 if zoom >= 15 else 1.6) * scale
    for pts in osm.rivers:
        draw_polyline(draw, project(pts, zoom, scale, origin_x, origin_y), COL_WATER_EDGE, river_w)

    styled = []
    for highway, name, pts in osm.roads:
        style = road_style(highway, zoom)
        if style is None:
            continue
        styled.append((style[2], style[0], style[1], name, pts, highway))
    styled.sort(key=lambda item: item[0])

    for _rank, color, width, _name, pts, highway in styled:
        pix = project(pts, zoom, scale, origin_x, origin_y)
        if highway in {"motorway", "trunk", "primary", "secondary", "tertiary"}:
            draw_polyline(draw, pix, COL_CASING, (width + 1.3) * scale)
        draw_polyline(draw, pix, color, width * scale)

    # Soften the supersampled mosaic. Street names are drawn upright on the device
    # so heading-up rotation does not turn labels sideways.
    rgb = img.convert("RGB")
    rgb = rgb.filter(ImageFilter.GaussianBlur(radius=0.28 * scale / 2))
    img = rgb.convert("RGBA")

    # Attribution lives on the device UI.
    count = 0
    for ty in range(ty0, ty1 + 1):
        for tx in range(tx0, tx1 + 1):
            left = (tx - tx0) * TILE * scale
            top = (ty - ty0) * TILE * scale
            crop = img.crop((left, top, left + TILE * scale, top + TILE * scale))
            tile = crop.resize((TILE, TILE), Image.Resampling.LANCZOS).convert("RGB")
            dest = out / str(zoom) / str(tx)
            dest.mkdir(parents=True, exist_ok=True)
            tile.save(dest / f"{ty}.png", optimize=True)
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

    osm = OsmMap(root)
    print(
        f"Loaded {len(osm.areas)} areas, {len(osm.roads)} roads, {len(osm.rivers)} waterways"
    )
    total = 0
    for zoom in range(zmin, zmax + 1):
        n = render_zoom(osm, bbox, zoom, out)
        print(f"zoom {zoom}: {n} tiles")
        total += n
    print(f"Wrote {total} tiles under {out}/{{z}}/{{x}}/{{y}}.png")
    print("Copy the tiles folder to the microSD card root for the device.")
    print("Attribution: © OpenStreetMap contributors, ODbL.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
