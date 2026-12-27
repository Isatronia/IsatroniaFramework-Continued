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
from typing import Any, Callable

ID_RE = re.compile(
    r"^(?P<module>[A-Za-z][A-Za-z0-9]*)"
    r"\.(?P<suite>[A-Za-z][A-Za-z0-9]*)"
    r"\.(?P<case>[A-Za-z][A-Za-z0-9]*)"
    r"(?:/(?P<instance>[A-Za-z][A-Za-z0-9]*))?$"
)

SKIP_MARKERS = (
    "***Skipped",
    "(Skipped)",
    "(Not Run)",
    "The following tests did not run:",
    "No tests were found!!!",
)


def _normalize_path(value: str | None) -> str:
    if value is None:
        return ""
    return os.path.normcase(os.path.normpath(value))


def _props_map(test_entry: dict[str, Any]) -> dict[str, Any]:
    return {p["name"]: p["value"] for p in test_entry.get("properties", [])}


def _extract_gtest_filter(command: list[str]) -> str | None:
    for arg in command[1:]:
        if arg.startswith("--gtest_filter="):
            return arg[len("--gtest_filter=") :]
    return None


def _parse_gtest_list_tests(stdout: str) -> list[str]:
    results: list[str] = []
    current_suite: str | None = None
    for raw_line in stdout.splitlines():
        line = raw_line.split("#", 1)[0].rstrip()
        if not line:
            continue
        if not raw_line[0].isspace():
            if line.endswith("."):
                current_suite = line[:-1]
            else:
                current_suite = None
        elif current_suite is not None:
            case_name = line.strip()
            if case_name:
                results.append(f"{current_suite}.{case_name}")
    return results


