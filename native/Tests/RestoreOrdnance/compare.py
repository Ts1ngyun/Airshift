"""Cross-check the UE core against the isolated, hash-verified ASUE 2.1.3 sources.

Run from the workspace with .venv Python 3.12. Requires local Node, the 2.1.3
Project dependency installation and MSVC 14.50. No package installation or writes
to the snapshot or isolated JS project. Every run creates a fresh output directory.
"""
from __future__ import annotations

import argparse
import gzip
import itertools
import json
import math
from pathlib import Path
import re
import subprocess
import sys
from datetime import datetime

HERE = Path(__file__).resolve().parent
P = HERE.parents[1]
SIM = P / "Source/Airshift/Sim"
sys.path.insert(0, str(P / "Tools"))
from check_core import msvc, sha  # noqa: E402

HEAD = """hp score fire hits kills dodges shields losses immunity flare flareCool repair repairCool
          supplyCool lock targetHP rounds heat hot reload ready arc prediction cues stage card progress count"""
PIECE = "x y z dx dy dz travel age captured passed slipped outrun diverted onBeat duration curve"
FIELDS = HEAD.split() + [key + "." + field for key in ("first", "last") for field in PIECE.split()]
SCHEDULE = ("hp score dodges shields wave activeType next flare crew cues stage card progress "
            "count last.card last.x last.y last.z last.travel last.age").split()
DUEL = ("hp score dodges shields wave activeType next duelShot rival hpRival rival.x rival.y rival.z "
        "forward.x forward.y forward.z up.x up.y up.z effects missiles cues stage card progress").split()
PATROL = [kind + "." + field for kind in ("heavy", "jet")
          for field in "hp x y z forward.x forward.y forward.z up.x up.y up.z".split()]
FLYBY = [str(i) + "." + field for i in (12, 13, 17, 18, 19)
         for field in "hp x y z heading.x heading.y".split()]
UNITS = ("jet scout heavy transport aa light runner armor tank lightTank hauler dummy infantry laser").split()
SCHEMA = ("speed top range gravity flat interval spread heat cool overheat capacity reload lock lockTime "
          "lockAngle delay acc turn jetTurn transportTurn seekAfter terminal cone wait loft ascent up tilt").split()
MATRIX = SCHEMA + ["damage." + name for name in UNITS]
ACTIVE = [f"player.{i}.{name}" for i in (*range(1, 12), 19) for name in UNITS] + [
    f"wave.{i}.{name}" for i in (*range(1, 10), 19) for name in UNITS[:4]] + [
    f"ground.{i}.{name}" for i in range(20, 25) for name in UNITS[:4]]
SKILLS = "map flareLeft flareCool repairLeft repairCool energy".split()
CASE_FIELDS = {"S": SCHEDULE, "U": DUEL, "A": PATROL, "F": FLYBY,
               "M": MATRIX, "N": ACTIVE, "H": SKILLS, "K": ["hit"]}
HEADERS = (b"C ", *(k.encode("ascii") + b" " for k in CASE_FIELDS))
COMMANDS = (*HEADERS, b"I ", b"T ", b"V ", b"X ", b"L ", b"Z ")
EPSILON = 1e-7


def verify(project: Path, source: Path) -> dict:
    inputs = [*sorted((source / "src").glob("*.js")), *sorted((source / "assets/motion").glob("*.json")),
              source / "package.json", source / "package-lock.json"]
    snapshot = {p.relative_to(source).as_posix(): sha(p) for p in inputs}
    for relative, digest in snapshot.items():
        if sha(project / relative) != digest:
            raise ValueError("ASUE differs from JS project: " + relative)
    three = project / "node_modules/three"
    version = json.loads((three / "package.json").read_text("utf-8"))["version"]
    expected = json.loads((source / "package-lock.json").read_text("utf-8"))["packages"]["node_modules/three"]["version"]
    if expected != version:
        raise ValueError(f"Three.js version: {version}, expected {expected}")
    return {"asue_project_sha256": snapshot, "three_version": version,
            "three_build_sha256": {p.name: sha(p) for p in sorted((three / "build").glob("three.*.js"))},
            "node_version": subprocess.check_output(["node", "--version"], text=True).strip()}


def build(job: Path, dat: Path, meta: dict) -> Path:
    env = msvc()
    cl = Path(env["VCToolsInstallDir"]) / "bin/Hostx64/x64/cl.exe"
    programs = [HERE / "replay.cpp", HERE / "schedule.cpp", HERE / "tables.cpp", SIM / "Ordnance.cpp",
                SIM / "Traffic.cpp", SIM / "Jet.cpp", SIM / "Controls.cpp"]
    inputs = [HERE / "compare.py", HERE / "oracle.mjs", dat, dat.with_name("curves.dat"),
              dat.with_name("range.txt")]
    for src in programs:
        inputs.append(src)
        for inc in re.findall(r'^\s*#include\s+"([^"]+)"', src.read_text("utf-8"), re.MULTILINE):
            h = src.parent / inc
            if not h.exists():
                h = SIM / inc
            if h not in programs:
                programs.append(h)
    meta["native_sha256"] = {p.name: sha(p) for p in inputs}
    meta["msvc"] = env["VCToolsVersion"]
    exe = job / "replay.exe"
    with (job / "build.log").open("wb") as output:
        subprocess.run([cl, "/nologo", "/std:c++20", "/W4", "/WX", "/O2", "/EHsc", "/permissive-", "/utf-8",
                        "/I", SIM, *(p for p in programs if p.suffix == ".cpp"), "/Fe:" + str(exe)],
                       cwd=job, env=env, stdout=output, stderr=subprocess.STDOUT, check=True)
    if any(sha(p) != meta["native_sha256"][p.name] for p in inputs):
        raise RuntimeError("native inputs changed during compile")
    return exe


