"""CSV-35 rear clamshell. Python standard library, no writes by default.

python3 -B Tools/Calibration/transport_hatch.py
python3 -B Tools/Calibration/transport_hatch.py --source path/to/026/Viewer_transport.asmesh
Append --baker path/to/BakeVisibility for a byte-for-byte single-model AO rebake.
Use --export path/to/new/Viewer_transport.asmesh with --source to save a copy.
"""
import argparse
from collections import defaultdict
from hashlib import sha256
from math import sqrt
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

FLIGHT = Path(__file__).resolve().parents[2] / 'Content/Flight'
NAME = 'Viewer_transport'
SOURCE = '69defad488750f5e6a7ad26e48fc325b44980f95dd1caa1472d7ddbbcdf90ded'
CLOSED = 'c424dbda030d05146bad4bf2baab338690aade8670dd937d78c810c0ee8dfd13'
LIGHTING = 'ea175767f5760767430021bf16306b87bdfe8fa66e0e772191dc717aab5474fa'
HEADER = struct.Struct('<32s32sII8f')
VTX = struct.Struct('<8f')
TRI = struct.Struct('<III')
# The two exterior panels keep their separate UV islands, even at the six
# common positions of the tongue and socket.
RAMP = range(7241, 7265)
LID = range(6902, 6912)
# Fixed binary64 cosine/sine pairs keep regenerated normals reproducible
# even on hosts where the C runtime rounds trigonometric functions differently.
ROTATION = {25: (.9063077870366499, .42261826174069944),
            50: (.6427876096865394, .766044443118978)}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def decode(data):
    signature, count = struct.unpack_from('<4sI', data)
    require((signature, count) == (b'ASM1', 8), 'Unexpected transport mesh')
    at = 8
    parts = {}
    for _ in range(count):
        key, texture, nv, ni, *joint = HEADER.unpack_from(data, at)
        at += HEADER.size
        start = at
        vertices = list(VTX.iter_unpack(data[at:at + 32*nv]))
        at += 32*nv
        triangles = list(TRI.iter_unpack(data[at:at + 4*ni]))
        at += 4*ni
        parts[key.rstrip(b'\0').decode()] = (start, vertices, triangles, joint)
    require(at == len(data), 'Trailing geometry')
    return parts


def islands(vertices, triangles):
    """Connected components after matching coincident UV and normal splits."""
    tags = {}
    parent = [tags.setdefault(v[:3], i) for i, v in enumerate(vertices)]

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    for a, b, c in triangles:
        parent[root(c)] = parent[root(b)] = root(a)
    groups = defaultdict(list)
    for i in range(len(vertices)):
        groups[root(i)].append(i)
    return sorted(groups.values(), key=len, reverse=True)


