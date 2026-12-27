#!/usr/bin/env python3
"""Validate CTest discovery metadata, single-case reproduction, and batch consistency.

Stdlib only; intentionally avoids SQLite, caching, or release gating.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

ID_RE = re.compile(
    r"^(?P<module>[A-Za-z][A-Za-z0-9]*)"
    r"\.(?P<suite>[A-Za-z][A-Za-z0-9]*)"
    r"\.(?P<case>[A-Za-z][A-Za-z0-9]*)"
    r"(?:/(?P<instance>[A-Za-z][A-Za-z0-9]*))?$"
)


def _normalize_path(value: str) -> str:
    return os.path.normcase(os.path.normpath(value))


def _props_map(test_entry: dict[str, Any]) -> dict[str, Any]:
    return {p["name"]: p["value"] for p in test_entry.get("properties", [])}


def _extract_gtest_filter(command: list[str]) -> str | None:
    for arg in command[1:]:
        if arg.startswith("--gtest_filter="):
            return arg[len("--gtest_filter=") :]
    return None


def _run_ctest_show_json(preset: str) -> dict[str, Any]:
    proc = subprocess.run(
        ["ctest", "--preset", preset, "--show-only=json-v1"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"ctest --preset {preset} --show-only=json-v1 failed (rc={proc.returncode}):\n"
            f"{proc.stdout}\n{proc.stderr}"
        )
    return json.loads(proc.stdout)


def build_registry(
    build_dir: Path, preset: str, config: str
) -> tuple[dict[str, Any], list[str]]:
    errors: list[str] = []
    manifest_path = build_dir / f"test-targets-{config}.json"
    if not manifest_path.is_file():
        return {}, [f"Missing target manifest: {manifest_path}"]

    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    ctest_data = _run_ctest_show_json(preset)
    ctest_tests = ctest_data.get("tests", [])

    if not ctest_tests:
        errors.append("CTest discovery returned zero tests.")
        return {}, errors

    gtest_targets_by_exe: dict[str, dict[str, Any]] = {}
    direct_by_id: dict[str, dict[str, Any]] = {}
    gtest_match_counts: dict[str, int] = {}
    direct_match_counts: dict[str, int] = {}

    for entry in manifest.get("entries", []):
        kind = entry.get("kind")
        if kind == "gtest_target":
            exe_key = _normalize_path(entry["executable"])
            if exe_key in gtest_targets_by_exe:
                errors.append(f"Duplicate gtest_target executable in manifest: {entry['executable']}")
            gtest_targets_by_exe[exe_key] = entry
            gtest_match_counts[entry["target"]] = 0
        elif kind == "direct":
            entry_id = entry["id"]
            if entry_id in direct_by_id:
                errors.append(f"Duplicate direct test id in manifest: {entry_id}")
            direct_by_id[entry_id] = entry
            direct_match_counts[entry_id] = 0
        else:
            errors.append(f"Unknown manifest entry kind: {kind!r}")

    records: list[dict[str, Any]] = []
    seen_ids: set[str] = set()
    seen_ctest_names: set[str] = set()
    seen_target_filters: set[tuple[str, str]] = set()

    for test_entry in ctest_tests:
        ctest_name = test_entry.get("name", "")
        command = test_entry.get("command", [])
        if not ctest_name or not command:
            errors.append(f"Malformed CTest entry: {test_entry!r}")
            continue

        if ctest_name in seen_ctest_names:
            errors.append(f"Duplicate CTest name: {ctest_name}")
        seen_ctest_names.add(ctest_name)

        match = ID_RE.match(ctest_name)
        if not match:
            errors.append(f"ID does not match Module.Suite.Case[/Instance]: {ctest_name}")
            continue

        module = match.group("module")
        suite = match.group("suite")
        case = match.group("case")
        instance = match.group("instance")

        if ctest_name in seen_ids:
            errors.append(f"Duplicate test ID detected: {ctest_name}")
        seen_ids.add(ctest_name)

        props = _props_map(test_entry)
        labels = props.get("LABELS", [])
        if not isinstance(labels, list) or len(labels) != 2 or any(";" in lbl for lbl in labels):
            errors.append(f"{ctest_name}: expected 2 separate LABELS without ';', got {labels!r}")

        exe = command[0]
        exe_key = _normalize_path(exe)
        working_dir = props.get("WORKING_DIRECTORY")
        gtest_filter = _extract_gtest_filter(command)

        if ctest_name in direct_by_id:
            meta = direct_by_id[ctest_name]
            direct_match_counts[ctest_name] += 1
            if gtest_filter is not None:
                errors.append(f"{ctest_name}: direct demo entry must not have --gtest_filter")
            if module != meta["module"]:
                errors.append(f"{ctest_name}: module mismatch ({module} vs {meta['module']})")
            level = meta["level"]
            if set(labels) != {module, level}:
                errors.append(f"{ctest_name}: LABELS {labels!r} != {{{module}, {level}}}")
            records.append(
                {
                    "id": ctest_name,
                    "module": module,
                    "level": level,
                    "suite": meta.get("suite", suite),
                    "case": meta.get("case", case),
                    "instance": instance,
                    "target": meta["target"],
                    "attributes": meta.get("attributes", {}),
                    "ctest_name": ctest_name,
                    "gtest_filter": None,
                    "executable": exe,
                    "args": command[1:],
                    "working_directory": working_dir or meta.get("working_directory"),
                    "timeout": meta.get("timeout"),
                }
            )
        elif exe_key in gtest_targets_by_exe:
            meta = gtest_targets_by_exe[exe_key]
            gtest_match_counts[meta["target"]] += 1
            if not gtest_filter:
                errors.append(f"{ctest_name}: GTest entry missing --gtest_filter")
            else:
                if ":" in gtest_filter:
                    errors.append(f"{ctest_name}: batch/multi filter registered in CTest: {gtest_filter}")
                tf_key = (meta["target"], gtest_filter)
                if tf_key in seen_target_filters:
                    errors.append(f"{ctest_name}: duplicate target+gtest_filter {tf_key}")
                seen_target_filters.add(tf_key)
            if module != meta["module"]:
                errors.append(f"{ctest_name}: module prefix {module} != target module {meta['module']}")
            level = meta["level"]
            if set(labels) != {module, level}:
                errors.append(f"{ctest_name}: LABELS {labels!r} != {{{module}, {level}}}")
            records.append(
                {
                    "id": ctest_name,
                    "module": module,
                    "level": level,
                    "suite": suite,
                    "case": case,
                    "instance": instance,
                    "target": meta["target"],
                    "attributes": meta.get("attributes", {}),
                    "ctest_name": ctest_name,
                    "gtest_filter": gtest_filter,
                    "executable": exe,
                    "args": command[1:],
                    "working_directory": working_dir or meta.get("working_directory"),
                    "timeout": meta.get("timeout"),
                }
            )
        else:
            errors.append(f"{ctest_name}: executable {exe} not found in manifest {manifest_path}")

    for target, count in gtest_match_counts.items():
        if count == 0:
            errors.append(f"GTest target {target} produced zero CTest entries")
    for entry_id, count in direct_match_counts.items():
        if count != 1:
            errors.append(f"Direct entry {entry_id} matched {count} CTest entries (expected 1)")

    records.sort(key=lambda r: r["id"])
    registry = {
        "schema_version": 1,
        "preset": preset,
        "config": config,
        "count": len(records),
        "tests": records,
    }
    return registry, errors


def verify_single_case(preset: str, test_id: str) -> dict[str, Any]:
    pattern = f"^{re.escape(test_id)}$"
    proc = subprocess.run(
        ["ctest", "--preset", preset, "-R", pattern, "--output-on-failure"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    passed = proc.returncode == 0 and "100% tests passed out of 1" in proc.stdout
    return {
        "id": test_id,
        "pattern": pattern,
        "returncode": proc.returncode,
        "passed": passed,
        "stdout": proc.stdout,
        "stderr": proc.stderr,
    }


def _parse_gtest_json_outcomes(data: dict[str, Any]) -> tuple[dict[str, str], list[str]]:
    outcomes: dict[str, str] = {}
    errors: list[str] = []
    for suite in data.get("testsuites", []):
        suite_name = suite["name"]
        for case in suite.get("testsuite", []):
            full_name = f"{suite_name}.{case['name']}"
            if full_name in outcomes:
                errors.append(f"Duplicate GoogleTest output entry: {full_name}")
            status = case.get("status")
            result = case.get("result")
            if status != "RUN" or result != "COMPLETED":
                outcomes[full_name] = f"SKIPPED({status}/{result})"
            elif case.get("failures"):
                outcomes[full_name] = "FAILED"
            else:
                outcomes[full_name] = "PASSED"
    return outcomes, errors


def verify_batch_target(
    preset: str, target: str, records: list[dict[str, Any]]
) -> dict[str, Any]:
    target_records = [r for r in records if r["target"] == target and r["gtest_filter"] is not None]
    if len(target_records) < 2:
        raise RuntimeError(f"Target {target} has fewer than 2 GTest instances ({len(target_records)}).")

    expected_filters = {r["gtest_filter"]: r["id"] for r in target_records}
    isolated_outcomes: dict[str, str] = {}
    errors: list[str] = []

    for rec in target_records:
        res = verify_single_case(preset, rec["id"])
        isolated_outcomes[rec["gtest_filter"]] = "PASSED" if res["passed"] else "FAILED"
        if not res["passed"]:
            errors.append(f"Isolated run failed for {rec['id']} (rc={res['returncode']})")

    exe = target_records[0]["executable"]
    working_dir = target_records[0]["working_directory"]
    combined_filter = ":".join(r["gtest_filter"] for r in target_records)

    with tempfile.NamedTemporaryFile(suffix=".json", delete=False) as tmp:
        tmp_path = Path(tmp.name)
    try:
        proc = subprocess.run(
            [
                exe,
                f"--gtest_filter={combined_filter}",
                f"--gtest_output=json:{tmp_path}",
            ],
            cwd=working_dir,
            capture_output=True,
            text=True,
            encoding="utf-8",
            check=False,
        )
        if proc.returncode != 0:
            errors.append(f"Batch process exited with {proc.returncode} for {target}")
        if not tmp_path.is_file():
            errors.append(f"Batch GoogleTest JSON output missing for {target}")
            batch_outcomes: dict[str, str] = {}
        else:
            batch_json = json.loads(tmp_path.read_text(encoding="utf-8"))
            batch_outcomes, parse_errors = _parse_gtest_json_outcomes(batch_json)
            errors.extend(parse_errors)
    finally:
        if tmp_path.exists():
            tmp_path.unlink()

    selected_set = set(expected_filters.keys())
    isolated_set = set(isolated_outcomes.keys())
    batch_set = set(batch_outcomes.keys())

    if selected_set != isolated_set:
        errors.append(f"Isolated set mismatch: {sorted(selected_set ^ isolated_set)}")
    if selected_set != batch_set:
        errors.append(f"Batch set mismatch: {sorted(selected_set ^ batch_set)}")

    for filt in sorted(selected_set):
        iso = isolated_outcomes.get(filt)
        bat = batch_outcomes.get(filt)
        if iso != bat or iso != "PASSED":
            errors.append(f"Outcome mismatch for {expected_filters[filt]} ({filt}): isolated={iso} batch={bat}")

    return {
        "target": target,
        "count": len(target_records),
        "selected": sorted(expected_filters.values()),
        "batch_outcomes": {expected_filters[k]: v for k, v in sorted(batch_outcomes.items()) if k in expected_filters},
        "isolated_outcomes": {expected_filters[k]: v for k, v in sorted(isolated_outcomes.items())},
        "passed": len(errors) == 0,
        "errors": errors,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify CTest registry and batch consistency.")
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--preset", required=True)
    parser.add_argument("--config", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--verify-single", action="append", default=[])
    parser.add_argument("--verify-batch", action="append", default=[])
    parser.add_argument("--verify-all-batches", action="store_true")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()

    registry, errors = build_registry(args.build_dir, args.preset, args.config)
    if errors:
        print("REGISTRY VALIDATION FAILED:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(registry, indent=2) + "\n", encoding="utf-8")
    print(f"Registry OK: {registry['count']} instances written to {args.output}")

    report: dict[str, Any] = {
        "preset": args.preset,
        "config": args.config,
        "registry_count": registry["count"],
        "single_checks": [],
        "batch_checks": [],
    }
    overall_ok = True

    for test_id in args.verify_single:
        res = verify_single_case(args.preset, test_id)
        report["single_checks"].append(
            {"id": res["id"], "pattern": res["pattern"], "returncode": res["returncode"], "passed": res["passed"]}
        )
        print(f"Single {test_id}: {'PASS' if res['passed'] else 'FAIL'} (rc={res['returncode']})")
        if not res["passed"]:
            overall_ok = False
            print(res["stdout"], file=sys.stderr)
            print(res["stderr"], file=sys.stderr)

    batch_targets = list(args.verify_batch)
    if args.verify_all_batches:
        counts: dict[str, int] = {}
        for rec in registry["tests"]:
            if rec["gtest_filter"] is not None:
                counts[rec["target"]] = counts.get(rec["target"], 0) + 1
        batch_targets = sorted(t for t, c in counts.items() if c >= 2)

    for target in batch_targets:
        res = verify_batch_target(args.preset, target, registry["tests"])
        report["batch_checks"].append(res)
        print(f"Batch {target} ({res['count']} instances): {'PASS' if res['passed'] else 'FAIL'}")
        if not res["passed"]:
            overall_ok = False
            for err in res["errors"]:
                print(f"  - {err}", file=sys.stderr)

    if args.report is not None:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    return 0 if overall_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