def replay(project: Path, job: Path, dat: Path, exe: Path, pattern: str) -> None:
    # The two observation streams are written independently. Feed only
    # control rows to the native executable, never the result columns.
    with (HERE / "oracle.mjs").open("rb") as js, (job / "errors.log").open("wb") as errors, \
            (job / "native.tsv").open("wb") as native, \
            gzip.open(job / "reference.tsv.gz", "wb", compresslevel=2) as reference, \
            gzip.open(job / "controls.tsv.gz", "wb", compresslevel=2) as controls, \
            subprocess.Popen(["node", "--input-type=module", "-", pattern], cwd=project, stdin=js,
                             stdout=subprocess.PIPE, stderr=errors) as old, \
            subprocess.Popen([exe, dat], cwd=job, stdin=subprocess.PIPE, stdout=native, stderr=errors) as new:
        active = False
        for line in old.stdout:
            if line.startswith(HEADERS):
                active = bool(re.search(pattern, line.split()[1].decode("ascii")))
            if not active:
                continue
            if line.startswith(b"R "):
                reference.write(line[2:])
            elif line.startswith(COMMANDS):
                controls.write(line)
                new.stdin.write(line)
            else:
                raise ValueError(f"unexpected row: {line[:100]!r}")
        new.stdin.close()
        if old.wait() or new.wait():
            raise RuntimeError("replay failed: " + str(job / "errors.log"))


def check(job: Path) -> dict:
    rows, peaks, first = {}, dict.fromkeys(FIELDS + sum(CASE_FIELDS.values(), []), 0.0), {}
    ticks = values = 0
    with gzip.open(job / "reference.tsv.gz", "rt", encoding="ascii") as old, \
            (job / "native.tsv").open(encoding="ascii") as new:
        for a, b in itertools.zip_longest(old, new):
            if a is None or b is None:
                raise ValueError("incomplete output")
            ref, ue = a.split(), b.split()
            fields = CASE_FIELDS.get(ref[0][0], FIELDS)
            if ref[:2] != ue[:2] or len(ref) != 2 + len(fields) or len(ue) != len(ref):
                raise ValueError(f"frame structure mismatch at {ref[:2]} vs {ue[:2]}")
            label, tick = ref[0], int(ref[1])
            stats = rows.setdefault(label, {"ticks": 0, "errors": 0, "max_abs": 0.0})
            if tick != stats["ticks"]:
                raise ValueError("non-contiguous data: " + label)
            stats["ticks"] += 1
            ticks += 1
            values += len(fields)
            for key, x, y in zip(fields, map(float, ref[2:]), map(float, ue[2:]), strict=True):
                error = abs(x - y)
                if not math.isfinite(error):
                    raise ValueError(f"{label} at {tick} {key}: {x} / {y}")
                if error > peaks[key]:
                    peaks[key] = error
                if error > stats["max_abs"]:
                    stats["max_abs"] = error
                if error > EPSILON:
                    stats["errors"] += 1
                    first.setdefault(label, {"tick": tick, "field": key, "reference": x, "native": y})
    if not ticks:
        raise ValueError("no observations")
    return {"cases": len(rows), "ticks": ticks, "observations": values,
            "fields": FIELDS, "schedule_fields": SCHEDULE, "duel_fields": DUEL,
            "patrol_fields": PATROL, "flyby_fields": FLYBY,
            "schema_fields": MATRIX, "active_fields": ACTIVE, "skill_fields": SKILLS,
            "tolerance": EPSILON, "peak_errors": peaks, "first_mismatch": first, "results": rows}


def main() -> int:
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--source", type=Path, default=P.parent / "ASUE/Project")
    cli.add_argument("--legacy-project", type=Path, default=P.parent / "runs/airshift-ue-01/base/Project")
    cli.add_argument("--data", type=Path, default=P / "Content/Flight/ordnance.dat")
    cli.add_argument("--out", type=Path, default=P / "Saved/Restore/20261227/ordnance" /
                     datetime.now().strftime("oracle-%H%M%S-%f"))
    cli.add_argument("--pattern", default=".")
    args = cli.parse_args()
    job = args.out.resolve()
    job.mkdir(parents=True)
    print(job, flush=True)
    meta = verify(args.legacy_project.resolve(), args.source.resolve())
    exe = build(job, args.data.resolve(), meta)
    replay(args.legacy_project.resolve(), job, args.data.resolve(), exe, args.pattern)
    result = check(job)
    result["inputs"] = meta
    result["output_sha256"] = {p.name: sha(p) for p in job.iterdir() if p.is_file()}
    (job / "comparison.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(result["cases"], "cases,", result["ticks"], "ticks,", len(result["first_mismatch"]), "failed")
    for label, details in list(result["first_mismatch"].items())[:8]:
        print(label, details)
    if not result["first_mismatch"]:
        print("PASS absolute peak", max(result["peak_errors"].values()))
    return int(bool(result["first_mismatch"]))


if __name__ == "__main__":
    sys.exit(main())
