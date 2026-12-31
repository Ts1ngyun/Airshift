"""Generate the original Frost Bay archipelago. No input art or maps.

Python 3.12 and NumPy. Supply a fresh --out directory; writes coast.grid,
range.txt and a build record there. The two runtime names are retained for
compatibility with the existing host and packaging manifest.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path
import struct

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
CELL = 8
NX, NY = 195, 157
SEED = 0x46_52_53_54
AIRPORT = (225, 222, 1430, 18, 8)  # north, east, length, height, yaw (deg)
# Original flight starts are retained as gameplay coordinates in the new world.
STARTS = {"jet": (-698, 0, 600, 0), "rotor": (-355, 0, 400, 0),
          "duel": (-2730, 0, 440, 0), "opponent": (2730, 0, 440, 180),
          "range": (-1000, -190, 210, 0)}
SUPPLY = [(2540, -1210), (-2540, 1120), (445, 2000), (-575, -2000)]
AA = [(-825, -280), (-866, 54), (-1116, -42), (-574, -120), (-263, -134),
      (-492, 333), (-98, 594), (205, 621), (658, 174), (870, 489), (194, -120),
      (-914, 357), (865, 944), (-830, -447)]
DISTRICTS = [
    [(-768, -153), (-867, -77), (-995, -345)],
    [(-537, -226), (-409, -78), (-336, 49)],
    [(-140, -125), (-56, -52), (143, -52)],
    [(-736, 127), (-584, 257), (-375, 412)],
    [(-284, 476), (132, 596), (474, 548)],
    [(542, 138), (762, 149), (938, 102)],
]
CALIBRATION = (-95, -30)
BOARDS = [(-96, -108), (-139, 64), (265, 37)]
# flight.js:130-134, ASUE (x,z,dx,dz) -> local (-z,x,-dz,dx).
FLYBYS = [(-15, 75, 0, 75), (400, -175, 0, 180),
          (475, 846, -446, 0), (1105, -368, 0, 290), (159, 0, 0, 90)]
# Footprints (centre X, centre Y, half axes, height) double as landmark anchors.
SITES = {
    "observatory": (987, -87, 50, 53, 282),
    "beacon": (99, -745, 22, 22, 51),
    "westpier": (-776, -503, 50, 33, 9),
    "seaplane": (409, -114, 67, 44, 14),
    "village": (-849, 219, 83, 44, 41),
    "research": (557, 1004, 75, 53, 93),
    "weather": (-462, 822, 38, 51, 175),
    "northdock": (1119, 399, 62, 46, 11),
    "bridge_a": (728, 578, 26, 29, 33),
    "bridge_b": (728, 849, 26, 29, 33),
    "lift": (815, 7, 27, 28, 72),
}
# Plan-view roads are a connected coastal network. The ferry landing and the
# two bridgeheads terminate on land; there is no hidden road across open water.
ROUTES = [
    (13, [(-1324, 5), (-1198, -132), (-1062, -234), (-939, -292), (-836, -349),
          (-727, -397), (-577, -368), (-505, -281), (-425, -211), (-219, -188),
          (-87, -157), (94, -108), (275, -78), (373, -35), (458, -48)]),
    (15, [(-1198, -132), (-1047, -60), (-870, -14), (-715, -33), (-587, -16),
          (-455, 23), (-296, 22), CALIBRATION, (91, -12), (251, 1),
          (403, 60), (560, 122), (744, 199), (902, 183), (1028, 221), (1151, 299)]),
    (12, [(-1198, -132), (-1179, 13), (-1098, 131), (-976, 163), (-877, 136),
          (-759, 150), (-666, 212), (-607, 306), (-496, 397), (-318, 478), (-213, 512)]),
    (11, [(-939, -292), (-921, -189), (-870, -14), (-877, 136), (-953, 250),
          (-925, 356), (-851, 419), (-724, 411), (-607, 306)]),
    (14, [(-496, 397), (-400, 468), (-318, 478), (-213, 512), (-102, 562), (36, 595),
          (196, 577), (338, 624), (459, 622), (552, 607), (676, 617), (728, 578)]),
    (10, [(-836, -349), (-852, -423), (-805, -459), (-753, -461), (-709, -434), (-727, -397)]),
    (12, [(-715, -33), (-670, -136), (-583, -214), (-505, -281)]),
    (10, [(728, 849), (757, 891), (751, 956), (711, 1014), (655, 1061),
          (557, 1079), (428, 1058), (332, 963), (274, 927)]),
    (13, [(-759, 150), (-658, 102), (-587, -16), (-545, -134), (-425, -211)]),
    (11, [(458, -48), (521, -13), (561, 48), (560, 122), (608, 143), (717, 122),
          (749, 72), (748, 23), (760, -31), (787, -49), (825, -38)]),
    (10, [(1028, 221), (1060, 266), (1071, 316), (1101, 336), (1151, 299), (1233, 276), (1277, 257)]),
    (12, [(-425, -211), (-336, -122), (-296, 22), (-211, 42), (-95, -30),
          (-39, -102), (-87, -157)]),
    (10, [(196, 577), (218, 539), (348, 555), (452, 577), (552, 607)]),
]


def smooth(lo, hi, v):
    a = np.clip((v - lo) / (hi - lo), 0., 1.)
    return a * a * (3. - 2. * a)


def noise(x, y, scale, channel):
    """Independent value noise layers with a quintic fade. Output -1..1."""
    rng = np.random.Generator(np.random.PCG64(SEED + channel))
    values = rng.uniform(-1., 1., size=(512, 512))
    x = x / scale + 191.36
    y = y / scale + 217.74
    i = np.floor(x).astype(np.int32)
    j = np.floor(y).astype(np.int32)

    def fade(t):
        return t*t*t*(t*(t*6 - 15) + 10)

    u, v = fade(x - i), fade(y - j)
    a, b, c, d = (values[(j + dy) % 512, (i + dx) % 512]
                  for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)))
    return ((1-u)*a + u*b)*(1-v) + ((1-u)*c + u*d)*v


def axes():
    return np.meshgrid(np.arange(-NX, NX+1, dtype=np.float64)*CELL,
                       np.arange(-NY, NY+1, dtype=np.float64)*CELL)


def landscape(x, y):
    # Ridge folds and wave-cut margins are independently warped, so bays have
    # narrow spits, submerged shelves and small stacks rather than simple ovals.
    u = x + 53*noise(x, y, 227, 0) + 13*noise(x, y, 66, 1) + 4*noise(x, y, 22, 2)
    v = y + 64*noise(x, y, 177, 3) + 19*noise(x, y, 57, 4) + 3*noise(x, y, 18, 5)
    pebble = noise(x, y, 16, 6)
    crag = noise(u, v, 47, 7)
    lobe = noise(u, v, 135, 8)
    field = noise(x, y, 323, 9)

    def ellipse(cx, cy, rx, ry, twist=0.):
        ca, sa = math.cos(twist), math.sin(twist)
        a, b = u - cx, v - cy
        return (1.-np.hypot((a*ca+b*sa)/rx, (b*ca-a*sa)/ry))*min(rx, ry)

    # A broad southern training valley, a low isthmus carrying the runway,
    # and an eastern shelf split off by a tidal sound.
    coast = np.maximum.reduce([
        ellipse(-850, -51, 614, 497, .15), ellipse(-819, 264, 425, 312, -.47),
        ellipse(-233, 58, 640, 357, .13), ellipse(189, 331, 743, 363, .12),
        ellipse(548, 153, 462, 336, .28), ellipse(923, 38, 330, 292, -.16),
        ellipse(1110, 264, 318, 244, -.38), ellipse(-716, -416, 225, 129),
        ellipse(610, 522, 191, 103, .42), ellipse(352, 531, 295, 133),
        ellipse(613, 967, 476, 204, -.11), ellipse(279, 950, 175, 114, -.75),
        ellipse(-410, 867, 392, 191, .55), ellipse(-980, 897, 158, 91, .9),
        ellipse(86, -808, 236, 144, .8), ellipse(-92, -959, 188, 97, .14),
        ellipse(-506, -836, 244, 139, -.2), ellipse(-1118, -853, 216, 110, .86),
        ellipse(673, -762, 327, 175, .58), ellipse(963, -660, 210, 108, -.45),
        ellipse(1288, -424, 179, 105, .64), ellipse(1304, 881, 203, 116, -.75),
        ellipse(-1244, 540, 135, 84, .3), ellipse(240, -325, 90, 52, -.4),
    ])
    # Winding inlets separating the airfield, observatory, and outer islets.
    cut = np.maximum.reduce([ellipse(-40, -522, 605, 296, .06),
                             ellipse(700, 717, 532, 77, -.055),
                             ellipse(1085, 597, 301, 94, .28),
                             ellipse(-754, 628, 330, 75, .62)])
    coast = np.minimum(coast, -cut)
    coast += 4*pebble + 8.5*crag
    coast = np.minimum(coast, np.minimum(1500.-np.abs(x), 1199.-np.abs(y))*.82)
    # Small granite skerries along the seaward perimeter.
    skerry = 94*(noise(u, v, 47, 48)-.65) + 7*pebble
    coast = np.maximum(coast, np.minimum(skerry, coast+75.))
    coast = np.minimum(coast, np.minimum(1510.-np.abs(x), 1207.-np.abs(y)))
    rockband = smooth(-.36, .68, field-.27*lobe)
    beach = np.maximum(0., coast)
    shelf = -np.minimum(39., np.maximum(0., -coast)*(.24 + .67*rockband))
    basic = np.minimum(1., beach/87.)*(27+9*field+6*lobe)
    cliffs = smooth(-8, 31, coast)*(11+21*rockband)*rockband
    inland = np.maximum(0., coast/390.)
    ground = shelf + basic + cliffs + 9*np.minimum(1., inland)
    # Ridge groups are sculpted independently of the island boundary. An
    # exposed face takes the full relief, while valley sides have a longer foot.
    ridges = np.zeros_like(x)
    for cx, cy, rx, ry, angle, h in [
            (995, -81, 296, 270, -.8, 239), (838, 12, 280, 153, .58, 142),
            (398, 954, 227, 141, -.25, 104), (819, 974, 216, 153, -.4, 178),
            (-393, 880, 394, 157, .44, 209), (-932, 914, 175, 119, .81, 101),
            (-1258, 249, 194, 201, -.3, 91), (-714, 436, 194, 133, .02, 79),
            (-388, 352, 111, 114, -.4, 44), (357, -141, 197, 110, .21, 39),
            (682, -788, 349, 177, .44, 194), (950, -650, 192, 112, -.4, 123),
            (-544, -820, 237, 150, -.28, 144), (-1161, -848, 178, 141, .88, 146),
            (1263, -470, 174, 103, .74, 166), (154, -851, 228, 132, .69, 82),
            (1340, 919, 168, 111, -.4, 196)]:
        relief = smooth(-.33, 1., ellipse(cx, cy, rx, ry, angle)/min(rx, ry)+.09*crag+.06*lobe)
        ridges = np.maximum(ridges, h*relief)
    fissures = np.abs(noise(u, v, 82, 10)+.37*noise(x, y, 36, 11))
    strata = np.sin(ground*.58 + ridges*.32 + x*.014 + y*.032)
    ground += smooth(-10., 35., coast)*ridges*(1-.17*fissures+.10*lobe+.046*crag+.022*strata)
    ground += smooth(-10, 12, coast)*(3.5*crag+2.3*lobe+.92*pebble)
    ground += smooth(0, 30, inland*110)*(4*noise(x, y, 53, 12)+2*noise(x, y, 23, 13))
    return ground


# Heights at the route knots. Shared intersections have the same grade.
GRADES = [
    [26, 30, 31, 28, 25, 24, 31, 34, 33, 27, 24, 22, 19, 18, 18],
    [30, 31, 32, 33, 32, 32, 29, 25, 23, 19, 18, 18, 21, 23, 24, 18],
    [30, 35, 43, 44, 42, 40, 38, 32, 27, 25, 24],
    [28, 32, 32, 42, 42, 45, 47, 39, 32],
    [27, 27, 25, 24, 24, 25, 26, 27, 30, 32, 33, 33],
    [25, 18, 13, 14, 20, 24],
    [33, 33, 32, 34],
    [33, 42, 55, 69, 82, 89, 92, 82, 70],
    [40, 38, 32, 31, 33],
    [18, 18, 18, 18, 18, 23, 30, 39, 48, 55, 63],
    [24, 19, 15, 13, 18, 22, 25],
    [33, 30, 29, 27, 25, 25, 24],
    [26, 24, 25, 28, 32],
]


def samples(points, heights):
    """Hermite interpolation on the control polygon with roughly 9 m segments."""
    p = np.column_stack((points, heights)).astype(np.float64)
    delta = np.diff(p, axis=0)
    length = np.hypot(delta[:, 0], delta[:, 1])
    if min(length) < 1:
        raise ValueError("Coincident control points")
    along = delta / length[:, None]
    tangent = np.vstack((along[0], (along[1:] + along[:-1])*.5, along[-1]))
    result = []
    for i, span in enumerate(length):
        count = int(np.ceil(span/9.))
        t = (np.arange(count)/count)[:, None]
        h = t*t*(3.-2.*t)
        result.append((1.-h)*p[i] + h*p[i+1] +
                      span*(t*(t-1)**2*tangent[i] + t*t*(t-1)*tangent[i+1]))
    return np.round(np.vstack([*result, p[-1]]), 4)


def grade_routes(z, x, y, paths):
    road = np.full_like(z, 120.)
    target = np.array(z)
    widths = np.zeros_like(z)
    # A local rectangular stencil avoids materializing a segment x pixel table.
    for width, line in paths:
        for a, b in zip(line[:-1], line[1:]):
            bounds = [slice(max(0, int(a[1]/CELL)+NY-9), int(a[1]/CELL)+NY+10),
                      slice(max(0, int(a[0]/CELL)+NX-9), int(a[0]/CELL)+NX+10)]
            sl = tuple(bounds)
            dx, dy, dz = b - a
            u, v = x[sl] - a[0], y[sl] - a[1]
            t = np.clip((u*dx+v*dy)/(dx*dx+dy*dy), 0., 1.)
            dist = np.hypot(u-t*dx, v-t*dy)
            closer = dist < road[sl]
            target[sl][closer] = a[2]+t[closer]*dz
            widths[sl][closer] = width
            road[sl][closer] = dist[closer]
    cut = 1.-smooth(7., 46., road-.5*widths)
    z = z*(1-cut) + target*cut
    return z, target, road, road < .5*widths+6.


def construct():
    x, y = axes()
    z = landscape(x, y)
    # Deep-water basins at the two working piers and under the steel bridge.
    for cx, cy, rx, ry, bed in [(-776, -635, 222, 96, -16), (1113, 526, 138, 93, -14),
                                (728, 712, 151, 105, -29)]:
        cut = smooth(-38, 13, (1.-np.hypot((x-cx)/rx, (y-cy)/ry))*min(rx, ry))
        z = np.minimum(z, z*(1.-cut)+bed*cut)
    paths = [(width, samples(p, g)) for (width, p), g in zip(ROUTES, GRADES, strict=True)]
    z, centre, road, reserved = grade_routes(z, x, y, paths)
    # Reefs around the beacon. Broken shelves are cut away on its windward
    # side, leaving a rough staircase of rock descending from the lantern.
    dx, dy = x-99., y+745.
    ledge = (np.hypot(dx-.38*dy, .73*dy) + 12.*noise(x, y, 33, 53)
             + 4.*noise(x, y, 14, 54))
    shelf = 45. - .62*ledge + 18.*noise(x, y, 42, 55) + 4.*np.cos(.25*ledge)
    z = np.maximum(z, shelf)

    def level(gap, h, blend, keep=5.):
        weight = 1.-smooth(3., blend, gap)
        z[:] += weight*(h-z)
        reserved[:] |= gap < keep

    for name, (cx, cy, rx, ry, h) in SITES.items():
        if name == "beacon":
            # A small level platform on the summit of a strike ridge. The
            # escarpment breaks into shelves and a projecting windward rib.
            radius = np.hypot(dx, dy)
            transverse = dy-.34*dx
            coast = noise(x, y, 19, 61)
            fold = .23*dx+.14*dy+2.7*coast
            worn = np.hypot(.82*dx, 1.26*transverse)
            ribs = 8.*np.cos(fold) + 9.*noise(x, y, 28, 62)
            shelves = 54.-.46*worn + ribs - 13.*smooth(37., 49., worn)
            shelves += 9.*np.cos(.21*transverse+1.1*coast)
            shelves -= 21.*smooth(62., 79., worn)
            ledges = np.maximum(z, np.minimum(48., shelves))
            blend = smooth(68., 97., radius)
            z[:] += (1.-blend)*(ledges-z)
            platform = 1.-smooth(24., 39.+18.*(.5+.5*coast), radius)
            z[:] += platform*(h-z)
            reserved[:] |= radius < 30.
            continue
        # Rounded shoulders at the exposed corners of the pad.
        a, b = np.abs(x-cx)-rx+7., np.abs(y-cy)-ry+7.
        gap = np.hypot(np.maximum(a, 0), np.maximum(b, 0))-7.
        blend = 28 if name in ("westpier", "northdock") else 56
        level(gap, h, blend, 12.)
    cx, cy, length, h, yaw = AIRPORT
    ca, sa = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    u, v = (x-cx)*ca+(y-cy)*sa, -(x-cx)*sa+(y-cy)*ca
    field = np.maximum(np.abs(u)-length*.5-44, np.abs(v-24.)-113.)
    apron = np.maximum(np.abs(u+2)-476., np.abs(v-183.)-120.)
    level(np.minimum(field, apron), h, 61., 17.)
    # Give the shooting boards a clear sight corridor. Avoid tall vegetation,
    # without making another smooth, rectangular patch on the island.
    reserved |= (x > -1040) & (x < -50) & (np.abs((y+190)-.09*(x+1000)) < 26.)
    # Small level clearings with feathered edges. No imported layout is read.
    for cx, cy in AA + [p for group in DISTRICTS for p in group] + BOARDS:
        i, j = round(cx/CELL)+NX, round(cy/CELL)+NY
        radius = np.hypot(x-cx, y-cy)
        h0 = max(5., z[j, i])
        level(radius-8., h0, 22., 8.)
    # Keep airport shoulders and building pads from introducing a sharp step
    # inside an adjacent road. Main lanes retain their designed grade.
    level_weight = (1.-smooth(13., 33., road))*smooth(-17., 6., np.minimum(field, apron))
    z[:] += level_weight*(centre-z)
    # Pair of trimmed approach channels. The playable section admits a
    # three-degree glide slope beyond either threshold, including road cuts.
    distance = np.maximum(0., np.abs(u)-length*.5)
    width = 36. + .065*distance
    approach = 1.-smooth(width+8., width+78., np.abs(v))
    approach *= smooth(0., 43., distance)
    lip = h + .046*distance - 2.2*smooth(40., 245., distance)*(1.+noise(x, y, 81, 60))
    z = np.minimum(z, z+(lip-z)*approach)
    reserved |= (distance > 0) & (np.abs(v) < width+1.)
    # Airside service lanes and the two waterfront landings share the graded
    # embankments of the traffic network, with room for the gatehouse.
    reserved |= ((u > -235.) & (u < -155.) & (v > 226.) & (v < 389.))
    # A narrow seaward lip smooths into the procedural offshore mountain chain.
    z = np.round(z, 4)
    road = np.round(np.minimum(road, 80.), 4)
    detail = np.stack([z, road, reserved.astype(np.float64)], axis=-1).astype("<f4")
    data = struct.pack("<4sIIf", b"ASG1", 2*NX+1, 2*NY+1, CELL) + detail.tobytes()
    rows = ["# Frost Bay / 01. Metres, X north, Y east, Z up. Headings in degrees.",
            "layout frost1", "extent 3000 2400"]

    def row(kind, values):
        rows.append(kind + " " + " ".join(map(str, values)))

    for name, point in STARTS.items():
        row(name, point)
    row("runway", AIRPORT)
    for name, site in SITES.items():
        row("site "+name, site)
    for p in SUPPLY:
        row("supply", (*p, 350))
    for p in AA:
        row("aa", p)
    for p in DISTRICTS:
        row("laser", [c for point in p for c in point])
    row("calibration", CALIBRATION)
    for p in BOARDS:
        row("board", p)
    for p in FLYBYS:
        row("flyby", p)
    for width, path in paths:
        row("road", [width, *(f"{k:.4f}" for p in path for k in p[:2])])
    return data, ("\n".join(rows)+"\n").encode("utf-8"), {
        "dimensions": [2*NX+1, 2*NY+1], "spacing_m": CELL, "seed": SEED,
        "routes": len(paths), "route_samples": sum(len(p) for _, p in paths),
        "land_fraction": round(float(np.mean(z > 0)), 6),
        "elevation_m": [float(z.min()), float(z.max())],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="Fresh output directory")
    args = parser.parse_args()
    grid, layout, metadata = construct()
    files = {"coast.grid": grid, "range.txt": layout}
    args.out.mkdir(parents=True, exist_ok=True)
    for name in [*files, "frost.json"]:
        if (args.out/name).exists():
            parser.error(f"Choose a fresh output directory. Existing file: {args.out/name}")
    metadata["sha256"] = {name: hashlib.sha256(payload).hexdigest() for name, payload in files.items()}
    metadata["generator_sha256"] = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    metadata["numpy"] = np.__version__
    for name, payload in files.items():
        (args.out/name).write_bytes(payload)
    (args.out/"frost.json").write_text(json.dumps(metadata, indent=2)+"\n", encoding="utf-8")
    print(json.dumps(metadata))


if __name__ == "__main__":
    main()
