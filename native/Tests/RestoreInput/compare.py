"""Read-only ASUE 2.1.3 input comparison. No editor, browser data or network access."""
import argparse
import csv
import hashlib
import json
import math
import subprocess
import sys
from collections import Counter
from datetime import datetime
from pathlib import Path

HERE = Path(__file__).resolve().parent
P = HERE.parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(P / "Tools"))
from check_core import msvc  # Same Visual Studio installation and toolset as native tests.

FLIGHT = P / "Content/Flight"
SIM = P / "Source/Airshift/Sim"
TOLERANCE = 1e-12
STATE_TOLERANCE = 1e-8
STATE_FIELDS = ("x y z vx vy vz noseX noseY noseZ upX upY upZ pitchRate rollRate yawRate "
                "vertical blend throttle boost heat pilot zoom lookYaw lookPitch rear").split()
GROUPS = {
    "O": "empty pilot profile per aircraft",
    "A": "five flight feel presets per aircraft",
    "V": "altered profile.dat fixtures",
    "M": "resolved layouts including 04 A and B",
    "K": "physical code to action bitset",
    "R": "rebind and dual-slot conflict handling",
    "P": "controller, keyboard precedence and rearming",
    "T": "timestamped inputs at 120 Hz",
}


def sha(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def dump(target, data):
    target.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf8")


def sources(asue, project):
    # The dependency-bearing copy is only a runtime for the original modules.
    # Refuse the comparison if any source or motion data differs.
    original = asue / "Project"
    result = {}
    for directory in ("src", "assets/motion"):
        for file in sorted((original / directory).rglob("*")):
            if file.is_file():
                rel = file.relative_to(original)
                digest = sha(file)
                if digest != sha(project / rel):
                    raise ValueError(f"ASUE reference mismatch at {rel}")
                result["ASUE/Project/" + rel.as_posix()] = digest
    manifest = original / "package.json"
    required = json.loads(manifest.read_text(encoding="utf8"))["dependencies"]["three"]
    actual = json.loads((project / "node_modules/three/package.json").read_text(encoding="utf8"))["version"]
    if required != actual:
        raise ValueError(f"Expected three {required}, found {actual}")
    result["ASUE/Project/package.json"] = sha(manifest)
    result["ASUE/Ready/Flight/Practice.json"] = sha(asue / "Ready/Flight/Practice.json")
    native = [SIM / name for name in ("Controls.cpp", "Controls.h", "Settings.cpp", "Settings.h", "Jet.h",
                                      "Jet.cpp", "JetCamera.inl", "JetCameraState.h", "AirMath.h", "Ordnance.h", "WeaponFeel.h", "Loadout.h")]
    other = [HERE / "OriginalInput.mjs", HERE / "InputReference.cpp", HERE / "compare.py",
             HERE / "InputFlight.mjs", HERE / "InputFlight.cpp", P / "Tests/TestSettings.cpp",
             FLIGHT / "keys.dat", FLIGHT / "profile.dat", FLIGHT / "curves.dat", P / "Tools/check_core.py"]
    for file in native + other:
        result[file.relative_to(P).as_posix()] = sha(file)
    return result, actual


def run_command(args, folder, name, env):
    with (folder / name).open("wb") as log:
        subprocess.run(list(map(str, args)), cwd=folder, env=env, stdout=log,
                       stderr=subprocess.STDOUT, check=True)


def compare(folder):
    totals, failures, max_error = Counter(), Counter(), Counter()
    with ((folder / "cases.txt").open(encoding="ascii") as cases,
          (folder / "expected.txt").open(encoding="ascii") as expected,
          (folder / "native.txt").open(encoding="ascii") as actual,
          (folder / "delta.csv").open("w", newline="", encoding="utf8") as diff):
        writer = csv.writer(diff)
        writer.writerow(["group", "case", "zero_based_column", "js", "native", "absolute_error", "input"])
        for case, want, got in zip(cases, expected, actual, strict=True):
            key, index, *params = case.split()
            group, sample, *js = want.split()
            other, number, *native = got.split()
            if (key, index) != (group, sample) or (key, index) != (other, number) or len(js) != len(native):
                raise ValueError(f"Input and result row mismatch for {key} {index}")
            totals[key] += 1
            if js == native:
                continue
            failed = False
            for col, (x, y) in enumerate(zip(js, native, strict=True)):
                if x == y:
                    continue
                delta = abs(float(x) - float(y))
                max_error[key] = max(max_error[key], delta)
                if delta > TOLERANCE or not math.isfinite(delta):
                    failed = True
                    writer.writerow([key, index, col, x, y, delta, " ".join(params)])
            failures[key] += int(failed)
    meta = json.loads((folder / "js-meta.json").read_text(encoding="utf8"))
    if totals.total() != meta["counter"] or set(totals) != set(GROUPS):
        raise ValueError("An expected comparison group or result row is missing.")
    return dict(total=totals.total(), failed=failures.total(), absolute_tolerance=TOLERANCE,
                groups={key: dict(description=description, count=totals[key], failed=failures[key],
                                   max_absolute_error=max_error[key]) for key, description in GROUPS.items()})


def trajectories(folder, clock):
    labels = json.loads((folder / f"labels-{clock}.json").read_text(encoding="utf8"))
    records = {label: dict(samples=0, first_difference=None, max_absolute_error=0, peak_field="", peak_tick=None)
               for label in labels}
    with ((folder / f"path-{clock}.txt").open(encoding="ascii") as reference,
          (folder / "path-native.txt").open(encoding="ascii") as native,
          (folder / f"path-{clock}-delta.csv").open("w", newline="", encoding="utf8") as diff):
        writer = csv.writer(diff)
        writer.writerow(["case", "tick", "field", "js", "native", "absolute_error"])
        for line, actual in zip(reference, native, strict=True):
            js, cpp = line.split(), actual.split()
            if js[:2] != cpp[:2]:
                raise ValueError("Flight step mismatch")
            label, tick = labels[int(js[0])], int(js[1])
            item = records[label]
            item["samples"] += 1
            if tick != item["samples"]:
                raise ValueError("Non-contiguous flight steps")
            for field, left, right in zip(STATE_FIELDS, js[2:], cpp[2:], strict=True):
                error = abs(float(left) - float(right))
                if not math.isfinite(error):
                    raise ValueError(f"Nonfinite state in {label} at {tick}")
                if error > item["max_absolute_error"]:
                    item.update(max_absolute_error=error, peak_field=field, peak_tick=tick)
                if error > STATE_TOLERANCE:
                    if item["first_difference"] is None:
                        item["first_difference"] = tick
                    writer.writerow([label, tick, field, left, right, error])
    if len(records) != 48 or any(row["samples"] != 192 for row in records.values()):
        raise ValueError("An integrated flight trace was incomplete")
    mismatches = [label for label, row in records.items() if row["first_difference"] is not None]
    raw_step = json.loads((folder / f"dt-{clock}.json").read_text(encoding="utf8"))
    return dict(cases=len(records), steps=sum(row["samples"] for row in records.values()), fields=len(STATE_FIELDS),
                absolute_tolerance=STATE_TOLERANCE, failed=len(mismatches), mismatches=mismatches,
                js_step_seconds=[1 / 120] if clock == "fixed" else raw_step,
                max_absolute_error=max(row["max_absolute_error"] for row in records.values()), results=records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--asue", type=Path, default=P.parent / "ASUE", help="Unmodified ASUE handoff folder")
    parser.add_argument("--project", type=Path, help="Local ASUE Project with its declared three dependency")
    parser.add_argument("--strict-browser", action="store_true",
                        help="Also return a failure code for any difference caused by browser clock rounding")
    args = parser.parse_args()
    asue = args.asue.resolve()
    project = args.project.resolve() if args.project else asue / "Project"
    if not args.project and not (project / "node_modules/three/package.json").is_file():
        project = P.parent / "runs/airshift-ue-01/base/Project"
    inputs, three = sources(asue, project)
    now = datetime.now()
    folder = P / "Saved/Restore" / now.strftime("%Y%m%d") / "input" / now.strftime("compare-%H%M%S-%f")
    folder.mkdir(parents=True)
    print(folder, flush=True)
    env = msvc()
    env["TEMP"] = env["TMP"] = str(folder)
    compiler = Path(env["VCToolsInstallDir"]) / "bin/Hostx64/x64/cl.exe"
    node = subprocess.check_output(["node", "--version"], encoding="ascii").strip()
    dump(folder / "inputs.json", dict(node=node, three=three, python=sys.version,
                                      msvc=env["VCToolsVersion"], sources=inputs))
    run_command(["node", HERE / "OriginalInput.mjs", folder, project, asue, FLIGHT], folder, "js.log", env)
    for clock in ("fixed", "browser"):
        run_command(["node", HERE / "InputFlight.mjs", folder, project, clock], folder, f"js-{clock}.log", env)
    for filename, extension in (("events", "txt"), ("labels", "json")):
        if sha(folder / f"{filename}-fixed.{extension}") != sha(folder / f"{filename}-browser.{extension}"):
            raise ValueError("Physical event streams differ between clock runs")
    flags = [compiler, "/nologo", "/std:c++20", "/W4", "/WX", "/O2", "/EHsc", "/permissive-", "/utf-8",
             "/I", SIM]
    run_command([*flags, "/c", SIM / "Controls.cpp", SIM / "Settings.cpp", SIM / "Jet.cpp"],
                folder, "compile.log", env)
    for source in (P / "Tests/TestSettings.cpp", HERE / "InputReference.cpp", HERE / "InputFlight.cpp"):
        binary = folder / (source.stem + ".exe")
        run_command([*flags, source, "Controls.obj", "Settings.obj", "Jet.obj", "/Fe:" + str(binary)],
                    folder, source.stem + "-build.log", env)
        target = folder / "temp.cfg" if source.stem == "TestSettings" else folder
        run_command([binary, FLIGHT, target], folder, source.stem + ".log", env)
        print((folder / (source.stem + ".log")).read_text(encoding="utf8").strip())
    result = compare(folder)
    result["trajectories"] = {}
    for clock in ("fixed", "browser"):
        stats = trajectories(folder, clock)
        result["trajectories"][clock] = stats
        print(clock, stats["cases"], "trajectories,", stats["failed"], "differences", stats["mismatches"])
    with (folder / "flight.csv").open("w", encoding="utf8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["case", "clock", "steps", "first_difference", "peak_field", "peak_tick", "max_error"])
        for clock, stats in result["trajectories"].items():
            for label, entry in stats["results"].items():
                writer.writerow([label, clock, entry["samples"], entry["first_difference"], entry["peak_field"],
                                 entry["peak_tick"], entry["max_absolute_error"]])
    hashes = ("cases.txt", "expected.txt", "native.txt", "delta.csv", "events-fixed.txt", "events-browser.txt",
              "path-fixed.txt", "path-browser.txt", "path-native.txt", "path-fixed-delta.csv",
              "path-browser-delta.csv", "flight.csv", "TestSettings.log", "InputFlight.log")
    result["sha256"] = {name: sha(folder / name) for name in hashes}
    dump(folder / "report.json", result)
    print(json.dumps(result["groups"], indent=2))
    print(f"{result['total']} cases, {result['failed']} failures")
    if result["failed"] or result["trajectories"]["fixed"]["failed"]:
        raise SystemExit(1)
    if args.strict_browser and result["trajectories"]["browser"]["failed"]:
        raise SystemExit(2)


if __name__ == "__main__":
    main()
