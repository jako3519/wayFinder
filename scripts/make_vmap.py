#!/usr/bin/env python3
"""Build a compact vector map for on-device heading-up rendering.

Reads an OSM XML extract and writes data/aarhus.vmap. The device draws this
file directly, so rotated roads stay sharp and the microSD copy stays small.

Usage:
  python3 scripts/make_vmap.py --osm data/osm/aarhus.osm --out data/aarhus.vmap
"""

from __future__ import annotations

import argparse
import math
import struct
import xml.etree.ElementTree as ET
from pathlib import Path

KIND_WATER = 1
KIND_PARK = 2
KIND_FOREST = 3
KIND_GRASS = 4
KIND_ROAD = 5

ROAD_CLASS = {
    "service": 1,
    "cycleway": 2,
    "residential": 3,
    "unclassified": 3,
    "living_street": 3,
    "tertiary": 4,
    "tertiary_link": 4,
    "secondary": 5,
    "secondary_link": 5,
    "primary": 6,
    "primary_link": 6,
    "trunk": 6,
    "trunk_link": 6,
    "motorway": 6,
    "motorway_link": 6,
}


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


def area_kind(tags: dict[str, str]) -> int | None:
    if tags.get("natural") in {"water", "bay"} or tags.get("waterway") == "riverbank":
        return KIND_WATER
    if tags.get("landuse") == "basin":
        return KIND_WATER
    if tags.get("leisure") in {"park", "garden"}:
        return KIND_PARK
    if tags.get("landuse") == "forest":
        return KIND_FOREST
    if tags.get("landuse") in {"grass", "recreation_ground", "meadow", "village_green"}:
        return KIND_GRASS
    return None


def perp_m(p, a, b) -> float:
    lat0 = math.radians((a[1] + b[1]) * 0.5)
    ax = a[0] * 111320.0 * math.cos(lat0)
    ay = a[1] * 110540.0
    bx = b[0] * 111320.0 * math.cos(lat0)
    by = b[1] * 110540.0
    px = p[0] * 111320.0 * math.cos(lat0)
    py = p[1] * 110540.0
    dx, dy = bx - ax, by - ay
    length = math.hypot(dx, dy)
    if length < 0.01:
        return math.hypot(px - ax, py - ay)
    return abs(dy * px - dx * py + bx * ay - by * ax) / length


def simplify(pts: list[tuple[float, float]], tol_m: float) -> list[tuple[float, float]]:
    if len(pts) < 3:
        return pts
    stack = [(0, len(pts) - 1)]
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    while stack:
        start, end = stack.pop()
        best_i = -1
        best_d = tol_m
        for i in range(start + 1, end):
            d = perp_m(pts[i], pts[start], pts[end])
            if d > best_d:
                best_d = d
                best_i = i
        if best_i >= 0:
            keep[best_i] = True
            stack.append((start, best_i))
            stack.append((best_i, end))
    return [p for p, flag in zip(pts, keep) if flag]


def e7(v: float) -> int:
    return int(round(v * 1e7))


def pack_feature(kind: int, cls: int, pts: list[tuple[float, float]]) -> bytes:
    lons = [p[0] for p in pts]
    lats = [p[1] for p in pts]
    out = struct.pack(
        "<BBHiiii",
        kind,
        cls,
        len(pts),
        e7(min(lats)),
        e7(min(lons)),
        e7(max(lats)),
        e7(max(lons)),
    )
    for lon, lat in pts:
        out += struct.pack("<ii", e7(lat), e7(lon))
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--osm", default="data/osm/aarhus.osm")
    ap.add_argument("--out", default="data/aarhus.vmap")
    args = ap.parse_args()

    root = ET.parse(args.osm).getroot()
    nodes = {
        n.attrib["id"]: (float(n.attrib["lon"]), float(n.attrib["lat"]))
        for n in root.findall("node")
    }
    ways = {w.attrib["id"]: w for w in root.findall("way")}

    features: list[bytes] = []
    areas: list[tuple[int, list[tuple[float, float]]]] = []
    roads: list[tuple[int, list[tuple[float, float]]]] = []

    for way in ways.values():
        tags = tags_of(way)
        pts = way_points(way, nodes)
        if len(pts) < 2:
            continue
        kind = area_kind(tags)
        closed = pts[0] == pts[-1] and len(pts) >= 4
        if kind and closed:
            areas.append((kind, pts))
            continue
        highway = tags.get("highway")
        if highway in ROAD_CLASS:
            roads.append((ROAD_CLASS[highway], pts))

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
            way = ways.get(member.attrib["ref"])
            if way is None:
                continue
            pts = way_points(way, nodes)
            if len(pts) >= 2:
                outers.append(pts)
        for ring in stitch_rings(outers):
            areas.append((kind, ring))

    for kind, pts in areas:
        simple = simplify(pts, 3.0)
        if len(simple) >= 4:
            features.append(pack_feature(kind, 0, simple))
    for cls, pts in roads:
        simple = simplify(pts, 1.6)
        if len(simple) >= 2:
            features.append(pack_feature(KIND_ROAD, cls, simple))

    blob = b"WFV1" + struct.pack("<II", len(features), 0) + b"".join(features)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(blob)
    print(f"Wrote {out} ({len(features)} features, {len(blob)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
