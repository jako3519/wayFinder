#!/usr/bin/env python3
"""Build a compact named-road index from an OSM XML extract.

The bike computer uses this to show the street of the next turn.
Only ways with a name and a highway tag are kept. Pass --near a GPX
file to keep roads within about 250 m of that track.
"""

import argparse
import math
import xml.etree.ElementTree as ET


def haversine_m(lat1, lon1, lat2, lon2):
    r = 6371000.0
    p1 = math.radians(lat1)
    p2 = math.radians(lat2)
    dphi = math.radians(lat2 - lat1)
    dlmb = math.radians(lon2 - lon1)
    h = math.sin(dphi / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dlmb / 2) ** 2
    return 2 * r * math.asin(min(1.0, math.sqrt(h)))


def load_gpx(path):
    root = ET.parse(path).getroot()
    pts = []
    for el in root.iter():
        if el.tag.endswith("trkpt") or el.tag.endswith("rtept"):
            pts.append((float(el.get("lat")), float(el.get("lon"))))
    return pts


def near_track(lat, lon, track, limit_m):
    # Coarse degree box first. 0.003 deg is about 300 m.
    for tlat, tlon in track:
        if abs(tlat - lat) > 0.004 or abs(tlon - lon) > 0.007:
            continue
        if haversine_m(lat, lon, tlat, tlon) <= limit_m:
            return True
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("osm")
    ap.add_argument("-o", "--output", required=True)
    ap.add_argument("--near")
    ap.add_argument("--limit-m", type=float, default=250.0)
    args = ap.parse_args()

    track = load_gpx(args.near) if args.near else []
    nodes = {}
    ways = []
    for _event, el in ET.iterparse(args.osm, events=("end",)):
        if el.tag == "node":
            nodes[el.get("id")] = (float(el.get("lat")), float(el.get("lon")))
            el.clear()
        elif el.tag == "way":
            name = None
            highway = None
            refs = []
            for child in el:
                if child.tag == "nd":
                    refs.append(child.get("ref"))
                elif child.tag == "tag":
                    if child.get("k") == "name":
                        name = child.get("v")
                    elif child.get("k") == "highway":
                        highway = child.get("v")
            if name and highway and len(refs) >= 2:
                ways.append((name, refs))
            el.clear()

    lines = ["# Wayfinder named roads. Each block is a street name and lat lon pairs."]
    kept = 0
    for name, refs in ways:
        pts = [nodes[r] for r in refs if r in nodes]
        if len(pts) < 2:
            continue
        if track and not any(near_track(lat, lon, track, args.limit_m) for lat, lon in pts):
            continue
        safe = name.replace("\n", " ").strip()
        if not safe:
            continue
        lines.append("N " + safe)
        for lat, lon in pts:
            lines.append("%.6f %.6f" % (lat, lon))
        kept += 1
    with open(args.output, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", kept, "roads to", args.output)


if __name__ == "__main__":
    main()
