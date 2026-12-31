"""Convert the project-provided, already curated Airshift practice tables.

Run from the workspace with Python 3.12. No network or node_modules needed.
The numeric output is a local derivative of the supplied project data.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import re
import subprocess
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
# Order matches Weapon and Unit in Ordnance.h. Two cards use the same AT4
# row but have different acceleration, guidance and admission rules.
WEAPONS = (
    "mg762", "cannon20", "cannon25", "cannon30", "rocket70", "wire",
    "heavyAir", "jetRadar", "infantry", "ground", "vehicle", "stinger",
    "at4", "aaPair", "javelin", "aaRadar", "at4", "footWire", "jetAir",
    "aa", "runner", "tank", "lightTank", "hauler",
)
COLUMNS = (
    "air", "air", "heavy", "transport", "armor", "light", "runner", "armor",
    "tank", "lightTank", "armor", "dummy", "dummy", "dummy",
)
CARDS = {12: 1, 13: 2, 14: 3, 15: 4, 16: 5, 17: 6, 18: 7, 8: 8, 7: 9, 19: 9}
INPUTS = (
    "Ready/Flight/Practice.json",
    "Project/assets/motion/client210.json",
    "Project/assets/motion/client212.json",
    "Project/src/scoring.js",
    "Project/src/client210.js",
    "Project/src/tuning.js",
    "Project/src/magazine.js",
    "Project/src/stage.js",
)
FIELDS = (
    "speed top range gravity flat interval spread heat cool overheat capacity "
    "reload lock lockTime lockAngle delay acc turn jetTurn transportTurn "
    "seekAfter terminal cone wait loft ascent up tilt"
).split()
FORMAT = "AIRSHIFT_ORDNANCE_2"
RULES = (
    "stationHalf stationHint markInterval markDeath markThreshold markRatio "
    "markMultiplier wavePace waveScale lockStrength groundPace"
).split()


def digest(blob: bytes) -> str:
    return hashlib.sha256(blob).hexdigest()


def legacy_totals(source: str) -> dict[str, dict[str, float]]:
    """Read literal score columns only. Do not execute the handed-off JS."""
    def table(name: str, names: tuple[str, ...]) -> dict[str, dict[str, float]]:
        body = source.split(f"const {name}={{", 1)[1].split("}", 1)[0]
        found = re.findall(r"(\w+):\s*(\[[0-9.,\s]+\])", body)
        return {
            ident: {
                key: value / (1 if key == "dummy" else 10)
                for key, value in zip(names, json.loads(row), strict=True)
            }
            for ident, row in found
        }

    rows = table("rows", ("light", "runner", "armor", "air", "heavy", "transport", "dummy"))
    for ident, row in table("tanks", ("tank", "lightTank")).items():
        rows[ident].update(row)
    return rows


def emit_line(values: list[float]) -> str:
    if not all(isinstance(x, (int, float)) and math.isfinite(x) and x >= 0 for x in values):
        raise ValueError("invalid numeric field")
    return " ".join(format(x, ".15g") for x in values)


def legacy_profiles(practice: dict, totals: dict, blobs: dict[str, bytes]) -> tuple[list[str], dict]:
    """2.0.16 motion and viewer/5.2 scoring retained by 2.1.3.

    Read declarative literals only. Shared weapons have separate player and
    incoming records because those authored speeds need not be the same.
    """
    scoring, client, tuning, magazine, stage = (blobs[k].decode("utf-8-sig") for k in INPUTS[3:])

    def capture(pattern: str, source: str) -> str:
        match = re.search(pattern, source)
        if not match:
            raise ValueError(f"missing 2.1.3 literal for {pattern}")
        return match[1]

    skills = capture(r"const classic=(.+)", client)
    clocks = [float(v) for v in re.findall(r"(?:seconds|cooldown):([0-9.]+)", skills)]
    lock_time = float(capture(r"const lockSeconds=([0-9.]+)", tuning))
    classic_waves = json.loads(capture(r"scoring==='classic'\)return (\[[\d,]+\])", scoring))
    waves = json.loads(capture(r"const waves=(\[null,[\d.,\s\[\]]+\])", scoring))
    patrol = {k: json.loads(v) for k, v in re.findall(
        r"(\w+):(\[[\d.,]+\])", capture(r"const patrol=(\{.+\})", scoring))}
    magazines = {
        key: (mode, float(amount), float(seconds)) for key, mode, amount, seconds in
        re.findall(r"(\w+):(heat|ammo)\(([\d.]+),([\d.]+)\)", magazine)
    }
    cards = {
        key: {name: float(v) for name, v in re.findall(r"(\w+):\s*([\d.]+)", fields)}
        for key, fields in re.findall(r"^ (\w+):\s*\{detail:([^}]+)\}", stage, re.MULTILINE)
    }
    if (len(magazines), len(cards), len(waves), len(patrol), len(clocks), len(classic_waves)) != (11, 5, 10, 5, 4, 3):
        raise ValueError("legacy profile layout changed")
    players, incoming, ground = [], [], []
    category = {
        "runner": "light", "heavy": "air", "transport": "air", "tank": "armor", "lightTank": "armor",
    }
    for index, key in enumerate(WEAPONS, 1):
        name = "airMissile" if key in ("jetAir", "heavyAir") else key
        if name in practice["equipment"]:
            p = practice["equipment"][name]
            mode, n, seconds = magazines[name]
            heat = mode == "heat"
            classic = []
            for column in COLUMNS:
                target = category.get(column, column)
                amount = p.get("bonus", {}).get(target, p["damage"]) if target in p["targets"] else 0
                classic.append(amount)
            players.append([
                index, p["speed"], p["range"], p["drop"], p["interval"], p.get("spread", 0),
                1 / n if heat else 0, 1 / seconds if heat else 0, seconds if heat else 0,
                0 if heat else int(n), 0 if heat else seconds,
                p.get("lock", 0), lock_time if p.get("lock") else 0, p.get("lockAngle", 0),
                p.get("terminal", 0), p["damage"], *(totals[name][column] for column in COLUMNS), *classic,
            ])
        if index in CARDS:
            code = CARDS[index]
            p = practice["incoming"][code]
            air, heavy, transport = waves[code]
            incoming.append([
                index, code, p["seconds"], p["range"], p["lock"], p["wait"],
                p.get("terminal", 0), p.get("gap", 0),
                *(x / 10 for x in (air, air, heavy, transport)),
            ])
        if key in cards:
            p = cards[key]
            air, heavy, transport = patrol[key]
            ground.append([
                index, p["beat"], p.get("speed", 0), p["reach"], p.get("duration", 0),
                p["curve"], p.get("burst", 0), p.get("coolTime", 0), p.get("count", 0),
                air, air, heavy, transport,
            ])
    if (len(players), len(incoming), len(ground)) != (12, 10, 5):
        raise ValueError("legacy row count changed")
    lines = ["LEGACY_213 12 10 5", emit_line(clocks + classic_waves)]
    # Use round-trip precision for heat denominators and durations.
    for row in players + incoming + ground:
        emit_line(row)
        lines.append(" ".join(format(v, ".17g") for v in row))
    return lines, {"skills": clocks, "classic_wave_damage": classic_waves,
                   "player_rows": len(players), "incoming_rows": len(incoming), "ground_rows": len(ground)}


def inspect_effects(source: Path) -> list[dict]:
    """Record particle-layer clues in the QA report, never in the shot solver."""
    terms = re.compile(
        r"(25mm_Trail|30mm_Trail|20mmAntiAircraft_Hit|AntiAircraft_MuzzleFlash|"
        r"Jet_Radar_TrailSmoke|AntiTank_Missile_Tail|SkySky|Hydra|BaseThin|BaseThick)"
    )
    results = []
    index = source / "Index/Effects.csv"
    if not index.is_file():
        return results
    with index.open(encoding="utf-8-sig", newline="") as f:
        for name, relative, size in csv.reader(f):
            if not terms.search(name):
                continue
            path = (source / relative).resolve()
            if not path.is_relative_to((source / "Data/64/JSON").resolve()):
                raise ValueError(f"unexpected effect path: {relative}")
            content = path.read_bytes()
            if int(size) != len(content):
                raise ValueError(f"effect index size mismatch: {relative}")
            particles = json.loads(content)["exports"]
            layers = []
            widths = []
            for item in particles:
                props = item["properties"]
                if item["class"] == "ParticleModuleLifetime":
                    life = props.get("Lifetime", {})
                    value = [life.get(k) for k in ("MinValue", "MaxValue")]
                    if all(isinstance(number, (int, float)) for number in value):
                        layers.append([round(number, 6) for number in value])
                if item["class"] == "ParticleModuleSize" and "Bullet" in name:
                    width = props.get("StartSize", {}).get("MaxValueVec", {}).get("X")
                    if width is not None:
                        widths.append(round(width, 6))
            results.append({"effect": name, "source": relative, "sha256": digest(content),
                            "lifetime_endpoints_s": layers, "start_size_x": widths})
    return results


def convert(source: Path) -> tuple[bytes, dict]:
    blobs = {name: (source / name).read_bytes() for name in INPUTS}
    practice, client, enhanced = (json.loads(blobs[name]) for name in INPUTS[:3])
    totals = legacy_totals(blobs[INPUTS[3]].decode("utf-8-sig"))
    profile = practice["profile"]
    if not (profile["data210"] and profile["data212"] and profile["scoring"] == "viewer"
            and profile["modelDetail"] == "viewer"):
        raise ValueError("expected the ASUE 2.1.3 enhanced viewer practice profile")
    configured = {}
    for frame, profiles in practice["configured"].items():
        for settings in profiles:
            key = settings["id"]
            if key == "airMissile":
                key = "jetAir" if frame == "jet" else "heavyAir"
            configured[key] = settings

    lines = [f"{FORMAT} {len(WEAPONS)} {len(COLUMNS)}"]
    profiles_audit = []
    predictors = []
    for index, key in enumerate(WEAPONS, 1):
        row = client["weapons"][key]
        player = configured.get(key, {})
        wave = practice["jetAirIncoming"] if key == "jetAir" else (
            practice["configuredIncoming"][CARDS[index]] if index in CARDS else {}
        )
        for settings in (player, wave):
            if settings and settings["row"] != row:
                raise ValueError(f"configuration and static row disagree for {key}")
        if player:
            # Project/src/client210.js:12-19. Use the actual pre/progress
            # calibration and fail if the supplied Practice snapshot diverges.
            lock_time = round(row["pre"] + 13.8 / row["progress"], 3) if player["lock"] else 0
            if lock_time != player["lockTime"] or player["hit"] != enhanced["damage"][key]:
                raise ValueError(f"player lock or hit snapshot diverged for {key}")
        else:
            lock_time = 0
        if wave:
            card = practice["incoming"][CARDS[index]]
            lock_range = row["lock"] if card["lock"] and not card.get("laser") else card["lock"]
            if (lock_range != wave["lock"] or card["span"] != wave["span"]
                    or card["wait"] != wave["wait"] or wave.get("gap", 0) !=
                    (row["interval"] if card.get("gap") else 0)):
                raise ValueError(f"wave snapshot diverged for {key}")
        # client212.js predictionRule: an absent mapping uses the 10 m fallback.
        # Only player unguided ballistic slots reach prediction() in flight.js.
        if player and not (player["lock"] or player.get("terminal") or player.get("wire")):
            tag = enhanced["damage"][key]["prediction"]
            if (rule := enhanced["predict"].get(str(tag))) is not None:
                predictors.append([index, *rule])
        direct = enhanced["damage"][key]["direct"]
        residual = enhanced["damage"][key]["residual"]
        legacy = totals.get("airMissile" if key in ("heavyAir", "jetAir") else key, {})
        amounts = []
        for category in COLUMNS:
            base = legacy.get(category, 0)
            hit = direct.get(category)
            if hit is None:
                amounts.append(base)
            else:
                remainder = residual.get(category, max(0, base - hit))
                amounts.append(round(hit + remainder, 3))

        # The practice mode, not a silent presentation flag, picks the motor.
        # In particular the direct AT4 is the only unpowered AT4 card.
        direct_at4 = index == 17
        top = row["speed"] if direct_at4 else row.get("top", row["speed"])
        speed = row["speed"]
        if any(p and p["speed"] != top for p in (player, wave)):
            raise ValueError(f"configured top speed disagrees for {index}: {key}")
        turn = row.get("turn", 0)
        by_frame = row.get("targets", {})
        values = [
            speed, top, row["range"],
            player.get("drop", row["gravity"] if direct_at4 or not wave else 0),
            row["flat"], row["interval"], player.get("spread", 0),
            row.get("heat", 0) / 100, row.get("cool", 0) / 100, row.get("overheat", 0),
            row.get("capacity", 0), row.get("reload", 0),
            wave.get("lock", player.get("lock", 0)), lock_time,
            player.get("lockAngle", 0), row.get("delay", 0),
            0 if direct_at4 else row.get("acc", 0), turn,
            by_frame.get(str(client["frames"]["jet"]), turn),
            by_frame.get(str(client["frames"]["transport"]), turn),
            row.get("seekAfter", 0), wave.get("terminal", player.get("terminal", 0)),
            row.get("cone", 0), wave.get("wait", 0),
            row.get("loft", 0), row.get("ascent", 0), row.get("up", 0), row.get("tilt", 0),
        ]
        if len(values) != len(FIELDS):
            raise ValueError("weapon schema mismatch")
        lines.append(emit_line([index, *values, *amounts]))
        profiles_audit.append({
            "index": index, "name": key, "card": CARDS.get(index), "static_row": row["rec"],
            "practice": dict(zip(FIELDS, values, strict=True)),
        })
    maps = {0: {}, **{int(k): v for k, v in enhanced["maps"].items()}}
    station = enhanced["station"]
    lines.append(emit_line([len(maps), station["delay"], station["cool"]]))
    for map_id in sorted(maps):
        limits = client["skills"] | maps[map_id]
        times = [limits[skill][field] for skill in ("flare", "repair") for field in ("seconds", "cooldown")]
        lines.append(emit_line([map_id, *times]))
    threat = enhanced["threat"]
    rules = [
        station["half"], station["hint"], threat["interval"], threat["death"],
        threat["threshold"], threat["ratio"], threat["multiplier"],
        profile["wavePace"], profile["waveScale"], profile["lockStrength"], profile["groundPace"],
    ]
    lines.append(emit_line(rules))
    cards = [[index, wave["span"], profile["waveSpeeds"].get(str(index), 100)]
             for index, wave in enumerate(practice["configuredIncoming"][1:], 1)]
    if len(cards) != 9:
        raise ValueError("expected the original nine exercise cards")
    lines.extend(emit_line(row) for row in cards)
    lines.append(str(len(predictors)))
    lines.extend(emit_line(row) for row in predictors)
    old_lines, old_report = legacy_profiles(practice, totals, blobs)
    lines.extend(old_lines)
    output = ("\n".join(lines) + "\n").encode("ascii")
    report = {
        "format": FORMAT, "units": "m, s, degrees, fraction, damage in percent",
        "rules": dict(zip(RULES, rules, strict=True)),
        "card_type_span_m_scale_pct": cards, "weapon_prediction_hz_seconds": predictors,
        "legacy_213": old_report,
        "input_sha256": {name: digest(blob) for name, blob in blobs.items()},
        "output_sha256": digest(output), "weapons": profiles_audit, "map_rows": len(maps),
        "notice": "Airshift practice settings only. Third-party data excluded from MIT.",
    }
    return output, report


# Optional acceptance oracle. Use only with the user's isolated baseline copy,
# where npm dependencies have already been installed, never the ASUE snapshot.
REFERENCE = r"""
import {Vector3} from 'three'
import {incomingFor, showsAlert} from './src/tuning.js'
import {startClientWave, advanceClientWave} from './src/wave210.js'
const dt=1/120
const vec=(x,y,z)=>new Vector3(y,z,-x)
const traces={}
const lengths=[0,180,180,120,480,240,180,480,228,180]
for (let type=1;type<=9;type++){
 const pos=vec(-320,-47,90)
 const s={pos:vec(0,0,135),vel:vec(0,0,0),pitch:0,bank:0,airframe:'jet',
          boost:false,vertical:false,lockProtected:false,event(){}}
 const spec=incomingFor({data210:true,data212:true},type)
 const o={type,spec,dir:s.pos.clone().sub(pos).normalize(),pos,origin:pos.clone(),
          cursor:s.pos.clone(),age:0,traveled:0,delay:0,started:true,strength:1,
          speed:spec.speed,motor:{...spec}}
 startClientWave(o)
 o.across=new Vector3(-o.dir.z,0,o.dir.x).normalize()
 const rows=traces[type]=[]
 for(let k=0;k<lengths[type];k++){
  const t=k*dt
  const target=vec(8*t,4*t+5*Math.sin(t*1.4),135+6*Math.sin(t*.5))
  s.vel.copy(target).sub(s.pos).divideScalar(dt)
  s.pos.copy(target)
  const prev=o.pos.clone()
  o.age+=dt
  advanceClientWave(s,o,dt,()=>0)
  o.traveled+=o.pos.distanceTo(prev)
  o.dir.copy(o.pos).sub(prev).normalize()
  rows.push([-o.pos.z,o.pos.x,o.pos.y,o.traveled,+showsAlert(o)])
 }
}
console.log(JSON.stringify(traces))
"""


def compare(project: Path, trace: Path, report: Path) -> None:
    legacy = subprocess.run(
        ["node", "--input-type=module", "-"], cwd=project, input=REFERENCE,
        text=True, encoding="utf-8", capture_output=True,
    )
    if legacy.returncode:
        raise SystemExit(legacy.stderr)
    rows = json.loads(legacy.stdout)
    results = {
        key: {"ticks": 0, "max_position_m": 0, "max_travel_m": 0,
              "old_alert_ticks": 0, "new_alert_ticks": 0}
        for key in rows
    }
    with trace.open(encoding="ascii", newline="") as f:
        for item in csv.DictReader(f):
            key = item["type"]
            result = results[key]
            if int(item["tick"]) != result["ticks"] + 1:
                raise ValueError("non-contiguous trajectory")
            old = rows[key][result["ticks"]]
            result["ticks"] += 1
            difference = math.dist(old[:3], [float(item[field]) for field in ("x", "y", "z")])
            result["max_position_m"] = max(difference, result["max_position_m"])
            result["max_travel_m"] = max(abs(old[3] - float(item["travel"])), result["max_travel_m"])
            result["old_alert_ticks"] += old[4]
            result["new_alert_ticks"] += int(item["alert"])
            if int(item["alert"]) != old[4]:
                raise ValueError(f"card {key}, tick {result['ticks']} alert mismatch")
    report.parent.mkdir(parents=True, exist_ok=True)
    details = {
        "method": "2.1.3 advanceClientWave and C++ simulated at 120 Hz, identical scripted target",
        "reference_source_sha256": {
            name: digest((project / "src" / name).read_bytes())
            for name in ("tuning.js", "client210.js", "wave210.js")
        },
        "native_trace_sha256": digest(trace.read_bytes()),
        "results": results,
    }
    report.write_text(json.dumps(details, indent=2) + "\n", encoding="utf-8")
    for key, result in results.items():
        if (result["ticks"] != len(rows[key]) or result["max_position_m"] > .000001 or
                result["max_travel_m"] > .000001 or
                result["new_alert_ticks"] != result["old_alert_ticks"]):
            raise ValueError(f"card {key} regression: {result}")
    print("PASS", sum(item["ticks"] for item in results.values()), "legacy trajectory comparisons")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=PROJECT.parent / "ASUE")
    parser.add_argument("--out", type=Path, default=PROJECT / "Content/Flight/ordnance.dat")
    parser.add_argument("--report", type=Path, default=PROJECT / "Reports/ordnance/inputs.json")
    parser.add_argument("--check", action="store_true", help="compare the generated bytes without writing")
    parser.add_argument("--legacy-project", type=Path, help="isolated 2.1.3 Project directory, for QA only")
    parser.add_argument("--trace", type=Path, default=PROJECT / "Reports/ordnance/native-track.csv")
    parser.add_argument("--comparison", type=Path, default=PROJECT / "Reports/ordnance/trajectory.json")
    args = parser.parse_args()
    data, report = convert(args.source)
    if args.check:
        if args.out.read_bytes() != data:
            raise SystemExit("ordnance.dat differs from current handoff")
    else:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.report.parent.mkdir(parents=True, exist_ok=True)
        report["effect_clues_not_gameplay"] = inspect_effects(args.source)
        args.out.write_bytes(data)
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("PASS", len(WEAPONS), "practice profiles,", report["map_rows"], "skill rows,", report["output_sha256"])
    if args.legacy_project:
        compare(args.legacy_project, args.trace, args.comparison)


if __name__ == "__main__":
    main()
