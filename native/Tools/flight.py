"""Prepare the Airshift flight tables from the local, unmodified handoff.

The simulation reads curves.dat without JSON/Node or Unreal dependencies.
Only controls and sample observations enter the *separate* replay test input.
No replay or simulated output is copied into the runtime tables.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
TYPES = ("jet", "scout", "heavy", "transport")


def table_for(frame, craft, jet, rotor, shared, optics):
    base = craft[frame]
    out = {k: base[k] for k in ("ceiling", "pitch", "yaw", "roll", "handling",
                                "mass", "lift", "sink", "drag", "follow", "vtol")}
    plane = frame == "jet"
    tilt = frame == "transport"
    info = jet if plane else rotor[frame]
    curves = info["curves"]
    fields = info["fields"]
    out.update({k: v for k, v in fields.items() if not isinstance(v, dict)})
    if plane or tilt:
        out.update({k: base[k] for k in ("cruise", "top", "extra", "min", "transition")})
        for i, (axis, key) in enumerate(zip(("Pitch", "Roll", "Yaw"), ("Up", "Roll", "Steering"))):
            out["wing" + axis] = base["wing"][i]
            if plane:
                rise, fall = jet["rates"][key]
            else:
                pair = fields[key + "InputRate"]
                rise, fall = pair["RiseRate"], pair["FallRate"]
            out[axis + "Rise"] = rise
            out[axis + "Fall"] = fall
        # flight.js uses all three axes, including roll in roll/mixed layouts.
        out.update(curves)
        cam = jet["camera"] if plane else optics[frame]["curves"]
        speeds = jet["speeds"] if plane else optics[frame]["speeds"]
        out.update(cam)
        for key in jet["speeds"]:
            original = key if plane or key in speeds else "Jet" + key
            out["speed_" + key] = speeds[original]
    else:
        out.update(curves)
        # rotor64.js uses local scout damping in preference to shared damping.
        for key, value in shared.items():
            out.setdefault(key, value)
        for key, value in optics[frame]["curves"].items():
            if key == "HelicopterRollPitchCurve":
                continue  # not sampled by camera212.js
            out[key] = value
            if key in optics[frame]["speeds"]:
                out["speed_" + key] = optics[frame]["speeds"][key]
    return out


def pack_record(name, value):
    key = name.encode("ascii")
    if not 0 < len(key) < 128:
        raise ValueError(name)
    if isinstance(value, (bool, int, float)) and math.isfinite(value):
        return struct.pack("<BB", len(key), 0) + key + struct.pack("<d", value)
    if not isinstance(value, list) or not 0 < len(value) <= 32:
        raise ValueError(name)
    record = bytearray(struct.pack("<BB", len(key), len(value)) + key)
    last = -math.inf
    for row in value:
        # Several shared rotor tables have duplicate x values. sample16 uses
        # the first at the knot and the last immediately after it.
        if (len(row) != 5 or row[0] < last or row[2] not in (0, 2)
                or not all(math.isfinite(v) for v in row)):
            raise ValueError(f"{name} {row}")
        record.extend(struct.pack("<5d", *row))
        last = row[0]
    return record


def replay_sheet(data, turn, roll):
    rows = ["ASREPLAY 1 120"]
    for run in data["jetRuns"]:
        rows.append(f"RUN {run['name']} {run['from']}")
        for key, intervals in run["buttons"].items():
            for start, end in intervals:
                rows.append(f"INPUT {key} {start} {end}")
        for stamp, pixel in run["samples"]:
            rows.append(f"OBS {stamp} {pixel}")
        rows.append("END")
    rows.append(f"TURN {turn['hz']} " + " ".join(map(str, turn['rows'])))
    rows.append("ROLL 10 " + " ".join(map(str, roll)))
    return ("\n".join(row.replace(" ", "\t") for row in rows) + "\n").encode("ascii")


def prepare(source, output, reports):
    used = {}

    def read(rel):
        raw = (source / rel).read_bytes()
        used[rel] = hashlib.sha256(raw).hexdigest()
        return json.loads(raw)

    jet = read("Project/assets/motion/jet-cruise16.json")
    # Flight16 contains an independent on-ground curve omitted by the
    # earlier web export. Keep that export intact for auditing old tapes.
    pc = (ROOT / "Reports/jet/pc-engine.json").read_bytes()
    used["Reports/jet/pc-engine.json"] = hashlib.sha256(pc).hexdigest()
    plane = json.loads(pc)
    jet["fields"]["bEnableOnGroundExtraDamping"] = plane["fields"]["bEnableOnGroundExtraDamping"]
    jet["curves"]["OnGroundExtraDampingCurve"] = plane["curves"]["OnGroundExtraDampingCurve"]
    rotor = read("Project/assets/motion/rotor64.json")["frames"]
    client210 = read("Project/assets/motion/client210.json")
    # Use full, supplied key/tangent precision, not the web export rounded
    # to six decimals. MH6-specific dampers still override the shared rows.
    rotor_original = (ROOT / "Reports/jet/rotor-original.json").read_bytes()
    used["Reports/jet/rotor-original.json"] = hashlib.sha256(rotor_original).hexdigest()
    shared = json.loads(rotor_original)["shared"]
    if set(shared) != set(client210["curves"]):
        raise ValueError("Shared rotor source mismatch")
    client = read("Project/assets/motion/client212.json")
    optics = client["optics"]
    camera = (ROOT / "Reports/jet/camera-original.json").read_bytes()
    used["Reports/jet/camera-original.json"] = hashlib.sha256(camera).hexdigest()
    camera_rows = json.loads(camera)["rows"]
    settings = read("Project/assets/motion/flight04.json")["settings"]
    practice = read("Ready/Flight/Practice.json")
    craft = practice["craft"]
    profile = practice["profile"]
    lines = ["PROFILE1"]
    for key, value in profile.items():
        if isinstance(value, dict):
            continue
        token = int(value) if isinstance(value, bool) else value
        lines.append(f"{key} {token}")
    for frame, pair in profile["loadouts"].items():
        lines.append(" ".join(("loadout." + frame, *pair)))
    # feel.js:7-44 and magazine.js:5-12. Keep the per-aircraft distinction
    # between the jet and heavy air-to-air rows. The supplied feel map is empty.
    from ordnance import WEAPONS
    magazine = (source / "Project/src/magazine.js").read_bytes()
    used["Project/src/magazine.js"] = hashlib.sha256(magazine).hexdigest()
    modes = dict(re.findall(r"(\w+):(heat|ammo)\(", magazine.decode("utf-8").split("const epsilon")[0]))
    for frame, mounts in practice["racks"].items():
        for slot in mounts:
            for name in slot:
                client_name = ("jetAir" if frame == "jet" else "heavyAir") if name == "airMissile" else name
                index = WEAPONS.index(client_name)+1
                base = practice["equipment"][name]
                row = client210["weapons"][client_name]
                lock = base.get("lock", 0)
                limits = dict(heat=int(modes[name]=="heat"),
                              gravity=int(bool(base.get("drop")) and not lock and not base.get("wire")),
                              angle=base.get("lockAngle", 0), lock=lock, lock210=row.get("lock", 0) if lock else 0,
                              limit=min(800, base["range"]), limit210=min(800, row["range"]))
                for key, value in limits.items():
                    lines.append(f"mount.{index}.{key} {value}")
                for key, value in profile.get("feel", {}).get(frame, {}).get(name, {}).items():
                    if key in ("speed", "drop", "rate", "reload", "cooling", "lockAngle", "lockDistance"):
                        lines.append(f"feel.{index}.{key} {value}")
    for card, value in profile["waveSpeeds"].items():
        lines.append(f"wave.{card} {value}")
    # camera212.js:48-69. Missing axes are intentionally absent (zero signal).
    # Keep these upper-level camera options outside the four physics tables.
    for seat, row in client["shake"].items():
        for key, value in row.items():
            if key == "seconds":
                lines.append(f"impact.{seat}.seconds {value}")
            else:
                magnitude, frequency = value
                lines.append(f"impact.{seat}.{key}.amplitude {magnitude}")
                lines.append(f"impact.{seat}.{key}.frequency {frequency}")
    # Preserve the original data and selectors. The UI reads the layout
    # components that warning-ring.js actually consumes, not unused margins.
    warning = client["warning"]
    for i, color in enumerate(warning["colors"]):
        if not re.fullmatch(r"#[a-fA-F0-9]{6}", color):
            raise ValueError("warning color")
        lines.append(f"warning.color.{i} {int(color[1:], 16)}")
    for stage, event in warning["audio"].items():
        lines.append(f"warning.audio.{stage} {event}")
    for widget, axes in (("LockWarning", ("Top",)), ("DFCanvasPanel_0", ("Top", "Right", "Bottom")),
                         ("LockBg", ("Bottom",)), ("DFImage_Icon", ("Left", "Right", "Bottom"))):
        for axis in axes:
            lines.append(f"warning.{widget}.{axis} {warning['layout'][widget][axis]}")
    lines.append(f"warning.laserAngle {client['laserAngle']}")
    for key, ends in client["trails"].items():
        low, high = ends
        lines.extend([f"warning.trails.{key}.min {low}", f"warning.trails.{key}.max {high}"])
    profile_blob = ("\n".join(lines) + "\n").encode("ascii")
    # Read only numeric observations. Keep the original JS solver out of the test.
    raw_roll = (source / "Project/src/jet-reference.js").read_bytes()
    used["Project/src/jet-reference.js"] = hashlib.sha256(raw_roll).hexdigest()
    series = re.search(rb"const rollDegrees=\[([0-9.,\s+\-]+)\]", raw_roll)
    if not series:
        raise ValueError("Missing roll observations")
    roll = [float(x) for x in series[1].split(b",")]
    replay = replay_sheet(read("Ready/Flight/JetReplay.json"),
                          read("Project/assets/motion/flight206.json")["jet"], roll)

    # ASUE Project/src/flight04.js and client212.js. The rotation and lens
    # factors are derived from the shipped snapshots, not a second fitted model.
    extra = {"verticalRatio04": settings["VerticalSensitivity"] / settings["HorizontalSensitivity"]}
    ratios = [settings["JetAxisSensitivity.FPP"+axis] / settings["JetAxisSensitivity.TPP"+axis]
              for axis in ("Pitch", "Roll", "Yaw")]
    seat_ratio = ratios[0] if len(set(ratios)) == 1 else 1
    for zoom, row in client["zoom"].items():
        extra[f"mdv{zoom}"] = row["mdv"]
        for index, (gain, _) in enumerate(row["gain"], 1):
            extra[f"gain{zoom}_{index}"] = gain
    payload = bytearray()
    counts = {}
    for frame in TYPES:
        table = table_for(frame, craft, jet, rotor, shared, optics)
        # Select the full precision offsets and interpolation speeds from
        # the supplied VehicleCameraTable, keeping the old selection of axes.
        for name, entry in camera_rows[frame].items():
            value = entry["value"]
            if table.get(name) != value:
                rounded = ([[round(x, 6) for x in p] for p in value]
                           if isinstance(value, list) else round(value, 6))
                if table.get(name) != rounded:
                    raise ValueError("Unexpected camera mapping " + frame + " " + name)
                table[name] = value
        if set(table) & set(extra):
            raise ValueError("Unexpected duplicate flight data")
        table.update(extra)
        if frame == "jet":
            table["seatRatio04"] = seat_ratio
        counts[frame] = {"records": len(table), "curves": sum(isinstance(v, list) for v in table.values())}
        payload.extend(struct.pack("<I", len(table)))
        for name, value in sorted(table.items()):
            payload.extend(pack_record(name, value))
    raw = struct.pack("<8sII", b"ASCF0005", len(payload), zlib.adler32(payload)) + payload
    meta = {"input_sha256": used, "airframes": counts, "runtime_bytes": len(raw),
            "curves.dat": hashlib.sha256(raw).hexdigest(), "replay.tsv": hashlib.sha256(replay).hexdigest()}
    meta["profile.dat"] = hashlib.sha256(profile_blob).hexdigest()
    meta["scope"] = ("Project/src flight, controls and optics. flight206 and JetReplay are observations "
                     "for verification only. Flight16 wheel damping and full precision BlackHawk and VehicleCameraTable curves included. Reference-only friction and height thresholds "
                     "outside this source path are not flight inputs.")
    reports.mkdir(parents=True, exist_ok=True)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(raw)
    output.with_name("profile.dat").write_bytes(profile_blob)
    (reports / "replay.tsv").write_bytes(replay)
    (reports / "provenance.json").write_text(json.dumps(meta, indent=2) + "\n",
                                             encoding="utf-8", newline="\n")
    print(f"Airshift flight data: {len(raw)} bytes, {sum(d['curves'] for d in counts.values())} curves")
    return meta


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--source", type=Path, default=ROOT.parent / "ASUE")
    cli.add_argument("--output", type=Path, default=ROOT / "Content/Flight/curves.dat")
    cli.add_argument("--reports", type=Path, default=ROOT / "Reports/jet")
    prepare(**vars(cli.parse_args()))
