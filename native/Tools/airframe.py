"""Build only the two F-45A views and their animation samples from ASUE.

Project-local Python 3.12, NumPy and SciPy are sufficient. This reads only the
specified loose handoff files and never opens a game installation. The animation
reader is deliberately restricted to this handoff's transform layouts.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import io
import json
import struct
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy.spatial import cKDTree
from scipy.spatial.transform import Rotation

ROOT = Path(__file__).resolve().parents[1]
VIEWER = "Viewer/Loose/models/F35N/"
COOKED = "Data/Cooked/Content/Models/Vehicles/F35N/"
APPEAR = COOKED + "Appearance_Base/"
ANIM = COOKED + "Ani/F35N_Ani/3P/"
ORIGIN = np.array([0., 0., 1.98])
EYE = np.array([-.035, 0., .69])
TEXTURES = ("F35N_0", "Glass", "F35N_2", "Panel")
PART = struct.Struct("<32s32sII3f3f2f")
FRAMES = 61


def require(condition, description):
    if not condition:
        raise ValueError(description)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def unit(v):
    lengths = np.linalg.norm(v, axis=-1, keepdims=True)
    require(np.all(lengths > 1.e-8), "zero normal or axis")
    return v / lengths


class Sources:
    def __init__(self, folder):
        self.base = folder.resolve()
        manifest = (self.base / "SHA256SUMS.txt").read_text(encoding="utf-8-sig")
        self.expected = {p: h for h, p in (line.split("  ", 1) for line in manifest.splitlines())}
        self.used = {}

    def read(self, path):
        f = (self.base / path).resolve()
        require(f.is_relative_to(self.base), f"outside ASUE: {path}")
        data = f.read_bytes()
        digest = sha(data)
        require(digest == self.expected.get(path), f"handoff hash mismatch: {path}")
        self.used[path] = digest
        return data


@dataclass
class Mesh:
    verts: np.ndarray  # x, y, z, nx, ny, nz, u, v
    faces: np.ndarray
    texture: str
    joints: np.ndarray | None = None
    weights: np.ndarray | None = None

    def subset(self, selected):
        indices, remap = np.unique(self.faces[selected], return_inverse=True)
        return Mesh(self.verts[indices].copy(), remap.reshape(-1, 3), self.texture,
                    None if self.joints is None else self.joints[indices],
                    None if self.weights is None else self.weights[indices])


class Glb:
    """Read the particular glTF buffers in Viewer/Loose and Ready, including strides."""

    def __init__(self, src, name, *, legacy=False, frame=None):
        path = ("Ready/Models/" if legacy else VIEWER) + name + ".glb"
        data = src.read(path)
        magic, version, size, header_len, chunk = struct.unpack_from("<4sIII4s", data)
        require((magic, version, size, chunk) == (b"glTF", 2, len(data), b"JSON"), path)
        self.doc = json.loads(data[20:20+header_len])
        n, kind = struct.unpack_from("<I4s", data, 20+header_len)
        self.blob = data[28+header_len:]
        require(kind == b"BIN\0" and n == len(self.blob), path)
        self.parts = []
        for node in self.doc["nodes"]:
            if "mesh" not in node:
                continue
            require(not ({"rotation", "matrix", "scale"} & node.keys()), path + " unexpected transform")
            components = self.doc["meshes"][node["mesh"]]["primitives"]
            for prim in components:
                attr = prim["attributes"]
                xyz = self.access(attr["POSITION"]).astype(float) + node.get("translation", (0, 0, 0))
                normal = self.access(attr["NORMAL"]).astype(float)
                if frame == "round":
                    require("COLOR_0" in attr, "round palette")
                    uv = np.zeros((len(xyz), 2))
                else:
                    uv = self.access(attr["TEXCOORD_0"])
                faces = self.access(prim["indices"]).reshape((-1, 3))
                require(faces.max() < len(xyz), path + " index")
                if frame == "round":
                    # Round nose is +Y. Keep the nose at the origin, tail on -X.
                    xyz, normal = xyz[:, [1, 0, 2]], normal[:, [1, 0, 2]]
                elif legacy and frame != "viewer":
                    # Three local X right, Y up, -Z forward.
                    xyz = xyz[:, [2, 0, 1]] * [-1, 1, 1]
                    normal = normal[:, [2, 0, 1]] * [-1, 1, 1]
                else:
                    # Viewer X forward, Y up, Z right. Both remaps reflect once.
                    xyz, normal = xyz[:, [0, 2, 1]], normal[:, [0, 2, 1]]
                faces = faces[:, [0, 2, 1]]
                joints = self.access(attr["JOINTS_0"]) if "JOINTS_0" in attr else None
                weights = self.access(attr["WEIGHTS_0"]) if "WEIGHTS_0" in attr else None
                if joints is not None:
                    require(np.allclose(weights.sum(axis=1), 1., atol=1e-6), path + " weights")
                    weights = weights.astype(float)
                    weights /= weights.sum(axis=1, keepdims=True)
                slot = int(prim["material"])
                self.parts.append(Mesh(np.column_stack([xyz, unit(normal), uv]), faces,
                                       TEXTURES[slot] if slot < 4 else "", joints, weights))

    def access(self, number):
        entry = self.doc["accessors"][number]
        view = self.doc["bufferViews"][entry["bufferView"]]
        dtype = np.dtype({5126: "<f4", 5125: "<u4", 5123: "<u2", 5121: "u1"}[entry["componentType"]])
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[entry["type"]]
        strides = (view.get("byteStride", width * dtype.itemsize), dtype.itemsize)
        offset = view.get("byteOffset", 0) + entry.get("byteOffset", 0)
        return np.ndarray((entry["count"], width), dtype, self.blob, offset, strides).copy()

    def inverse_bind(self):
        skin = self.doc["skins"][0]
        matrices = self.access(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        return matrices[:, [0, 2, 1, 3], :][:, :, [0, 2, 1, 3]].astype(float)


def rotation(xyz):
    w2 = 1. - np.sum(xyz * xyz, axis=-1)
    require(np.min(w2) > -1.e-4, "invalid compressed rotation")
    return Rotation.from_quat(np.column_stack((xyz, np.sqrt(np.maximum(0., w2)))))


def animation(src, name):
    """Read the specific ACL-tagged x/y/z + translation streams in this snapshot.

    Pose clips have constant subtracks. Ground_To_Air and Air_To_AirVertical
    have 61 frames split into three contiguous segments. Verify both the
    per-frame bit counts and each following byte boundary, including padding.
    """
    data = src.read(ANIM + name + ".uexp")
    start = data.index(bytes.fromhex("11ac11ac")) - 8
    size, _, tag, version, codec, track_type, count, frames, hz, misc = struct.unpack_from(
        "<IIIHBBIIfI", data, start)
    require((tag, version, codec, track_type) == (0xac11ac11, 7, 0, 12)
            and count in range(1, 61) and frames in (2, 31, 61)
            and abs(hz - 30) < .001 and misc in (60, 62), name + " format")
    table = struct.unpack_from(f"<{count+4}I", data, start-4*(count+4))
    require(table[0] == count and table[-3:] == (0, size, 0), name + " tracks")
    tracks = np.array(table[1:-3])
    require(tracks.max() < 60 and len(set(tracks)) == count, name + " track map")
    buf = memoryview(data)[start+32:start+size]
    ns, nrate, nr, nt, nscale, cr, ct, cscale, _, descriptors, masks, constants, ranges = (
        struct.unpack_from("<13I", buf))
    require(ns in (1, 3) and nscale == cscale == 0, name + " channels")
    # Two bits per channel, most significant lane first in each LE word.
    words = (count+15)//16
    flags = np.frombuffer(buf, "<u4", 2*words, masks).reshape(2, -1)
    classes = np.array([[(int(row[i//16]) >> (2 * (15-i%16))) & 3
                         for i in range(count)] for row in flags])
    require(np.all(classes < 3), name + " type mask")
    out = np.zeros((frames, 60, 6))
    pos = constants
    # Compressed xyz rotation lanes are grouped by four, translations by vector.
    rot_ids, loc_ids = [tracks[row == 1] for row in classes]
    require((len(rot_ids), len(loc_ids)) == (cr, ct), name + " constant count")
    for first in range(0, cr, 4):
        group = rot_ids[first:first+4]
        out[:, group, :3] = np.frombuffer(buf, "<f4", 3*len(group), pos).reshape(3, -1).T
        pos += 12*len(group)
    out[:, loc_ids, 3:] = np.frombuffer(buf, "<f4", 3*ct, pos).reshape(-1, 3)
    pos += 12*ct
    require(pos == ranges, name + " constant end")
    if not nrate:
        require(nr == nt == 0 and pos+15 == len(buf), name + " constant pose")
        return out
    rot_ids, loc_ids = [tracks[row == 2] for row in classes]
    require((len(rot_ids), len(loc_ids)) == (nr, nt), name + " animated count")
    limits = []
    for first in range(0, nr, 4):
        n = min(4, nr-first)
        limits.extend(np.frombuffer(buf, "<f4", n*6, pos).reshape(2, 3, n).transpose(2, 0, 1))
        pos += n*24
    limits.extend(np.frombuffer(buf, "<f4", nt*6, pos).reshape(nt, 2, 3))
    pos += nt*24
    limits = np.array(limits)
    segments = [0] if ns == 1 else list(struct.unpack_from("<3I", buf, 52))
    segments.append(frames)
    require(segments in ([0, 31], [0, 21, 41, 61]), name + " segments")
    for i in range(ns):
        frame_bits, rot_bits, trans_bits, off = struct.unpack_from("<4I", buf, descriptors+i*16)
        require(pos == off and nrate == nr + (-nr)%4 + nt, name + " segment offset")
        bits = list(buf[pos:pos+nr]) + list(buf[pos+nrate-nt:pos+nrate])
        require(sum(bits[:nr])*3 == rot_bits and sum(bits[nr:])*3 == trans_bits
                and rot_bits+trans_bits == frame_bits and max(bits) <= 18, name + " frame width")
        pos = (pos+nrate+1) & ~1
        if ns > 1:
            rlanes = np.frombuffer(buf, "u1", 6*(nrate-nt), pos).reshape(-1, 2, 3, 4)
            tlanes = np.frombuffer(buf, "u1", 6*nt, pos+6*(nrate-nt)).reshape(-1, 6)
            local = np.vstack((rlanes.transpose(0, 3, 1, 2).reshape(-1, 6)[:nr], tlanes)).astype(int)
            pos += 6*nrate
        pos = (pos+3) & ~3
        a, z = segments[i:i+2]
        width = (z-a)*frame_bits
        values = np.unpackbits(np.frombuffer(buf, "u1", (width+7)//8, pos))[:width].reshape(z-a, frame_bits)
        pos += (width+7)//8
        rows = np.empty((z-a, len(bits), 3))
        cursor = 0
        for j, nb in enumerate(bits):
            if not nb:
                require(ns > 1, "constant segment")
                rows[:, j] = (local[j, ::2]*256 + local[j, 1::2])/65535.
                continue
            q = values[:, cursor:cursor+3*nb].reshape(z-a, 3, nb) @ (1 << np.arange(nb-1, -1, -1))
            scaled = q/((1 << nb)-1)
            if ns > 1:
                scaled = (local[j, :3] + scaled*local[j, 3:])/255.
            rows[:, j] = scaled
            cursor += nb*3
        sample = limits[:, 0] + rows*limits[:, 1]
        out[a:z, rot_ids, :3] = sample[:, :nr]
        out[a:z, loc_ids, 3:] = sample[:, nr:]
    require(pos + 15 == len(buf) and np.isfinite(out).all(), name + " clip length")
    return out


class Rig:
    """Validate the name table, parents, bind transforms, CSV and skinned GLB together."""

    def __init__(self, src, base):
        header = src.read(APPEAR + "F35N_Base_Skeleton.uasset")
        data = src.read(APPEAR + "F35N_Base_Skeleton.uexp")
        n, offset = struct.unpack_from("<2I", header, header.index(b"None\0")+9)
        names = []
        for _ in range(n):
            length, = struct.unpack_from("<I", header, offset)
            names.append(header[offset+4:offset+3+length].decode("ascii"))
            offset += length+8
        head = data.index(struct.pack("<IIIi", 60, names.index("Root"), 0, -1))+4
        rows = np.frombuffer(data, "<i4", 60*3, head).reshape(60, 3)
        self.names = [names[i] for i in rows[:, 0]]
        self.parent = rows[:, 2]
        require(np.all(self.parent < np.arange(60)) and self.parent.min() == -1, "parent order")
        require(struct.unpack_from("<I", data, head+rows.nbytes) == (60,), "bind count")
        records = np.frombuffer(data, "<f4", 60*10, head+rows.nbytes+4).reshape(60, 10)
        require(np.allclose(records[:, 7:], 1, atol=.0001), "non-rigid bind")
        self.position = records[:, 4:7].astype(float) * .01
        self.rotation = Rotation.from_quat(records[:, :4])
        self.bind = self.pose(np.zeros((60, 6)))
        self.inv = np.linalg.inv(self.bind)
        self.ibm_error = float(np.max(np.abs(base.inverse_bind()-self.inv)))
        require(self.ibm_error < .00001, "inverse bind mismatch")
        table = csv.DictReader(io.StringIO(src.read("Index/F35N_Joints.csv").decode("utf-8-sig")))
        skin = base.doc["skins"][0]["joints"]
        labels = [base.doc["nodes"][i]["name"] for i in skin]
        require(labels == self.names, "skin joint map")
        self.num = {}
        for row in table:
            if row["file"] != "F35N_Base.glb":
                continue
            idx = int(row["skin_joint"])
            require(self.names[idx] == row["name"] and skin[idx] == int(row["node"]), "joint index")
            count = sum(np.any((part.joints == idx) & (part.weights > 0), axis=1).sum()
                        for part in base.parts)
            self.num[idx] = int(count)
            require(count == int(row["weighted_vertices"]), "joint weight count")
        require(len(self.num) == 60, "incomplete joint table")

    def pose(self, delta):
        res = np.repeat(np.eye(4)[None, ...], 60, axis=0)
        res[:, :3, :3] = (rotation(delta[:, :3]) * self.rotation).as_matrix()
        res[:, :3, 3] = self.position + delta[:, 3:]*.01
        for i, p in enumerate(self.parent):
            if p >= 0:
                res[i] = res[p] @ res[i]
        return res

    def changes(self, sequence):
        transforms = np.stack([self.pose(d) @ self.inv for d in sequence])
        # Output vertices already have ORIGIN subtracted. Adjust translation once.
        transforms[:, :, :3, 3] += transforms[:, :, :3, :3] @ ORIGIN - ORIGIN
        return transforms


# Joint ids below are indices into skin.joints, not glTF node numbers or the
# source buffer's section-local bone indices.
VTOL = {
    13: "vtol_aux_R", 14: "vtol_aux_L", 36: "vtol_dorsal",
    45: "vtol_lift_R", 46: "vtol_lift_L", 47: "vtol_outboard_R", 48: "vtol_outboard_L",
    49: "vtol_lower_R", 50: "vtol_lower_L", 51: "vtol_duct_A", 52: "vtol_duct_B",
    53: "vtol_duct_C",
}
CONTROLS = {9: "pitch_L", 10: "pitch_R", 11: "yaw_R", 12: "yaw_L", 22: "roll_L", 23: "roll_R"}


def transform(verts, matrices):
    """Apply per-vertex weighted affine transforms with kinematically rigid joints."""
    xyz = verts[:, :3, None]
    normals = verts[:, 3:6, None]
    return np.column_stack([(matrices[:, :3, :3] @ xyz)[:, :, 0] + matrices[:, :3, 3],
                            unit((matrices[:, :3, :3] @ normals)[:, :, 0])])


def deform(mesh, joint_matrices):
    blended = (joint_matrices[mesh.joints] * mesh.weights[:, :, None, None]).sum(axis=1)
    return transform(mesh.verts, blended)


def controls(src, rig):
    """Negative stop, neutral, positive stop. Intermediate deflections are a practice blend."""
    poses = {}
    for pair, negative, positive in [((9, 10), "Down", "Up"), ((11, 12), "Left", "Right"),
                                    ((22, 23), "LeftRotate", "RightRotate")]:
        a, b = (animation(src, f"F35N_Air_{label}_Pose")[0] for label in (negative, positive))
        for stop in (a, b):
            affected = np.flatnonzero(np.any(stop != 0., axis=1))
            require(tuple(affected) == pair, "surface pair")
        inputs = np.linspace(-1, 1, FRAMES)
        sequence = np.zeros((FRAMES, 60, 6))
        for sign, stop in ((-1, a), (1, b)):
            scale = np.maximum(sign*inputs, 0.)[:, None, None]
            angles = rotation(stop[:, :3]).as_rotvec()
            vals = Rotation.from_rotvec((scale*angles).reshape(-1, 3)).as_quat().reshape(FRAMES, 60, 4)
            sequence[:, :, :3] += vals[:, :, :3]
            sequence[:, :, 3:] += scale*stop[:, 3:]
        mats = rig.changes(sequence)
        for joint in pair:
            poses[CONTROLS[joint]] = mats[:, joint]
    return poses


def centre_axis(mats, pivot, signed):
    """Single-axis approximation for simple ASM1 inspectors. ASP1 retains the full path."""
    matrix = mats[-1]
    vec = Rotation.from_matrix(matrix[:3, :3]).as_rotvec()
    angle = np.linalg.norm(vec)
    axis = vec/angle
    # Fit the perpendicular part of the terminal translation to a virtual hinge.
    rows = np.vstack((np.eye(3) - matrix[:3, :3], axis))
    rhs = np.append(matrix[:3, 3], np.dot(axis, pivot))
    origin, *_ = np.linalg.lstsq(rows, rhs, rcond=None)
    return (*origin, *axis, -angle if signed else 0., angle)


def compare_ready(src, body, cabin, base, nozzle):
    old_body = Glb(src, "F35N_Body", legacy=True)
    old_cabin = Glb(src, "F35N_Cabin", legacy=True)
    old_ext = Glb(src, "F35N_Exterior", legacy=True)
    report = {}
    # Cross-check the original Body positions and counts using the supplied
    # Project/tools/import-f35.mjs layout. Never stage cooked data.
    meta = src.read(APPEAR + "F35N_Body.uexp")
    raw = src.read(APPEAR + "F35N_Body.ubulk")
    src.read(APPEAR + "F35N_Body.uasset")
    require(struct.unpack_from("<4I", raw, 2) == (12, 7842, 12, 7842)
            and struct.unpack_from("<3I", meta, 30085) == (1, 26292, 320), "Body format")
    raw_xyz = np.frombuffer(raw, "<f4", 7842*3, 18).reshape(-1, 3)*np.float32(.01)
    body_xyz = np.vstack([m.verts[:, :3] for m in body.parts])
    report["body_source_max_m"] = float(np.linalg.norm(body_xyz-raw_xyz, axis=1).max())
    require(report["body_source_max_m"] < 1e-6, "raw Body position mismatch")
    for label, new, old in (("body", body, old_body), ("cabin", cabin, old_cabin)):
        worst = 0.
        for mesh, legacy in zip(new.parts, old.parts):
            require(np.array_equal(mesh.faces, legacy.faces)
                    and np.array_equal(mesh.verts[:, 6:], legacy.verts[:, 6:]), label + " UV or triangle order")
            worst = max(worst, float(np.linalg.norm(mesh.verts[:, :3]-legacy.verts[:, :3], axis=1).max()))
        report[label+"_ready_max_m"] = worst
        require(worst < .00043, label + " Ready difference")
    mesh = base.parts[0]
    old_shell = old_ext.parts[2].verts.copy()
    old_shell[:, :3] += ORIGIN
    distance, index = cKDTree(mesh.verts[:, [0, 1, 2, 6, 7]]).query(old_shell[:, [0, 1, 2, 6, 7]])
    require(distance.max() < .00043, "legacy shell correspondence")
    report["old_shell_joints"] = np.unique(mesh.joints[index, 0]).tolist()
    report["old_shell_vertices"] = int(len(old_shell))
    report["old_exterior_triangles"] = int(sum(len(m.faces) for m in old_ext.parts))
    report["old_exterior_source_max_m"] = float(distance.max())
    # Glass uses a different vertex order in 1P, but the same geometry.
    outside = base.parts[1].verts[:, :3]
    inside = cabin.parts[1].verts[:, :3]
    diff = outside.mean(0) - inside.mean(0)
    gap = cKDTree(outside).query(inside+diff)[0].max()
    require(len(outside) == len(inside) == 422 and gap < 2e-6, "canopy mismatch")
    report["glass_fit_max_m"] = float(gap)
    report["cockpit_eye_m"] = (diff+EYE-ORIGIN).tolist()
    report["cockpit_glass_vertices"] = len(inside)
    report["nozzle_petals_median_degrees"] = {}
    ref = Rotation.from_matrix(nozzle.inverse_bind()[:, :3, :3])
    for i in (1, 2, 3):
        name = f"Nozzle_Pose_{i:02}"
        poses = animation(src, name)[0, :19]
        angles = (rotation(poses[:, :3])*ref).magnitude()
        report["nozzle_petals_median_degrees"][name] = float(np.rad2deg(np.median(angles[1:])))
    report["ground_canopy_degrees"] = float(np.rad2deg(rotation(
        animation(src, "F35N_Ground_Idle_Open")[-1, 6:7, :3]).magnitude()[0]))
    opening = animation(src, "F35N_1P_Open_01")
    doors = rotation(opening[[0, -1], 2, :3])
    report["cabin_canopy_degrees"] = float(np.rad2deg((doors[0].inv()*doors[1]).magnitude()))
    return report, old_ext


def build(src):
    body = Glb(src, "F35N_Body")
    base = Glb(src, "F35N_Base")
    cabin = Glb(src, "F35N_1P_Base")
    nozzle = Glb(src, "Nozzle_3P_PC")
    report, old = compare_ready(src, body, cabin, base, nozzle)
    rig = Rig(src, base)
    idle = animation(src, "F35N_Air_Idle_Pose")
    ground = animation(src, "F35N_Ground_To_Air")
    vtol = animation(src, "F35N_Air_To_AirVertical")
    require(not np.any(idle) and len(ground) == len(vtol) == FRAMES, "frame count or idle")
    require(np.flatnonzero(np.any(vtol != 0., axis=(0, 2))).tolist() == sorted(VTOL), "VTOL tracks")
    # Eliminate the tiny first-frame quantization noise only at the neutral stop.
    require(np.abs(vtol[0, :, :3]).max() < .001 and np.abs(vtol[0, :, 3:]).max() < .01, "VTOL zero")
    vtol[0] = 0.
    vmat = rig.changes(vtol)
    # The ground-to-air take has 61 samples at 30 Hz. Track zero is
    # retracted in the native model, independent of the VTOL track.
    travel = rig.changes(ground[::-1])
    gear = travel[0]
    rigid = {name: vmat[:, j] for j, name in VTOL.items()}
    rigid.update(controls(src, rig))
    pivots = {name: rig.bind[j, :3, 3]-ORIGIN for j, name in (VTOL | CONTROLS).items()}
    jet = {}
    flex = {}
    # Keep every triangle of the exterior, including gear doors and the
    # undercarriage itself. Fold the gear from its skinned rest pose.
    for part in body.parts + base.parts:
        part.verts[:, :3] -= ORIGIN
    jet["body"] = body.parts[0]
    jet["wing_lamps"] = body.parts[1]
    surface = base.parts[0]
    owner = surface.joints[:, 0]
    tri_joints = owner[surface.faces]
    engine = np.isin(tri_joints, [51, 52, 53]).any(axis=1)
    soft = engine & ((np.ptp(tri_joints, axis=1) != 0) | (surface.weights[surface.faces, 1] > 0).any(axis=1))
    mobile = np.isin(tri_joints, sorted(VTOL | CONTROLS)).any(axis=1)
    require(np.all(np.ptp(tri_joints[mobile & ~soft], axis=1) == 0), "unexpected cross-joint face")
    gear_ids = [7, 8, 15, 16, 17, 18]
    bays = np.isin(tri_joints, gear_ids).any(axis=1)
    rods = np.isin(tri_joints, [25, 26, 28, 30, 33, 34, 38, 39, 41, 43]).any(axis=1)
    for label, mask in (("bay_doors", bays), ("folded_gear", rods), ("upper_frame", ~(mobile | bays | rods))):
        part = surface.subset(mask)
        if label!="upper_frame":
            flex[label] = np.stack([deform(part, matrices) for matrices in travel])
        part.verts[:, :6] = deform(part, gear)
        jet[label] = part
    for j, label in (VTOL | CONTROLS).items():
        jet[label] = surface.subset((tri_joints[:, 0] == j) & ~soft)
    # A rigid split here would leave a visible crack at the swivelling duct.
    sleeve = surface.subset(soft)
    jet["vtol_flex_0"] = sleeve
    flex["vtol_flex_0"] = np.stack([deform(sleeve, frame) for frame in vmat])
    nozzle_part = nozzle.parts[0]
    socket = rig.bind[53, :3, 3] - ORIGIN
    nozzle_part.verts[:, :3] += socket
    jet["vtol_nozzle"] = nozzle_part
    rigid["vtol_nozzle"] = vmat[:, 53]
    pivots["vtol_nozzle"] = socket
    jet["interior"] = base.parts[2]
    jet["canopy"] = base.parts[1]
    # Render the original screen mesh with a single live texture, matching
    # Airshift's panel path. The six separate graphic overlays are not surfaces.
    seat = {key: cabin.parts[i] for i, key in enumerate(("rim", "glass", "cockpit", "panel"))}
    for part in seat.values():
        part.verts[:, :3] -= EYE
    count = sum(len(m.faces) for m in jet.values())
    whole = sum(len(m.faces) for m in body.parts + base.parts + nozzle.parts)
    require(count == whole == 43039, "incomplete exterior")
    # Both loose wheels have their axle along local X. The three named
    # bracket sockets provide a full transform for each frame. Face the long
    # hub toward the bracket, keep the axle in body Y and avoid a mirror scale.
    wheels={}
    for label, bone, number, bearing in (("wheel_nose",35,1,1),("wheel_left",31,2,1),("wheel_right",44,2,-1)):
        expect = {35:"Point_Wheel_01",31:"Point_Wheel_02",44:"Point_Wheel_03"}
        require(rig.names[bone]==expect[bone], "wheel socket")
        shape=Glb(src, f"F35N_Wheel_0{number}")
        require(len(shape.parts)==1 and shape.doc["materials"][0]["name"]=="MI_F35N", "wheel material")
        part=shape.parts[0]
        p=part.verts[:,:3].copy()
        require(.28<np.max(np.abs(p[:,2]))<.38 and np.ptp(p[:,0])<.26, "wheel axle")
        bind=rig.bind[bone].copy()
        bind[:3,3]-=ORIGIN
        stations=travel[:,bone]@bind
        stowed=stations[0]
        extended=stations[-1]
        orientation=Rotation.from_euler("z",bearing*.5*np.pi).as_matrix()
        part.verts[:,:3]=p@(stowed[:3,:3]@orientation).T+stowed[:3,3]
        part.verts[:,3:6]=part.verts[:,3:6]@(stowed[:3,:3]@orientation).T
        posed=p@(extended[:3,:3]@orientation).T+extended[:3,3]
        z0=float(posed[:,2].min())
        require(-2.006<z0<-1.995, "wheel contact plane")
        jet[label]=part
        rigid[label]=stations@np.linalg.inv(stowed)
        pivots[label]=stowed[:3,3]
        wheels[label]={"socket":expect[bone],"stowed_m":stowed[:3,3].tolist(),
                       "axle_stowed":stowed[:3,1].tolist(),"extended_m":extended[:3,3].tolist(),
                       "bottom_z_m":z0,"triangles":len(part.faces)}
    count=sum(len(m.faces) for m in jet.values())
    require(count==49467, "complete exterior with wheels")
    report["wheel_alignment"]=wheels
    report["wheel_track"]={"source":"F35N_Ground_To_Air","samples":len(travel),"rate":30,
                           "direction":"reversed, 0 stowed and 60 extended"}
    report.update({
        "coordinates": "metres, X forward, Y right, Z up, right-hand axis angles",
        "glb_bind_max_abs": rig.ibm_error,
        "exterior_triangles": count,
        "cockpit_triangles": sum(len(m.faces) for m in seat.values()),
        "airborne_gear_triangles": len(jet["folded_gear"].faces),
        "bay_door_triangles": len(jet["bay_doors"].faces),
        "animated_frames": len(vtol),
        "flexible_triangles": int(soft.sum()),
        "flexible_vertices": int(len(sleeve.verts)),
        "cross_joint_triangles": int((engine & (np.ptp(tri_joints, axis=1) > 0)).sum()),
        "multi_weight_duct_vertices": int((surface.weights[owner == 51, 1] > 0).sum()),
        "vtol": {str(j): {"name": rig.names[j], "weighted": rig.num[j], "part": key,
                          "angle_degrees": float(np.rad2deg(Rotation.from_matrix(
                              rigid[key][-1, :3, :3]).magnitude())),
                          "local_travel_m": (vtol[-1, j, 3:]*.01).tolist()}
                 for j, key in VTOL.items()},
        "nozzle_socket_m": socket.tolist(),
        "nozzle_cruise_lip_m": (socket+[-.65119, 0, -.00327]).tolist(),
        "nozzle_hover_axis": (-rigid["vtol_nozzle"][-1, :3, 0]).tolist(),
    })
    return jet, seat, rigid, pivots, flex, report, old


def mesh_bytes(parts, rigid, pivots, *, tags=None, textures=TEXTURES):
    data = bytearray(struct.pack("<4sI", b"ASM1", len(parts)))
    for label, mesh in parts.items():
        attrs = (0., 0., 0., 0., 1., 0., 0., 0.)
        if label.startswith("wheel_"):
            # Store the folded axle and centre for independent ground rolling.
            axle=rigid[label][-1,:3,:3].T@np.array([0.,1.,0.])
            attrs=(*pivots[label],*unit(axle),0.,0.)
        elif label in rigid:
            attrs = centre_axis(rigid[label], pivots[label], label in CONTROLS.values())
        if tags and label in tags:
            attrs = tags[label]
        require(len(label) < 32 and mesh.texture in textures and len(mesh.texture) < 32, "part or slot")
        data += PART.pack(label.encode("ascii"), mesh.texture.encode("ascii"), len(mesh.verts),
                          mesh.faces.size, *attrs)
        data += mesh.verts.astype("<f4").tobytes()
        data += mesh.faces.astype("<u4").tobytes()
    return data


def motion_bytes(rigid, flex):
    data = bytearray(struct.pack("<4sII", b"ASP1", len(rigid), FRAMES))
    for label, matrices in rigid.items():
        q = Rotation.from_matrix(matrices[:, :3, :3]).as_quat(canonical=True)
        require(np.all((q[1:]*q[:-1]).sum(axis=1) > .99), "discontinuous pose " + label)
        data += struct.pack("<32s", label.encode("ascii"))
        data += np.column_stack((q, matrices[:, :3, 3])).astype("<f4").tobytes()
    data += struct.pack("<4sI", b"FLX1", len(flex))
    for label, frames in flex.items():
        data += struct.pack("<32sI", label.encode("ascii"), frames.shape[1])
        data += frames.astype("<f4").tobytes()
    return data


def read_mesh(data, *, textures=TEXTURES):
    magic, n = struct.unpack_from("<4sI", data)
    require(magic == b"ASM1" and 0 < n < 256, "mesh header")
    offset = 8
    parts = {}
    for _ in range(n):
        name, material, nv, ni, *attrs = PART.unpack_from(data, offset)
        name, material = name.rstrip(b"\0").decode(), material.rstrip(b"\0").decode()
        require(nv > 0 and ni > 0 and ni % 3 == 0 and name not in parts and material in textures,
                name + " dimensions")
        offset += PART.size
        vertices = np.frombuffer(data, "<f4", nv*8, offset).reshape(-1, 8).astype(float)
        offset += nv*32
        faces = np.frombuffer(data, "<u4", ni, offset).reshape(-1, 3)
        offset += ni*4
        require(faces.max() < nv and np.isfinite(vertices).all() and np.isfinite(attrs).all(), name + " bounds")
        require(np.allclose(np.linalg.norm(vertices[:, 3:6], axis=1), 1., atol=1e-6), name + " normals")
        a, b, c = vertices[faces, :3].transpose(1, 0, 2)
        dots = (np.cross(b-a, c-a)*vertices[faces, 3:6].mean(axis=1)).sum(axis=1)
        require(np.all(dots > 0), name + " winding")
        parts[name] = Mesh(vertices, faces, material)
    require(offset == len(data), "mesh length")
    return parts


def read_poses(data, parts):
    magic, n, frames = struct.unpack_from("<4sII", data)
    require(magic == b"ASP1" and frames == FRAMES, "pose header")
    rigid = {}
    offset = 12
    for _ in range(n):
        key = data[offset:offset+32].rstrip(b"\0").decode()
        offset += 32
        values = np.frombuffer(data, "<f4", frames*7, offset).reshape(-1, 7).astype(float)
        offset += frames*28
        require(key in parts and key not in rigid and np.isfinite(values).all(), "invalid pose " + key)
        require(np.allclose(np.linalg.norm(values[:, :4], axis=1), 1, atol=1e-6), key + " quaternion")
        neutral = 30 if key in CONTROLS.values() else 0
        require(np.allclose(values[neutral], [0, 0, 0, 1, 0, 0, 0], atol=1e-6), key + " neutral")
        rigid[key] = values
    kind, count = struct.unpack_from("<4sI", data, offset)
    offset += 8
    require(kind == b"FLX1", "skin header")
    flex = {}
    for _ in range(count):
        label, nv = struct.unpack_from("<32sI", data, offset)
        key = label.rstrip(b"\0").decode()
        offset += 36
        require(key in parts and key not in rigid and key not in flex and len(parts[key].verts) == nv, key)
        values = np.frombuffer(data, "<f4", frames*nv*6, offset).reshape(frames, nv, 6).astype(float)
        offset += frames*nv*24
        require(np.isfinite(values).all() and np.allclose(values[0], parts[key].verts[:, :6], atol=1e-6),
                "invalid flexible geometry " + key)
        flex[key] = values
    require(offset == len(data), "pose length")
    return rigid, flex


def sample(mesh, rigid, flex, frame, controls=30, gear=0):
    """CPU reference, after reading exactly the same bytes as the runtime."""
    output = {}
    for key, part in mesh.items():
        t = controls if key in CONTROLS.values() else frame
        if key in ('bay_doors','folded_gear') or key.startswith('wheel_'):
            t=gear
        i = min(int(t), FRAMES-2)
        u = t-i
        if key not in rigid and key not in flex:
            output[key] = part
            continue
        attrs = part.verts.copy()
        if key in flex:
            stream = flex[key]
            attrs[:, :6] = (1-u)*stream[i] + u*stream[i+1]
            attrs[:, 3:6] = unit(attrs[:, 3:6])
        else:
            poses = rigid[key]
            q0, q1 = Rotation.from_quat(poses[i:i+2, :4])
            rot = q0*Rotation.from_rotvec((q0.inv()*q1).as_rotvec()*u)
            attrs[:, :3] = rot.apply(attrs[:, :3]) + (1-u)*poses[i, 4:] + u*poses[i+1, 4:]
            attrs[:, 3:6] = rot.apply(attrs[:, 3:6])
        output[key] = Mesh(attrs, part.faces, part.texture)
    return output


def put(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists():
        require(path.read_bytes() == data, f"preserve previous output and use a fresh directory: {path}")
    else:
        path.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT.parent/"ASUE")
    parser.add_argument("--out", type=Path, default=ROOT/"Content/Flight/Models")
    parser.add_argument("--report", type=Path, default=ROOT/"Reports/airframe")
    parser.add_argument("--check", action="store_true", help="verify existing files without writing anything")
    args = parser.parse_args()
    src = Sources(args.source)
    for directory in (args.out, args.report):
        require(not directory.resolve().is_relative_to(src.base), "do not write into ASUE")
    jet, cabin, poses, pivots, skins, report, old = build(src)
    products = {"jet.asmesh": mesh_bytes(jet, poses, pivots), "cabin.asmesh": mesh_bytes(cabin, {}, {}),
                "jet.aspose": motion_bytes(poses, skins)}
    report["outputs"] = {}
    for name, data in products.items():
        dest = args.out/name
        if not args.check:
            put(dest, data)
        raw = dest.read_bytes()
        require(data == raw, "reload mismatch " + name)
        report["outputs"][name] = {"bytes": len(raw), "sha256": sha(raw)}
    jet = read_mesh((args.out/"jet.asmesh").read_bytes())
    cabin = read_mesh((args.out/"cabin.asmesh").read_bytes())
    rigid, flex = read_poses((args.out/"jet.aspose").read_bytes(), jet)
    require(set(rigid) == set(poses) and set(flex) == set(skins), "incomplete motion")
    report["inputs"] = src.used
    report["parts"] = {key: {"material": part.texture, "vertices": len(part.verts),
                              "triangles": len(part.faces)} for key, part in (jet | cabin).items()}
    if not args.check:
        put(args.report/"verification.json", (json.dumps(report, indent=2, sort_keys=True)+"\n").encode())
    print(f"PASS  F-45A  {len(jet)} exterior parts, {len(cabin)} cabin parts, "
          f"{len(rigid)} rigid and {len(flex)} skinned tracks, {FRAMES} samples")


if __name__ == "__main__":
    main()
