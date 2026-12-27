#!/usr/bin/env python3
"""Unit and negative tests for verify_test_registry.py (stdlib only)."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import verify_test_registry as vtr  # noqa: E402


def _write_manifest(build_dir: Path, config: str, entries: list[dict]) -> None:
    manifest = {"schema_version": 1, "config": config, "entries": entries}
    (build_dir / f"test-targets-{config}.json").write_text(
        json.dumps(manifest), encoding="utf-8"
    )


def _gtest_entry(
    name: str,
    exe: str,
    filt: str,
    labels: list[str],
    wd: str = "F:/repo",
    config: str = "Release",
) -> dict:
    return {
        "name": name,
        "config": config,
        "command": [exe, f"--gtest_filter={filt}", "--gtest_also_run_disabled_tests"],
        "properties": [
            {"name": "LABELS", "value": labels},
            {"name": "WORKING_DIRECTORY", "value": wd},
        ],
    }


class VerifyTestRegistryTests(unittest.TestCase):
    def test_detects_cross_level_shadowed_duplicate(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bdir = Path(tmp)
            _write_manifest(
                bdir,
                "Release",
                [
                    {
                        "kind": "gtest_target",
                        "target": "UnitT",
                        "module": "Framework",
                        "level": "Unit",
                        "timeout": 30,
                        "executable": "F:/bin/UnitT.exe",
                        "working_directory": "F:/repo",
                        "attributes": {},
                    },
                    {
                        "kind": "gtest_target",
                        "target": "IntT",
                        "module": "Framework",
                        "level": "Integration",
                        "timeout": 30,
                        "executable": "F:/bin/IntT.exe",
                        "working_directory": "F:/repo",
                        "attributes": {},
                    },
                ],
            )
            ctest_data = {
                "tests": [
                    _gtest_entry("Framework.Timer.Basic", "F:/bin/UnitT.exe", "Timer.Basic", ["Framework", "Unit"]),
                ]
            }
            _, errors = vtr.build_registry(
                bdir,
                "preset",
                "Release",
                ctest_data=ctest_data,
                list_tests_fn=lambda exe, wd: ["Timer.Basic"],
            )
            self.assertTrue(any("duplicate ID" in e for e in errors), errors)
            self.assertTrue(any("IntT" in e and "missing" in e for e in errors), errors)

    def test_rejects_numeric_only_instance_and_wildcard_filter(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bdir = Path(tmp)
            _write_manifest(
                bdir,
                "Release",
                [
                    {
                        "kind": "gtest_target",
                        "target": "PlatT",
                        "module": "Platform",
                        "level": "Unit",
                        "timeout": 30,
                        "executable": "F:/bin/PlatT.exe",
                        "working_directory": "F:/repo",
                        "attributes": {},
                    }
                ],
            )
            ctest_data = {
                "tests": [
                    _gtest_entry("Platform.Rate.Check/0", "F:/bin/PlatT.exe", "Rate.Check/0", ["Platform", "Unit"]),
                    _gtest_entry("Platform.Rate.Wild", "F:/bin/PlatT.exe", "Rate.*", ["Platform", "Unit"]),
                ]
            }
            _, errors = vtr.build_registry(
                bdir,
                "preset",
                "Release",
                ctest_data=ctest_data,
                list_tests_fn=lambda exe, wd: ["Rate.Check/0", "Rate.Wild"],
            )
            self.assertTrue(any("does not match Module.Suite.Case" in e for e in errors), errors)
            self.assertTrue(any("gtest_filter" in e and "expected" in e for e in errors), errors)

    def test_rejects_config_mismatch_and_direct_drift(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bdir = Path(tmp)
            _write_manifest(
                bdir,
                "Release",
                [
                    {
                        "kind": "direct",
                        "id": "Demo.Smoke.D3D12",
                        "module": "Demo",
                        "level": "System",
                        "suite": "Smoke",
                        "case": "D3D12",
                        "target": "Demo",
                        "executable": "F:/bin/Demo.exe",
                        "args": ["--smoke-test", "--backend=d3d12"],
                        "working_directory": "F:/repo/Demo",
                        "timeout": 30,
                        "attributes": {},
                    }
                ],
            )
            ctest_data = {
                "tests": [
                    {
                        "name": "Demo.Smoke.D3D12",
                        "config": "Debug",
                        "command": ["F:/bin/Demo.exe", "--smoke-test", "--backend=ddraw"],
                        "properties": [
                            {"name": "LABELS", "value": ["Demo", "System"]},
                            {"name": "WORKING_DIRECTORY", "value": "F:/other"},
                        ],
                    }
                ]
            }
            _, errors = vtr.build_registry(
                bdir, "preset", "Release", ctest_data=ctest_data, list_tests_fn=lambda exe, wd: []
            )
            self.assertTrue(any("config" in e for e in errors), errors)
            self.assertTrue(any("direct args mismatch" in e for e in errors), errors)
            self.assertTrue(any("working_directory mismatch" in e for e in errors), errors)

    def test_classify_skipped_ctest_as_not_passed(self) -> None:
        stdout = (
            "1/1 Test #1: Foo.Bar.Baz ...***Skipped   0.01 sec\n"
            "100% tests passed out of 1\n"
            "The following tests did not run:\n\t1 - Foo.Bar.Baz (Skipped)\n"
        )
        self.assertEqual(vtr.classify_ctest_single_output(0, stdout, ""), "SKIPPED")
        self.assertEqual(
            vtr.classify_ctest_single_output(0, "100% tests passed out of 1\n", ""),
            "PASSED",
        )
        self.assertEqual(
            vtr.classify_ctest_single_output(8, "0% tests passed, 1 tests failed out of 1\n", ""),
            "FAILED",
        )

    def test_batch_handles_missing_json_and_disabled_flag_and_extra_tests(self) -> None:
        records = [
            {
                "id": "Mod.S.A",
                "target": "T",
                "gtest_filter": "S.A",
                "executable": "F:/bin/T.exe",
                "working_directory": "F:/repo",
            },
            {
                "id": "Mod.S.B",
                "target": "T",
                "gtest_filter": "S.B",
                "executable": "F:/bin/T.exe",
                "working_directory": "F:/repo",
            },
        ]
        captured_cmd: list[str] = []

        def fake_missing(cmd: list[str], wd: str | None, out_path: Path) -> int:
            captured_cmd.extend(cmd)
            return 0

        res = vtr.verify_batch_target(
            "preset",
            "T",
            records,
            run_single_fn=lambda p, i: {"outcome": "PASSED", "passed": True, "returncode": 0},
            run_batch_proc_fn=fake_missing,
        )
        self.assertFalse(res["passed"])
        self.assertIn("--gtest_also_run_disabled_tests", captured_cmd)
        self.assertTrue(any("missing or empty" in e for e in res["errors"]), res["errors"])

        def fake_extra(cmd: list[str], wd: str | None, out_path: Path) -> int:
            out_path.write_text(
                json.dumps(
                    {
                        "testsuites": [
                            {
                                "name": "S",
                                "testsuite": [
                                    {"name": "A", "status": "RUN", "result": "COMPLETED"},
                                    {"name": "B", "status": "RUN", "result": "COMPLETED"},
                                    {"name": "Extra", "status": "RUN", "result": "COMPLETED"},
                                ],
                            }
                        ]
                    }
                ),
                encoding="utf-8",
            )
            return 0

        res2 = vtr.verify_batch_target(
            "preset",
            "T",
            records,
            run_single_fn=lambda p, i: {"outcome": "PASSED", "passed": True, "returncode": 0},
            run_batch_proc_fn=fake_extra,
        )
        self.assertFalse(res2["passed"])
        self.assertIn("S.Extra", res2["batch_outcomes"])
        self.assertTrue(any("Batch set mismatch" in e for e in res2["errors"]), res2["errors"])

    def test_batch_rejects_unknown_target_without_raising(self) -> None:
        res = vtr.verify_batch_target("preset", "UnknownTarget", [])
        self.assertFalse(res["passed"])
        self.assertTrue(any("fewer than 2" in e for e in res["errors"]), res["errors"])

    def test_select_batch_targets_merges_without_overwrite(self) -> None:
        records = [
            {"target": "A", "gtest_filter": "S.1"},
            {"target": "A", "gtest_filter": "S.2"},
            {"target": "B", "gtest_filter": "S.1"},
            {"target": "B", "gtest_filter": "S.2"},
            {"target": "C", "gtest_filter": "S.1"},
        ]
        self.assertEqual(
            vtr._select_batch_targets(["B", "C"], True, records),
            ["B", "C", "A"],
        )


if __name__ == "__main__":
    unittest.main()