def move(a, b, t):
    return tuple(x + t*y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def unit(v):
    size = sqrt(dot(v, v))
    return tuple(x/size for x in v)


def panel(v, upper, rim=False):
    # X forward, Y right, Z up. The hinge angles come from the jamb profile,
    # mating tip and source rest normals. Both joints are fixed in the ASM1.
    x, y, z = v[:3]
    angle, hx, hz, dx, dz = ((25, -9.4364, .4695, .001, .003) if upper
                             else (50, -3.7248, -2.2672, .004, .007))
    c, s = ROTATION[angle]
    px = hx + (x-hx)*c + (z-hz)*s + dx
    pz = hz - (x-hx)*s + (z-hz)*c + dz
    if not rim:
        return px, y, pz
    # Fit both materials to the same plate perimeter. Keep a narrow lip
    # seated inside the jamb, including the two actuator recesses.
    sign = 1 if y >= 0 else -1
    if abs(x - (-6.8601 if upper else -7.1094)) < .0005:
        return -7.154, sign*.5184, -.727
    if abs(x+6.3403) < .0005 or abs(x+6.6329) < .0005 or abs(x+6.6350) < .0005:
        return -6.687, sign*(.6664 if abs(y) < .7 else 1.343), -.956
    if abs(y) > (1.30 if upper else 1.334):
        y = sign*(1.490 if abs(y) > 1.46 else 1.343)
    if -4.43 < x < -4.02:
        pz += .009
    if -5.3 < x < -5.17:
        px += .009
    if abs(x+3.7248) < .0005:
        px, pz = -3.715, -2.255
    if abs(x+9.4364) < .0005:
        px, pz = -9.441, .475
    return px, y, pz


def shaft_length(v):
    # Keep the original scaled calculation across Python versions, whose
    # math.hypot implementations differ by an ulp on the same pair of pins.
    scale = max(map(abs, v))
    x, z = v[0]/scale, v[1]/scale
    return scale*sqrt(x*x + z*z)


def actuator(v, section):
    # Pivot, barrel, telescoping rod, eye. Preserve the two pin centres,
    # the rod radius and the rigid ends. Compress only along the shaft.
    anchor = (-5.2595, -.387)
    pin = (-5.6027, -2.7367)
    x, _, z = panel((pin[0], 0, pin[1]), False)
    old = sub(pin, anchor)
    new = sub((x, z), anchor)
    length, reach = shaft_length(old), shaft_length(new)
    e, f = unit(old), unit(new)
    n, m = (-e[1], e[0]), (-f[1], f[0])
    p = sub((v[0], v[2]), anchor)
    t, u = dot(p, e), dot(p, n)
    if section == 'barrel':
        t = .25 + (t-.25)*(reach-.48)/.77
    elif section == 'rod':
        t = reach-.23 + (t-1.02)*.075/(length-1.02-.155)
    elif section == 'eye':
        t += reach-length
    px, pz = move(move(anchor, f, t), m, u)
    return px, v[1], pz


def rebuild(data):
    require(sha256(data).hexdigest() == SOURCE, 'Use the supplied 0.2.6 transport mesh')
    raw = bytearray(data)
    # The IDs below are only valid for the pinned source mesh. They are
    # ranked by welded component size, then first original vertex index.
    jobs = {
        'upper': (6,), 'upper_edge': (233,), 'lower_edge': (58,),
        'ramp': (124, 125, 205, 218, 219, 220, 221, 222, 232, 235, 236, 237,
                 238, 249, 287, 296, 297, 303, 304, 305, 314, 315, 381, 408,
                 409, 512, 513),
        'pivot': (17, 18, 320, 352),
        'barrel': (63, 64, 116, 122, 128, 142, 143, 144, 351, 374),
        'rod': (283, 284), 'eye': (298, 302, 382, 383)
    }
    for key, (start, verts, faces, joint) in decode(data).items():
        if key not in ('body_0', 'body_1'):
            continue
        groups = islands(verts, faces)
        if key == 'body_0':
            require(groups[64] == list(RAMP) and groups[95] == list(LID), 'Exterior plates')
            task = {'lower_edge': (64,), 'upper_edge': (95,)}
        else:
            task = jobs
        changed = set()
        smooth = set()
        for label, ids in task.items():
            for group in ids:
                for i in groups[group]:
                    v = verts[i]
                    if label in ('pivot', 'barrel', 'rod', 'eye'):
                        pos = actuator(v, label)
                    else:
                        pos = panel(v, label.startswith('upper'), label.endswith('_edge'))
                    if key == 'body_1' and group in (287, 303, 304, 305):
                        # The four inner tie rings carry the deployed normals.
                        c, s = ROTATION[50]
                        v = v[:3] + (c*v[3]+s*v[5], v[4], c*v[5]-s*v[3]) + v[6:]
                    verts[i] = pos + v[3:]
                    changed.add(i)
                    # Most source normals are already authored at rest.
                    # Refit the two exterior skins and the retracted hardware.
                    if key == 'body_0' or label in ('rod', 'barrel', 'eye', 'pivot'):
                        smooth.add(i)
        require(len(changed) == (34 if key == 'body_0' else 3093), 'Hatch selection changed')
        accum = defaultdict(lambda: (0., 0., 0.))
        for face in faces:
            if face[0] in smooth:
                a, b, c = [verts[i][:3] for i in face]
                normal = cross(sub(b, a), sub(c, a))
                for i in face:
                    accum[i] = move(accum[i], normal, 1.)
        for i in changed:
            v = verts[i]
            n = unit(accum[i]) if i in smooth and dot(accum[i], accum[i]) > 1.e-22 else v[3:6]
            struct.pack_into('<6f', raw, start+32*i, *v[:3], *n)
    return bytes(raw)


def segments(triangle):
    return zip(triangle, triangle[1:]+triangle[:1])


def intersections(edges, face):
    a, b, c = face
    normal = cross(sub(b, a), sub(c, a))
    for p, q in segments(edges):
        delta = sub(q, p)
        scale = dot(delta, normal)
        if abs(scale) < 1.e-12:
            continue
        t = dot(sub(a, p), normal)/scale
        if -1.e-9 <= t <= 1.+1.e-9:
            point = move(p, delta, t)
            if all(dot(cross(sub(v, u), sub(point, u)), normal) >= -1.e-10*dot(normal, normal)
                   for u, v in segments(face)):
                yield tuple(round(x, 6) for x in point)


def check_seal(vertices, faces):
    # Trace the actual 3D plate-to-airframe intersection. A projection alone
    # can conceal an oblique slit. Merge numerical noise at micrometre scale.
    def positions(indices):
        return {vertices[i][:3] for i in indices}

    shared = positions(RAMP) & positions(LID)
    require(len(shared) == 6, 'Separated tongue and socket')
    plates = set(RAMP) | set(LID)
    hull = set(islands(vertices, faces)[0])
    require(not hull & plates, 'Unexpected plate indexing')

    def triangles(selection):
        for t in faces:
            if t[0] in selection:
                yield tuple(vertices[i][:3] for i in t)

    def bounds(triangle):
        return [(min(coord), max(coord)) for coord in zip(*triangle)]

    edges = defaultdict(set)
    skin = [(tri, bounds(tri)) for tri in triangles(hull)]
    for a in triangles(plates):
        box = bounds(a)
        for b, other in skin:
            if any(l > high or low > h for (l, h), (low, high) in zip(box, other)):
                continue
            hits = set(intersections(a, b)) | set(intersections(b, a))
            if len(hits) == 2:
                p, q = hits
                edges[p].add(q)
                edges[q].add(p)
            else:
                require(len(hits) < 2, 'Ambiguous flange contact')
    require(len(edges) == 100 and all(len(row) == 2 for row in edges.values()),
            'Incomplete hatch contact')
    seen, stack = set(), [next(iter(edges))]
    while stack:
        point = stack.pop()
        if point not in seen:
            seen.add(point)
            stack.extend(edges[point]-seen)
    x, y, z = zip(*seen)
    require(len(seen) == len(edges) and min(x) < -9.43 and max(x) > -3.73
            and min(y) < -1.48 and max(y) > 1.48, 'Disconnected contact')
    return len(seen)


def check(mesh, ao):
    parts = decode(mesh)
    require({k for k, (_, _, _, joint) in parts.items() if any(joint[-2:])}
            == {'pod_L', 'pod_R', 'blade_L', 'blade_R'}, 'Unexpected active joint')
    require(ao[:8] == struct.pack('<4sI', b'AOV1', len(parts)), 'AO header')
    ptr = 8
    for key, (_, verts, faces, _) in parts.items():
        require(ao[ptr:ptr+40] == struct.pack('<32sII', key.encode(), len(verts), 3*len(faces)),
                'AO part mismatch in '+key)
        ptr += 40+2*len(verts)
        for face in faces:
            a, b, c = [verts[i] for i in face]
            normal = cross(sub(b[:3], a[:3]), sub(c[:3], a[:3]))
            mean = move(move(a[3:6], b[3:6], 1.), c[3:6], 1.)
            require(dot(normal, mean) > 0., 'Zero or inverted face in '+key)
    require(ptr == len(ao), 'AO length')
    contact = check_seal(*parts['body_0'][1:3])
    require(sha256(mesh).hexdigest() == CLOSED, 'Unexpected transport geometry')
    require(sha256(ao).hexdigest() == LIGHTING, 'Unexpected transport lighting')
    print('PASS CSV-35 closed. 6 shared tip positions, one', contact,
          'segment contact loop, 52825 vertices, 50708 triangles, static body and matched AO.')


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--source', type=Path)
    cli.add_argument('--export', type=Path)
    cli.add_argument('--baker', type=Path)
    args = cli.parse_args()
    if args.export and not args.source:
        cli.error('--export needs the original --source mesh')
    mesh = (FLIGHT/'Models'/(NAME+'.asmesh')).read_bytes()
    ao = (FLIGHT/'Lighting'/(NAME+'.dat')).read_bytes()
    check(mesh, ao)
    if args.source:
        cooked = rebuild(args.source.read_bytes())
        require(cooked == mesh, 'Rebuild differs from the shipped mesh')
        print('PASS source reconstruction matches all mesh bytes')
        if args.export:
            with args.export.open('xb') as out:
                out.write(cooked)
    if args.baker:
        with TemporaryDirectory() as temp:
            root = Path(temp)
            (root/'Models').mkdir()
            (root/'Models'/(NAME+'.asmesh')).write_bytes(mesh)
            subprocess.run([str(args.baker.resolve()), str(root)], check=True)
            require((root/'Lighting'/(NAME+'.dat')).read_bytes() == ao, 'AO rebake mismatch')
            print('PASS isolated visibility bake matches all AO bytes')


if __name__ == '__main__':
    main()
