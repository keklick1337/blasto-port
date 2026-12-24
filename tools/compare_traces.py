#!/usr/bin/env python3
"""Compares a trace of the port (BlastoPC --trace) with one of the original (blasto-oracle run --trace).

    python3 tools/compare_traces.py .tmp/reference/SPORT1/walk.jsonl port.jsonl
    python3 tools/compare_traces.py a.jsonl b.jsonl --keys player.pos camera_pos --from 28 --tolerance 2

Lines are matched by "tick"; ticks inside a loop of the original ("nested") are left out. References (addresses there,
numbers here) are compared only as null or not. Says for every key when it differs first and how often. Traces with
all fields of every actor (load_plan.py --trace, play_level --full) name some fields differently: those are matched, and
what only one of the programs has is left out.
"""
import argparse
import json
import sys

REFERENCES = {"addr", "parent", "camera", "has_own_matrix"}
SKIPPED = {"tick", "nested", "sound"}


def load(path):
    out = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            row = json.loads(line)
            if not row.get("nested"):
                out[row["tick"]] = row
    return out


FULL = "first_script"  # a field that only the traces with everything have
ELEMENTS = {3: "xyz"}
# Numbers that mean something else here, or that nothing reads.
OWN = {"model", "skin_model", "self", "first_script", "first_trigger", "first_message", "update_kind", "shadow", "placement",
       "face_texture_a", "face_texture_b", "face_texture_c", "face_texture_d", "billboards"}


def single_numbers(actor):
    out = {}
    for k, v in actor.items():
        if k in OWN:
            continue
        if isinstance(v, list):
            for i, element in enumerate(v):
                out[f"{k}_{ELEMENTS[len(v)][i] if len(v) in ELEMENTS and not k.startswith('light_color') else i}"] = element
        else:
            out[k] = v
    return out


def flat(row):
    out = {}
    for key, value in row.items():
        if key in SKIPPED:
            continue
        if key == "actors":
            out["actors.count"] = len(value)
            out["actors.names"] = [a["name"] for a in value]
            for i, actor in enumerate(value):
                full = FULL in actor
                for k, v in (single_numbers(actor) if full else actor).items():
                    out[f"actors[{i}:{actor['name']}].{k}"] = v
        elif key == "levels":
            out["levels.count"] = len(value)
            for i, level in enumerate(value):
                for k, v in level.items():
                    out[f"levels[{i}].{k}"] = v
        elif isinstance(value, dict):
            for k, v in value.items():
                out[f"{key}.{k}"] = v
        else:
            out[key] = value
    return {k: bool(v) if k.rsplit(".", 1)[-1] in REFERENCES or k.endswith("_triangle") else v for k, v in out.items()}


def same(a, b, tolerance):
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(same(x, y, tolerance) for x, y in zip(a, b))
    if isinstance(a, int) and isinstance(b, int):
        if 0x80010000 <= a & 0xFFFFFFFF < 0x80200000:
            return b != 0
        return abs(a - b) <= tolerance
    return a == b


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("original")
    p.add_argument("port")
    p.add_argument("--keys", nargs="*", help="only keys that begin with one of these")
    p.add_argument("--skip", nargs="*", default=[], help="not the keys that end with one of these")
    p.add_argument("--from", dest="first", type=int, default=0, help="first tick")
    p.add_argument("--to", type=int, default=1 << 30, help="last tick")
    p.add_argument("--tolerance", type=int, default=0, help="allowed difference of numbers")
    p.add_argument("--limit", type=int, default=40, help="keys to print")
    o = p.parse_args()

    a, b = load(o.original), load(o.port)
    ticks = [t for t in sorted(a.keys() & b.keys()) if o.first <= t <= o.to]
    if not ticks:
        sys.exit("no common ticks")
    differences = {}
    full = any(FULL in actor for actor in a[ticks[0]].get("actors", []) + a[ticks[-1]].get("actors", []))
    for t in ticks:
        x, y = flat(a[t]), flat(b[t])
        for key in x.keys() | y.keys():
            if o.keys and not any(key.startswith(k) for k in o.keys):
                continue
            if any(key.endswith(k) for k in o.skip):
                continue
            if full and (key not in x or key not in y):
                continue
            if key not in x or key not in y or not same(x[key], y[key], o.tolerance):
                entry = differences.setdefault(key, [t, x.get(key, "-"), y.get(key, "-"), 0])
                entry[3] += 1
    print(f"{len(ticks)} ticks compared, {ticks[0]}..{ticks[-1]}")
    for key, (t, x, y, n) in sorted(differences.items(), key=lambda d: (d[1][0], d[0]))[: o.limit]:
        print(f"  {key}: first at {t} ({str(x)[:70]} -> {str(y)[:70]}), {n} ticks")
    if len(differences) > o.limit:
        print(f"  ... {len(differences) - o.limit} more keys")
    if not differences:
        print("  equal")
    sys.exit(1 if differences else 0)


if __name__ == "__main__":
    main()