def _run_gtest_list_tests(executable: str, working_dir: str | None) -> list[str]:
    proc = subprocess.run(
        [executable, "--gtest_list_tests"],
        cwd=working_dir or None,
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"{executable} --gtest_list_tests failed (rc={proc.returncode}):\n"
            f"{proc.stdout}\n{proc.stderr}"
        )
    return _parse_gtest_list_tests(proc.stdout)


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
    build_dir: Path,
    preset: str,
    config: str,
    *,
    ctest_data: dict[str, Any] | None = None,
    list_tests_fn: Callable[[str, str | None], list[str]] | None = None,
) -> tuple[dict[str, Any], list[str]]:
    errors: list[str] = []
    manifest_path = build_dir / f"test-targets-{config}.json"
    if not manifest_path.is_file():
        return {}, [f"Missing target manifest: {manifest_path}"]

    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest_config = manifest.get("config")
    if manifest_config != config:
        errors.append(f"Manifest config mismatch: expected {config!r}, got {manifest_config!r}")

    if ctest_data is None:
        ctest_data = _run_ctest_show_json(preset)
    if list_tests_fn is None:
        list_tests_fn = _run_gtest_list_tests

    ctest_tests = ctest_data.get("tests", [])
    if not ctest_tests:
        errors.append("CTest discovery returned zero tests.")
        return {}, errors

    gtest_targets_by_exe: dict[str, dict[str, Any]] = {}
    direct_by_id: dict[str, dict[str, Any]] = {}
    gtest_match_counts: dict[str, int] = {}
    direct_match_counts: dict[str, int] = {}
    gtest_listed_filters: dict[str, set[str]] = {}
    enumerated_id_owner: dict[str, str] = {}

    for entry in manifest.get("entries", []):
        kind = entry.get("kind")
        if kind == "gtest_target":
            exe_key = _normalize_path(entry["executable"])
            if exe_key in gtest_targets_by_exe:
                errors.append(f"Duplicate gtest_target executable in manifest: {entry['executable']}")
            gtest_targets_by_exe[exe_key] = entry
            target_name = entry["target"]
            gtest_match_counts[target_name] = 0
            try:
                listed = list_tests_fn(entry["executable"], entry.get("working_directory"))
            except Exception as exc:
                errors.append(f"Failed to list tests for {target_name}: {exc}")
                listed = []
            seen_local: set[str] = set()
            for filt in listed:
                if filt in seen_local:
                    errors.append(f"Duplicate test in {target_name} --gtest_list_tests: {filt}")
                seen_local.add(filt)
                full_id = f"{entry['module']}.{filt}"
                if full_id in enumerated_id_owner:
                    errors.append(
                        f"Cross-target/cross-level duplicate ID '{full_id}' in "
                        f"{enumerated_id_owner[full_id]} and {target_name}"
                    )
                else:
                    enumerated_id_owner[full_id] = target_name
            gtest_listed_filters[target_name] = seen_local
        elif kind == "direct":
            entry_id = entry["id"]
            if entry_id in direct_by_id:
                errors.append(f"Duplicate direct test id in manifest: {entry_id}")
            direct_by_id[entry_id] = entry
            direct_match_counts[entry_id] = 0
            if entry_id in enumerated_id_owner:
                errors.append(
                    f"Cross-target duplicate ID '{entry_id}' between "
                    f"{enumerated_id_owner[entry_id]} and direct entry {entry_id}"
                )
            else:
                enumerated_id_owner[entry_id] = entry_id
        else:
            errors.append(f"Unknown manifest entry kind: {kind!r}")

    records: list[dict[str, Any]] = []
    seen_ctest_names: set[str] = set()
    seen_target_filters: set[tuple[str, str]] = set()
    discovered_filters_by_target: dict[str, set[str]] = {
        name: set() for name in gtest_match_counts
    }

    for test_entry in ctest_tests:
        ctest_name = test_entry.get("name", "")
        command = test_entry.get("command", [])
        if not ctest_name or not command:
            errors.append(f"Malformed CTest entry: {test_entry!r}")
            continue

        entry_config = test_entry.get("config")
        if entry_config is not None and entry_config != config:
            errors.append(
                f"{ctest_name}: CTest entry config {entry_config!r} != expected {config!r}"
            )

        if ctest_name in seen_ctest_names:
            errors.append(f"Duplicate CTest name: {ctest_name}")
            continue
        seen_ctest_names.add(ctest_name)

        match = ID_RE.match(ctest_name)
        if not match:
            errors.append(f"ID does not match Module.Suite.Case[/Instance]: {ctest_name}")
            continue

        module = match.group("module")
        suite = match.group("suite")
        case = match.group("case")
        instance = match.group("instance")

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
            if _normalize_path(exe) != _normalize_path(meta["executable"]):
                errors.append(
                    f"{ctest_name}: direct executable mismatch ({exe!r} vs {meta['executable']!r})"
                )
            if command[1:] != meta.get("args", []):
                errors.append(
                    f"{ctest_name}: direct args mismatch ({command[1:]!r} vs {meta.get('args', [])!r})"
                )
            if working_dir and meta.get("working_directory"):
                if _normalize_path(working_dir) != _normalize_path(meta["working_directory"]):
                    errors.append(
                        f"{ctest_name}: direct working_directory mismatch "
                        f"({working_dir!r} vs {meta['working_directory']!r})"
                    )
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
            target_name = meta["target"]
            gtest_match_counts[target_name] += 1
            expected_filter = f"{suite}.{case}" + (f"/{instance}" if instance else "")
            if not gtest_filter:
                errors.append(f"{ctest_name}: GTest entry missing --gtest_filter")
            else:
                if gtest_filter != expected_filter:
                    errors.append(
                        f"{ctest_name}: gtest_filter {gtest_filter!r} != expected {expected_filter!r}"
                    )
                tf_key = (target_name, gtest_filter)
                if tf_key in seen_target_filters:
                    errors.append(f"{ctest_name}: duplicate target+gtest_filter {tf_key}")
                seen_target_filters.add(tf_key)
                discovered_filters_by_target[target_name].add(gtest_filter)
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
                    "target": target_name,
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
        listed_set = gtest_listed_filters.get(target, set())
        discovered_set = discovered_filters_by_target.get(target, set())
        missing_in_ctest = sorted(listed_set - discovered_set)
        if missing_in_ctest:
            errors.append(
                f"Target {target} tests missing from CTest discovery: {missing_in_ctest}"
            )
        extra_in_ctest = sorted(discovered_set - listed_set)
        if extra_in_ctest and listed_set:
            errors.append(
                f"Target {target} CTest entries absent from --gtest_list_tests: {extra_in_ctest}"
            )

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


def classify_ctest_single_output(returncode: int, stdout: str, stderr: str) -> str:
    combined = f"{stdout}\n{stderr}"
    for marker in SKIP_MARKERS:
        if marker in combined:
            return "SKIPPED"
    if returncode != 0:
        return "FAILED"
    if "100% tests passed out of 1" in stdout:
        return "PASSED"
    return "FAILED"


