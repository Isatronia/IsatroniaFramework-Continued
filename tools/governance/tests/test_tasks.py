"""Exercise task transitions in disposable repositories."""
import shlex
import subprocess
import sys
import unittest
from contextlib import chdir
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import tasks
import storage
import gates


def git(*args):
    subprocess.run(["git", *args], capture_output=True, check=True)


def command(line):
    return tasks.main(shlex.split(line))


class TaskTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(chdir(self.enterContext(TemporaryDirectory())))
        self.enterContext(patch.object(tasks, "snapshot"))
        git("init", "-q", "-b", "dev")
        git("config", "user.name", "Task test")
        git("config", "user.email", "test@example.invalid")
        git("config", "core.hooksPath", ".git/disabled")
        git("commit", "--allow-empty", "-m", "init")
        git("switch", "-c", "feat/loading")
        command("create G01 --approved --title Loading --criteria AC01")
        command("add G01 T01 --title Parse --criteria AC01 --owner worker --writes a.cpp")

    def advance(self):
        for state in ("DOCUMENTED", "IMPLEMENTING"):
            command("transition G01 " + state)

    def verified(self):
        self.advance()
        command("transition G01 IN_PROGRESS --task T01 --actor worker")
        Path("a.cpp").write_text("new")
        git("add", "a.cpp")
        git("commit", "-m", "Implement")
        command("transition G01 IN_REVIEW --task T01 --actor worker")
        command("transition G01 VERIFIED --task T01 --actor worker --evidence test --reviewer audit")

    def test_goal_requires_review_and_matching_commit_for_cleanup(self):
        self.verified()
        command("transition G01 REVIEWING")
        with self.assertRaises(ValueError):
            command("transition G01 VERIFYING --reviewer worker")
        command("transition G01 VERIFYING --reviewer audit")
        command("transition G01 READY --outcome Implemented --evidence test")
        self.assertEqual("READY", tasks.check_ready("G01", "L2")["state"])
        with self.assertRaises(ValueError):
            command("clean G01")
        with self.assertRaisesRegex(ValueError, "dev merge"):
            command("finish G01")
        git("switch", "dev")
        git("merge", "--no-ff", "feat/loading", "-m", "Integrate")
        with self.assertRaisesRegex(ValueError, "Missing integration summary"):
            command("finish G01")
        goal = command("status G01")["goal"]
        self.assertEqual("READY", goal["state"])
        git("commit", "--amend", "-m", "Integrate\n\n" + gates.goal_summary(goal))
        command("finish G01")
        command("clean G01")
        self.assertFalse((storage.root() / "G01").exists())

    def test_atomic_commit_keeps_implementing_and_waits_for_pending_child(self):
        command("add G01 T02 --title Verify --criteria AC02 --depends T01")
        self.verified()
        with self.assertRaises(ValueError):
            command("transition G01 REVIEWING")
        self.assertEqual("IMPLEMENTING", command("status G01")["goal"]["state"])
        self.assertEqual("PENDING", command("status G01")["tasks"]["T02"])

    def test_stale_evidence_blocks_review_after_later_commit(self):
        self.verified()
        Path("a.cpp").write_text("edited")
        git("add", "a.cpp")
        git("commit", "-m", "unexpected")
        with self.assertRaisesRegex(ValueError, "Stale"):
            command("transition G01 REVIEWING")
        report = command("resume G01")
        self.assertEqual(["T01"], report["stale"])
        self.assertFalse(report["base_changed"])
        command("rebase G01 --reason reconciled")
        self.assertEqual("INVALIDATED", command("status G01")["tasks"]["T01"])

    def test_review_checks_earlier_commits_for_unassigned_files(self):
        Path("unknown").write_text("extra")
        git("add", "unknown")
        git("commit", "-m", "Unexpected")
        self.verified()
        with self.assertRaisesRegex(ValueError, "No verified assignment for unknown"):
            command("transition G01 REVIEWING")

    def test_sync_requires_merging_dev_and_refreshes_baseline_without_rewriting_history(self):
        self.verified()
        git("switch", "dev")
        git("commit", "--allow-empty", "-m", "Other change")
        git("switch", "feat/loading")
        self.assertTrue(command("resume G01")["base_changed"])
        with self.assertRaisesRegex(ValueError, "Merge dev"):
            command("rebase G01 --reason synced")
        git("merge", "dev", "-m", "Sync")
        tip = tasks.head()
        with self.assertRaisesRegex(ValueError, "dev moved"):
            command("transition G01 REVIEWING")
        self.assertEqual(tasks.dev(), command("rebase G01 --reason synced")["base"])
        self.assertEqual(tip, tasks.head())
        self.assertEqual("INVALIDATED", command("status G01")["tasks"]["T01"])

    def test_review_rejects_another_branch_or_new_commit_even_with_same_tree(self):
        self.verified()
        command("transition G01 REVIEWING")
        git("switch", "-c", "feat/other")
        with self.assertRaisesRegex(ValueError, "goal branch"):
            command("transition G01 VERIFYING --reviewer audit")
        git("switch", "feat/loading")
        git("commit", "--allow-empty", "-m", "Other change")
        self.assertTrue(command("resume G01")["head_changed"])
        with self.assertRaisesRegex(ValueError, "Review is stale"):
            command("transition G01 VERIFYING --reviewer audit")

    def test_finish_rejects_fast_forward_and_merge_with_different_content(self):
        self.verified()
        command("transition G01 REVIEWING")
        command("transition G01 VERIFYING --reviewer audit")
        command("transition G01 READY --outcome Implemented --evidence passed")
        git("switch", "dev")
        git("merge", "--ff-only", "feat/loading")
        with self.assertRaisesRegex(ValueError, "dev merge"):
            command("finish G01")
        git("switch", "feat/loading")
        git("branch", "-f", "dev", "HEAD^")
        git("switch", "dev")
        git("merge", "--no-ff", "--no-commit", "feat/loading")
        Path("a.cpp").write_text("changed during merge")
        git("commit", "-am", "Different content")
        with self.assertRaisesRegex(ValueError, "dev merge"):
            command("finish G01")

    def test_guards_reject_bad_paths_overlapping_writes_and_illegal_transitions(self):
        for line in ["create ../x --title bad", "transition G01 READY", "clean ../G01",
                     "add G01 T02 --owner other --writes A.cpp --title X --criteria AC02",
                     "assign G01 T01 --owner other --writes ../../outside",
                     "transition G01 APPROVED --revision 0",
                     "create G02 --approved --title X --criteria AC01 --level L1 --writes a.cpp"]:
            with self.subTest(line=line), self.assertRaises(ValueError):
                command(line)

    def test_dependency_and_owner_checks(self):
        command("add G01 T02 --title Next --criteria AC02 --owner other --writes b.cpp --depends T01")
        self.advance()
        for task in ("T01", "T02"):
            with self.assertRaises(ValueError):
                command("transition G01 IN_PROGRESS --actor other --task " + task)

    def test_coordinator_can_cancel_pending_child_only_with_reason(self):
        command("add G01 T02 --title Next --criteria AC02")
        with self.assertRaises(ValueError):
            command("transition G01 CANCELLED --task T02")
        result = command("transition G01 CANCELLED --task T02 --reason withdrawn")
        self.assertEqual("CANCELLED", result["state"])

    def test_owner_and_reviewer_are_normalized_and_blank_names_are_rejected(self):
        with self.assertRaises(ValueError):
            command("assign G01 T01 --owner ' ' --writes a.cpp")
        command("assign G01 T01 --owner ' WoRker ' --writes a.cpp")
        self.advance()
        command("transition G01 IN_PROGRESS --task T01 --actor ' WORKER '")
        command("transition G01 IN_REVIEW --task T01 --actor worker")
        for reviewer in ["worker ", " WORKER", " "]:
            with self.assertRaises(ValueError):
                command(f"transition G01 VERIFIED --task T01 --actor worker --evidence valid --reviewer '{reviewer}'")

    def test_overlong_record_cannot_be_saved_or_read_after_manual_edit(self):
        path = storage.root() / "G01/current.md"
        before = path.read_bytes()
        with self.assertRaisesRegex(ValueError, "1500"):
            command("transition G01 BLOCKED --reason " + "字" * 1501)
        self.assertEqual(before, path.read_bytes())
        path.write_bytes(before + b"extra " * 1501)
        with self.assertRaisesRegex(ValueError, "1500"):
            command("status G01")

    def test_blocked_evidence_cannot_survive_rebase(self):
        self.verified()
        command("transition G01 BLOCKED --task T01 --actor worker --reason pending")
        command("rebase G01 --reason reconciled")
        self.assertEqual("INVALIDATED", command("status G01")["tasks"]["T01"])

    def test_change_during_review_requires_rework(self):
        self.advance()
        command("transition G01 IN_PROGRESS --task T01 --actor worker")
        command("transition G01 IN_REVIEW --task T01 --actor worker")
        Path("a.cpp").write_text("late change")
        with self.assertRaisesRegex(ValueError, "changed during review"):
            command("transition G01 VERIFIED --task T01 --actor worker --evidence ok --reviewer audit")
        command("transition G01 IN_PROGRESS --task T01 --actor worker")

    def test_single_file_goal_requires_clean_index_and_fresh_review(self):
        git("switch", "-c", "feat/single-file")
        command("create G02 --approved --title X --criteria AC02 --level L1 --writes b.cpp")
        command("transition G02 BLOCKED --reason pending")
        command("transition G02 APPROVED")
        for state in ("DOCUMENTED", "IMPLEMENTING"):
            command("transition G02 " + state)
        Path("b.cpp").write_text("new")
        git("add", "b.cpp")
        with self.assertRaisesRegex(ValueError, "Commit tracked"):
            command("transition G02 REVIEWING")
        git("commit", "-m", "Add b")
        command("transition G02 REVIEWING")
        command("transition G02 VERIFYING")
        command("transition G02 READY --outcome Implemented --evidence test")
        self.assertEqual("READY", tasks.check_ready("G02", "L1")["state"])
        Path("b.cpp").write_text("edited")
        git("add", "b.cpp")
        with self.assertRaises(ValueError):
            tasks.check_ready("G02")
