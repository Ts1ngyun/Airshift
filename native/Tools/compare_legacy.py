"""Re-run the 0.2.1 audit against the current, production Jet.cpp. No UE or saved-game state."""
import csv
from datetime import datetime
import json
import math
from pathlib import Path
import re
import shutil
import subprocess
import sys

from check_core import P, SRC, DATA, msvc, sha

FIXTURES = P / "Tests/LegacyFlight"
KEYS = ("最大位置差m", "最大速度矢量差m每s", "最大姿态差度")
EPS = 1e-7


def read_csv(path):
    with path.open("r", encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def write_csv(path, rows):
    with path.open("x", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, list(rows[0]))
        w.writeheader()
        w.writerows(rows)


def verify(base, mapping):
    for name, expected in mapping.items():
        if sha(base / name) != expected:
            raise ValueError(f"Reference mismatch: {name}")


def main():
    refs = json.loads((FIXTURES / "hashes.json").read_text("utf8"))
    verify(P.parent, refs["inputs"])
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder = P / "Saved/Restore/20261227/flight" / ("audit-" + stamp)
    folder.mkdir(parents=True)
    print(folder, flush=True)
    env = msvc()
    compiler = Path(env["VCToolsInstallDir"]) / "bin/Hostx64/x64/cl.exe"
    node = shutil.which("node")
    if not node:
        raise ValueError("Node is required for the independent ASUE oracle")
    sources = [*SRC.glob("Jet*"), SRC / "AirMath.h", DATA / "curves.dat", Path(__file__).resolve()]
    inputs = {f.relative_to(P).as_posix(): sha(f) for f in sources}
    metadata = dict(msvc=env["VCToolsVersion"], node=subprocess.check_output([node, "-v"], text=True).strip(),
                    epsilon=EPS, inputs=inputs, fixtures_sha256=sha(FIXTURES / "hashes.json"))
    lines = (SRC / "Jet.cpp").read_text("utf-8").splitlines()
    start = next(i for i, line in enumerate(lines, 1) if line.startswith("void Jet::step("))
    end = next(i for i in range(start, len(lines)) if lines[i] == "}") + 1
    (folder / "results").mkdir()
    for name in ("legacy.cjs", "scenarios.py", "probe.cpp", "configured.cpp"):
        shutil.copyfile(FIXTURES / name, folder / name)
    # Only adapt file-format validation and the source-line label in the working copy.
    for name, old, new in (("base.py", "ASCF0004", "ASCF0005"), ("summarize.py", "931-954", f"{start}-{end}")):
        text = (FIXTURES / name).read_text("utf-8")
        if text.count(old) != 1:
            raise ValueError(f"Unexpected fixture format {name}")
        (folder / name).write_text(text.replace(old, new), encoding="utf-8", newline="\n")

    def run(log, args):
        with (folder / log).open("xb") as f:
            subprocess.run(args, cwd=folder, env=env, stdout=f, stderr=subprocess.STDOUT, check=True)

    python = [sys.executable, "-B", "-X", "utf8"]
    run("cases.log", [*python, "scenarios.py"])
    cases = json.loads((folder / "scenarios.json").read_text("utf8"))
    run("reference.log", [node, "legacy.cjs"])
    verify(folder, refs["generated"])
    (folder / "options.txt").write_text("".join(c["opt"] + "\n" for c in cases), encoding="ascii", newline="\n")
    before = read_csv(FIXTURES / "baseline.csv")
    expected = sum(c["n"] for c in cases)
    if len(before) != 65 or expected != 18974 or sum(bool(v["首个差异步"]) for v in before) != 37:
        raise ValueError("Unexpected baseline")
    tables = []
    for probe in ("probe", "configured"):
        run(probe + "-build.log", [compiler, "/nologo", "/utf-8", "/std:c++20", "/W4", "/WX", "/EHsc",
                                  "/O2", "/permissive-", "/DNDEBUG", "/I", SRC, probe + ".cpp", SRC / "Jet.cpp",
                                  "/Fe:" + probe + ".exe"])
        run(probe + "-run.log", [folder / (probe + ".exe")])
        run(probe + "-summary.log", [*python, "summarize.py"])
        table = read_csv(folder / "results/飞行数值对照.csv")
        if not all(math.isfinite(float(row[k])) for row in table for k in KEYS):
            raise ValueError("Non-finite result")
        tables.append(table)
        dest = folder / probe
        dest.mkdir()
        for f in ["native.csv", "land.csv", "results/飞行数值对照.csv", "results/飞行分步观测.csv"]:
            shutil.copyfile(folder / f, dest / Path(f).name)
        print(probe, sum(not row["首个差异步"] for row in table), "/", len(table), flush=True)

    # Extra checks against the unsummarised per-step output. A blank JS RPM
    # means this mode has no engine or rotor model, so no RPM is compared.
    maxima = {}
    count = 0
    for old, new in zip(read_csv(folder / "legacy.csv"), read_csv(folder / "native.csv"), strict=True):
        if (old["id"], old["t"]) != (new["id"], new["t"]):
            raise ValueError("Mismatch of tick identity")
        count += 1
        for key in old.keys() - {"id", "t"}:
            if not old[key] and key == "rpm":
                continue
            err = abs(float(old[key]) - float(new[key]))
            if not math.isfinite(err):
                raise ValueError(f"Nonfinite value {key} at tick {count}")
            maxima[key] = max(maxima.get(key, 0.), err)
    if count != expected:
        raise ValueError("Unexpected tick count")
    diff = []
    for baseline, raw, actual in zip(before, *tables, strict=True):
        for k in ("编号", "旧方案", "模拟步", "条件", "指令及半开步区间"):
            if not baseline[k] == raw[k] == actual[k]:
                raise ValueError(f"Case mismatch {baseline['编号']}/{k}")
        status = "仍有差异" if actual["首个差异步"] else "修复通过" if baseline["首个差异步"] else "保持通过"
        d = {k: baseline[k] for k in ("编号", "机型", "条件", "旧方案", "模拟步", "指令及半开步区间")}
        d["结论"] = status
        for prefix, table in (("整改前", baseline), ("原探针", raw), ("同配置", actual)):
            for k in ("首个差异步", *KEYS):
                d[prefix + k] = table[k]
        diff.append(d)
    changed = [row for row in diff if row["整改前首个差异步"]]
    write_csv(folder / "all65.csv", diff)
    write_csv(folder / "changed37.csv", changed)
    write_csv(folder / "matched28.csv", [row for row in diff if not row["整改前首个差异步"]])
    verify(P, inputs)
    verify(P.parent, refs["inputs"])
    verify(folder, refs["generated"])
    metadata.update(cases=len(cases), ticks=count, max_abs_by_column=maxima,
                    raw_differences=[x["编号"] for x in diff if x["原探针首个差异步"]],
                    configured_differences=[x["编号"] for x in diff if x["同配置首个差异步"]],
                    outputs={x.relative_to(folder).as_posix(): sha(x) for x in folder.rglob("*")
                             if x.is_file() and x.suffix in (".csv", ".txt", ".json", ".exe")})
    (folder / "verification.json").write_text(json.dumps(metadata, ensure_ascii=False, indent=2), encoding="utf8")
    if metadata["configured_differences"] or max(maxima.values()) > EPS:
        raise ValueError((metadata["configured_differences"], maxima))
    print(f"PASS {count} steps, {len(changed)} corrected, {len(diff)-len(changed)} retained.")


if __name__ == "__main__":
    main()
