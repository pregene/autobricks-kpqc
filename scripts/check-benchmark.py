#!/usr/bin/env python3
"""Validate TC-024 logs before producing TC-011 Markdown statistics."""
from math import isfinite
from pathlib import Path
import statistics
import sys

root = Path(__file__).resolve().parents[1]
profiles = [row.split()[0] for row in (root / "vendor/vectors.txt").read_text().splitlines()]
version = (root / "VERSION").read_text().strip()


def require(ok, detail):
    if not ok:
        raise SystemExit(f"[TC-024][FAIL] {detail}")


def report(filename, series):
    lines = Path(filename).read_text().splitlines()
    require(lines and lines[0] == f"Autobricks KpqC Benchmark {version} (C) 2026 Autobricks, Co.",
            "banner")
    headers, runtime = lines[1].split(" runtime=")
    require(headers == "headers=" + runtime and runtime.startswith("OpenSSL " + series + "."),
            "OpenSSL version")
    require(lines[2] == "samples=1000" and lines[-1] == "result=PASS", "incomplete run")
    data = {}
    summaries = {}
    passed = set()
    for line in lines[3:-1]:
        kind, *fields = line.split()
        values = dict(field.split("=", 1) for field in fields)
        name = values.pop("profile")
        require(name in profiles, name)
        if kind == "functional":
            expected = {"valid_signature", "tampered_signature"} if name.startswith(
                ("AIMer", "HAETAE")) else {"shared_secret_match", "tampered_ciphertext",
                                          "invalid_length"}
            require(name not in passed and values.keys() == expected | {"public_exchange"} and
                    all(item == "PASS" for item in values.values()), name)
            passed.add(name)
        elif kind == "summary":
            key = (name, values.pop("operation"))
            require(key not in summaries and values.pop("count") == "1000", key)
            summaries[key] = values
        elif kind == "sample":
            index = int(values.pop("index"))
            require(len(values) == 3, name)
            for label, number in values.items():
                samples = data.setdefault((name, label.removesuffix("_us")), [])
                value = float(number)
                require(isfinite(value) and value >= 0 and len(samples) + 1 == index, name)
                samples.append(value)
        else:
            require(kind == "size", kind)
    require(len(passed) == 16 and len(data) == 48 and summaries.keys() == data.keys(),
            "coverage")
    print(f"### {runtime}\n")
    print("| Profile | Operation | Min | Median | Mean | p95 | Max |")
    print("| --- | --- | ---: | ---: | ---: | ---: | ---: |")
    for name in profiles:
        ops = ("keygen", "sign", "verify") if name.startswith(("AIMer", "HAETAE")) else (
            "keygen", "encapsulate", "decapsulate")
        slowest = max(ops, key=lambda op: float(summaries[name, op]["mean_us"]))
        for op in ops:
            samples = sorted(data[name, op])
            require(len(samples) == 1000, (name, op))
            expected = [samples[0], statistics.median(samples), statistics.mean(samples),
                        samples[949], samples[-1]]
            values = [summaries[name, op][field + "_us"]
                      for field in ("min", "median", "mean", "p95", "max")]
            # Both the individual samples and the summaries round to 0.01 us.
            require(all(abs(float(v) - e) <= 0.01001 for v, e in zip(values, expected)),
                    (name, op))
            if op == slowest:
                values[2] = "**" + values[2] + "**"
            print("|", " | ".join([name, op] + values), "|")
    print()
    print(f"[TC-024][PASS] {series} samples=16000 summaries=48 functional=16", file=sys.stderr)


if len(sys.argv) != 3:
    raise SystemExit("usage: check-benchmark.py <3.5 log> <3.6 log>")
report(sys.argv[1], "3.5")
report(sys.argv[2], "3.6")
