"""Offline import of the user's Flight 16 static F-45A data. No raw settings."""
import argparse
import hashlib
import json
import math
import zipfile
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "assets/motion/jet-cruise16.json"
SOURCE = "77f3f7d9657f2d3c84fa22ba629a07da978815ee6294edeb6a46d9961ed08e34"
AXES = ["Pitch", "Roll", "Yaw"]


def compact(curve):
    if curve["use"] != "reference_only" or not curve["orders_valid"]:
        raise ValueError(curve["curve_id"])
    rows = []
    for k in curve["keys"]:
        x, y = k["input_value"], k["output_value"]
        if (rows and x <= rows[-1][0]) or k["interp_code"] not in (0, 2) or k["tangent_weight_mode_code"]:
            raise ValueError(curve["curve_id"])
        rows.append([x, y, k["interp_code"], k["arrive_tangent"], k["leave_tangent"]])
    assert len(rows) == curve["key_count"] and all(math.isfinite(a) for row in rows for a in row)
    return rows


def read(source):
    if hashlib.sha256(source.read_bytes()).hexdigest() != SOURCE:
        raise ValueError("Expected the reviewed Airshift-Flight-16-Data.zip")
    with zipfile.ZipFile(source) as z:
        data = json.loads(z.read("Airshift-Flight-16-Data/airshift-data.json"))
    jet = data["vehicles"]["1301007"]
    assert jet["vehicle"]["movement_export"] == "DFMJetMovementComponent"
    lookup = {c["curve_id"]: c for c in jet["blueprint_curves"]}
    settings = {s["name"]: s["value"] for s in jet["blueprint_settings"]}
    fields = {s["field"]: s["raw"] for s in jet["component_fields"]}
    rates = {}
    for key in ["Steering", "Up", "Roll"]:
        r = settings["MovementComp." + key + "InputRate"]
        rates[key] = [r["rise_rate"], r["fall_rate"]]
    names = ["PitchDampingWhenStopPitchInputCurvePC", "PitchAccRatioWithAngularVelocityCurvePC",
             "LiftAccelerationCurvePC", "SpeedUpExtraFOVChangeCurve"]
    for axis in AXES:
        names += [axis + "AccelerationCurvePC", "Normal" + axis + "VelocityDampingCurvePC",
                  axis + "VelocityDampingWithInputCurvePC",
                  f"{axis}DampingWithReverse{axis}AngularVelCurvePC",
                  f"{axis}DampingWithReverse{axis}AngularVelScalarCurvePC"]
        for view in ["TPP", "FPP", "OverShoulderCam"]:
            names.append(view + "MouseInput" + axis + "RatioPC")
    names.extend("SpeedUpCameraShake" + axis + "OffsetCurve" for axis in "XYZ")
    names += ["RpmAccelerationCurvePC", "EngineAccRatioWithVelocityCurvePC",
              "EngineAccRatioWithZAngleCurvePC", "LiftAccRatioWithVelocityCurvePC",
              "LiftAccRatioWithUpVectorCurvePC", "LiftAccRatioWithForwardVectorCurvePC",
              "MouseInputCorrectionCurvePC"]
    names.extend(f"NormalLinearVelocityDampingCurve{axis}PC" for axis in "XYZ")
    for axis in AXES:
        if axis != "Pitch":
            names.append(axis + "AccRatioWithAngularVelocityCurvePC")
        names += [axis + "VelocityDampingWithForwardSpeedCurvePC",
                  "ControlCam" + axis + "InputDeltaAngleCurve"]
    excluded = ("Susp", "OnGround", "StaticFriction", "DynamicFriction")
    assert {k for k in lookup if not k.startswith(excluded)} == set(names)
    assert len(set(names)) == len(names) == 49
    curves = {n: compact(lookup[n]) for n in names}
    # Retain the slot tangents, including the nonlinear spring and shoulder curves.
    camera, speeds = {}, {}
    values = {s["path"]: s["value"] for s in jet["camera_values"]}
    for slot in jet["camera_slots"]:
        if not slot["keys"]:
            continue
        name = slot["path"].split(".")[0]
        assert name.startswith(("Jet", "FPP")) and "Susp" not in name and name not in camera
        rows = []
        for k in slot["keys"]:
            row = [k["x"], k["y"], k["interp"], k["arrive"], k["leave"]]
            if (k["interp"] not in (0, 2) or k["weight_mode"] or not all(map(math.isfinite, row))
                    or (rows and rows[-1][0] >= row[0])):
                raise ValueError(slot["path"])
            rows.append(row)
        camera[name] = rows
        if name.startswith("FPP"):
            speeds[name] = values[name + ".InterpolateSpeed"]
    assert len(camera) == 29
    for n in ("YawRotationOffset", "RollRotationOffset", "PitchRotationOffset",
              "SpringOriginYOffset", "SpringOriginZOffset", "FPPCamPitchRotOffset",
              "FPPCamYawRotOffset", "FPPCamRollRotOffset", "OverShoulderPitchRotationOffset",
              "OverShoulderRollRotationOffset", "OverShoulderYawRotationOffset"):
        speeds[n] = values["Jet" + n + "LerpSpeed"]
    return dict(version=data["version"], runtimeVerified=data["runtime_verified"], vehicle=1301007,
                rates=rates, fields={n: fields[n] for n in (
                    "AngularDampPC", "FollowJetLerpSpeedRoll_TPP", "SpeedUpExtraFOV",
                    "SpeedUpCameraShakeInterpSpeed", "OverShoulderCamFOVLerpSpeed",
                    "LinearDampPC", "MinRpmPC", "MaxRpmPC", "IdleRpmPC", "UpRpmChangeSpeedPC",
                    "SpeedupEngineExtraForce", "HighForwardSpeedSubStepCount")},
                curves=curves, camera=camera, speeds=speeds)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    result = read(args.source)
    raw = json.dumps(result, allow_nan=False, separators=(",", ":")) + "\n"
    if args.check:
        assert OUT.read_text() == raw, "Flight 16 data mismatch"
    else:
        OUT.write_text(raw)
    for group in ("curves", "camera"):
        print(group, len(result[group]), "curves,", sum(map(len, result[group].values())), "keys")