def verify_single_case(preset: str, test_id: str) -> dict[str, Any]:
    pattern = f"^{re.escape(test_id)}$"
    proc = subprocess.run(
        ["ctest", "--preset", preset, "-R", pattern, "--output-on-failure"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    outcome = classify_ctest_single_output(proc.returncode, proc.stdout, proc.stderr)
    return {
        "id": test_id,
        "pattern": pattern,
        "returncode": proc.returncode,
        "outcome": outcome,
        "passed": outcome == "PASSED",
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
    preset: str,
    target: str,
    records: list[dict[str, Any]],
    *,
    run_single_fn: Callable[[str, str], dict[str, Any]] | None = None,
    run_batch_proc_fn: Callable[[list[str], str | None, Path], int] | None = None,
) -> dict[str, Any]:
    if run_single_fn is None:
        run_single_fn = verify_single_case

    target_records = [r for r in records if r["target"] == target and r["gtest_filter"] is not None]
    if len(target_records) < 2:
        return {
            "target": target,
            "count": len(target_records),
            "selected": [r["id"] for r in target_records],
            "batch_outcomes": {},
            "isolated_outcomes": {},
            "passed": False,
            "errors": [f"Target {target} has fewer than 2 GTest instances ({len(target_records)})."],
        }

    errors: list[str] = []
    exe_set = {_normalize_path(r["executable"]) for r in target_records}
    wd_set = {_normalize_path(r["working_directory"]) for r in target_records}
    if len(exe_set) != 1:
        errors.append(f"Target {target} records have inconsistent executables: {sorted(exe_set)}")
    if len(wd_set) != 1:
        errors.append(f"Target {target} records have inconsistent working directories: {sorted(wd_set)}")

    expected_filters = {r["gtest_filter"]: r["id"] for r in target_records}
    isolated_outcomes: dict[str, str] = {}

    for rec in target_records:
        res = run_single_fn(preset, rec["id"])
        outcome = res.get("outcome") or ("PASSED" if res.get("passed") else "FAILED")
        isolated_outcomes[rec["gtest_filter"]] = outcome
        if outcome != "PASSED":
            errors.append(
                f"Isolated run for {rec['id']} reported {outcome} (rc={res.get('returncode')})"
            )

    exe = target_records[0]["executable"]
    working_dir = target_records[0]["working_directory"]
    combined_filter = ":".join(r["gtest_filter"] for r in target_records)

    fd, tmp_name = tempfile.mkstemp(suffix=".json")
    os.close(fd)
    tmp_path = Path(tmp_name)
    tmp_path.unlink(missing_ok=True)

    batch_outcomes: dict[str, str] = {}
    try:
        cmd = [
            exe,
            f"--gtest_filter={combined_filter}",
            "--gtest_also_run_disabled_tests",
            f"--gtest_output=json:{tmp_path}",
        ]
        if run_batch_proc_fn is not None:
            rc = run_batch_proc_fn(cmd, working_dir, tmp_path)
        else:
            proc = subprocess.run(
                cmd,
                cwd=working_dir,
                capture_output=True,
                text=True,
                encoding="utf-8",
                check=False,
            )
            rc = proc.returncode

        if rc != 0:
            errors.append(f"Batch process exited with {rc} for {target}")
        if not tmp_path.is_file() or tmp_path.stat().st_size == 0:
            errors.append(f"Batch GoogleTest JSON output missing or empty for {target}")
        else:
            try:
                batch_json = json.loads(tmp_path.read_text(encoding="utf-8"))
                batch_outcomes, parse_errors = _parse_gtest_json_outcomes(batch_json)
                errors.extend(parse_errors)
            except json.JSONDecodeError as exc:
                errors.append(f"Batch GoogleTest JSON output malformed for {target}: {exc}")
    finally:
        tmp_path.unlink(missing_ok=True)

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
            errors.append(
                f"Outcome mismatch for {expected_filters[filt]} ({filt}): isolated={iso} batch={bat}"
            )

    reported_batch = {
        expected_filters.get(k, k): v for k, v in sorted(batch_outcomes.items())
    }
    return {
        "target": target,
        "count": len(target_records),
        "selected": sorted(expected_filters.values()),
        "batch_outcomes": reported_batch,
        "isolated_outcomes": {expected_filters[k]: v for k, v in sorted(isolated_outcomes.items())},
        "passed": len(errors) == 0,
        "errors": errors,
    }


def _select_batch_targets(
    explicit_targets: list[str],
    include_all: bool,
    records: list[dict[str, Any]],
) -> list[str]:
    selected: list[str] = []
    seen: set[str] = set()
    for target in explicit_targets:
        if target not in seen:
            selected.append(target)
            seen.add(target)
    if include_all:
        counts: dict[str, int] = {}
        for rec in records:
            if rec["gtest_filter"] is not None:
                counts[rec["target"]] = counts.get(rec["target"], 0) + 1
        for target in sorted(t for t, c in counts.items() if c >= 2):
            if target not in seen:
                selected.append(target)
                seen.add(target)
    return selected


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
            {
                "id": res["id"],
                "pattern": res["pattern"],
                "returncode": res["returncode"],
                "outcome": res["outcome"],
                "passed": res["passed"],
            }
        )
        print(f"Single {test_id}: {res['outcome']} (rc={res['returncode']})")
        if not res["passed"]:
            overall_ok = False
            print(res["stdout"], file=sys.stderr)
            print(res["stderr"], file=sys.stderr)

    batch_targets = _select_batch_targets(
        args.verify_batch, args.verify_all_batches, registry["tests"]
    )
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
