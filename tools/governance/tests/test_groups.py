"""Shared worktree ownership and grouped acceptance against disposable repositories."""
import io
import unittest
from contextlib import chdir, redirect_stderr
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from test_tasks import command, gates, git, storage, tasks


class GroupTests(unittest.TestCase):
    def setUp(self):
        folder = Path(self.enterContext(TemporaryDirectory()))
        self.other = folder / "linked"
        self.enterContext(chdir(folder))
        self.enterContext(patch.object(tasks, "snapshot"))
        git("init", "-q", "-b", "dev")
        git("config", "user.name", "Task test")
        git("config", "user.email", "test@example.invalid")
        git("config", "core.hooksPath", ".git/disabled")
        git("commit", "--allow-empty", "-m", "init")
        git("switch", "-c", "feat/topic")
        self.args = "--level L1 --title Text --criteria AC01 --writes a.txt"
        self.create = "create AUTO --approved " + self.args
        self.correct = "create G01+ --inherit " + self.args

    def ready(self, key):
        for state in ("DOCUMENTED", "IMPLEMENTING"):
            command(f"transition {key} {state}")
        Path("a.txt").write_text(key)
        git("add", "a.txt")
        git("commit", "-m", key)
        command(f"transition {key} REVIEWING")
        command(f"transition {key} VERIFYING")
        return command(f"transition {key} READY --evidence passed --outcome fixed")

    def test_approval_serialization_and_recovery(self):
        for invalid in (self.create.replace("--approved", ""), self.create.replace("--approved", "--inherit"),
                        self.create.replace("AC01", "AC-01"), self.create + " --questions Q1",
                        self.correct):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                command(invalid)
        self.assertEqual("APPROVED", command(self.create + " --questions Q01")["state"])
        with self.assertRaises(ValueError):
            command(self.correct)
        original = self.ready("G01")
        self.assertEqual("G01A", command(self.correct)["id"])
        with self.assertRaises(ValueError):
            command(self.correct)
        with self.assertRaises(ValueError):
            tasks.check_ready("G01")
        command("transition G01A CANCELLED --reason withdrawn")
        second = command(self.correct.replace("--inherit", "--approved"))
        self.assertEqual("G01B", second["id"])
        self.ready("G01B")
        self.assertEqual(original, command("status G01")["goal"])
        summaries = tasks.check_ready("G01B")["summaries"]
        self.assertEqual(["G01", "G01B"], [item["id"] for item in summaries])
        git("switch", "dev")
        message = "Integrate\n\n" + "".join(map(gates.goal_summary, summaries))
        git("merge", "--no-ff", "feat/topic", "-m", message)
        save = tasks.save
        def interrupt(path, *args):
            if path.parent.name == "G01B":
                raise OSError("interrupted")
            return save(path, *args)
        with patch.object(tasks, "save", interrupt), self.assertRaises(OSError):
            tasks.finish("G01")
        tasks.finish("G01B")
        for key in ("G01", "G01B"):
            self.assertEqual("DONE", command(f"status {key}")["goal"]["state"])
        self.assertEqual("CANCELLED", command("status G01A")["goal"]["state"])

    def test_correction_synced_with_dev_excludes_only_unchanged_upstream_paths(self):
        command(self.create)
        self.ready("G01")
        command(self.correct)
        git("switch", "dev")
        Path("other.txt").write_text("upstream")
        git("add", "other.txt")
        git("commit", "-m", "Upstream")
        git("switch", "feat/topic")
        git("merge", "dev", "-m", "Sync")
        command("rebase G01A --reason synced")
        self.ready("G01A")
        self.assertEqual(tasks.dev(), tasks.check_ready("G01A")["base"])

    def test_cancellation_cannot_smuggle_edits(self):
        command(self.create)
        self.ready("G01")
        command(self.correct)
        Path("a.txt").write_text("unexpected")
        with self.assertRaisesRegex(ValueError, "Restore"):
            command("transition G01A CANCELLED --reason withdrawn")
        git("commit", "-am", "Extra")
        with self.assertRaisesRegex(ValueError, "Restore"):
            command("transition G01A CANCELLED --reason withdrawn")
        git("revert", "--no-edit", "HEAD")
        command("transition G01A CANCELLED --reason withdrawn")
        self.assertEqual(tasks.head(), tasks.check_ready("G01")["index"])

    def test_shared_records_exclusive_local_claims_and_remote_warnings(self):
        command(self.create)
        with self.assertRaisesRegex(ValueError, "Duplicate claim"):
            command(self.create)
        git("worktree", "add", "-b", "feat/other", str(self.other), "dev")
        log = io.StringIO()
        root = storage.root()
        with chdir(self.other), redirect_stderr(log):
            self.assertEqual(root, storage.root())
            Path("a.txt").mkdir()
            self.assertEqual("APPROVED", command("status G01")["goal"]["state"])
            Path("a.txt").rmdir()
            self.assertEqual("G02", command(self.create)["id"])
            with self.assertRaisesRegex(ValueError, "Wrong worktree"):
                command("transition G01 DOCUMENTED")
        self.assertIn("another worktree", log.getvalue())
