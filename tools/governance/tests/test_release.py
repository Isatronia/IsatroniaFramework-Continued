"""All releases in this suite target disposable local repositories."""
from contextlib import chdir
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import gov
import release
import storage
import tasks


class Release(unittest.TestCase):
    def setUp(self):
        self.enterContext(chdir(self.enterContext(TemporaryDirectory())))
        gov.git("init", "-q", "-b", "master")
        gov.git("config", "user.name", "Release test")
        gov.git("config", "user.email", "test@example.invalid")
        gov.git("config", "core.hooksPath", ".git/disabled")
        Path("docs").mkdir()
        for name in ("architecture.md", "architecture.zh.md"):
            Path("docs", name).write_text("# Map\n")
        gov.run(["i18n", "write", "docs/architecture.md", "--reviewed"])
        gov.git("add", ".")
        gov.git("commit", "-qm", "initial")
        self.master = tasks.head()
        gov.git("switch", "-qc", "dev")
        self.change("first")

    def change(self, text):
        Path("README.md").write_text(text)
        gov.git("add", "README.md")
        gov.git("commit", "-qm", "docs: Change file")

    def publish(self, tag="v1.0.0"):
        return gov.run(["release", "--tag", tag, "--verification", "reviewed"])

    def create(self):
        return tasks.main("create AUTO --approved --title New --criteria AC01".split())

    def test_open_goal_and_cancelled_reset(self):
        gov.git("switch", "-qc", "feat/test")
        self.assertEqual("G01", self.create()["id"])
        gov.git("switch", "-q", "dev")
        with self.assertRaisesRegex(ValueError, "Open goal"):
            self.publish()
        self.assertEqual(self.master, release.resolve("master"))
        gov.git("switch", "-q", "feat/test")
        tasks.main("transition G01 CANCELLED --reason withdrawn".split())
        gov.git("switch", "-q", "dev")
        self.publish()
        gov.git("switch", "-qc", "feat/next")
        self.assertEqual("G01", self.create()["id"])

    def test_versions_and_patch_cycle(self):
        for invalid in ("v1.0", "1.0.0", "v1.02.4", "v1.0.0-dev"):
            with self.assertRaises(ValueError):
                self.publish(invalid)
        tip = tasks.dev()
        merged = self.publish()["merge"]
        self.assertEqual([self.master, tip], gov.git("show", "-s", "--format=%P", merged).decode().split())
        self.assertEqual("tag", gov.git("cat-file", "-t", "v1.0.0").decode().strip())
        self.assertEqual(merged, release.resolve("v1.0.0^{commit}"))
        self.assertEqual(tip, tasks.dev())
        self.change("second")
        for older in ("v1.0.0", "v0.9.0"):
            with self.assertRaisesRegex(ValueError, "newer"):
                self.publish(older)
        self.publish("v1.0.1")
        self.assertEqual(release.resolve("master"), release.resolve("v1.0.1^{commit}"))
        self.assertEqual(merged, release.resolve("master^1"))

    def test_interrupted_after_merge_and_tag(self):
        with patch.object(storage, "reset", side_effect=OSError("interrupted")):
            with self.assertRaisesRegex(OSError, "interrupted"):
                self.publish()
        merged = release.resolve("master")
        self.assertNotEqual(self.master, merged)
        with self.assertRaises(ValueError):
            self.publish("v1.0.1")
        self.assertEqual(merged, self.publish()["merge"])
        with storage.lock():
            self.assertEqual("v1.0.0", storage.cycle()["tag"])

    def test_incomplete_record_blocks_release(self):
        with storage.lock():
            (storage.root() / "G01").mkdir()
        with self.assertRaisesRegex(ValueError, "Incomplete goal"):
            self.publish()
        self.assertEqual(self.master, release.resolve("master"))
        self.assertFalse(gov.git("tag", "--list"))

    def test_release_checks_cleanup_before_updating_refs(self):
        gov.git("switch", "-qc", "feat/test")
        self.create()
        tasks.main("transition G01 CANCELLED --reason withdrawn".split())
        gov.git("switch", "-q", "dev")
        folder = storage.root() / "G01"
        for name in ("private.log", "tasks/T02.md"):
            unexpected = folder / name
            unexpected.parent.mkdir(exist_ok=True)
            unexpected.write_text("unrelated notes")
            with self.assertRaises(ValueError):
                self.publish()
            self.assertEqual("unrelated notes", unexpected.read_text())
            self.assertEqual(self.master, release.resolve("master"))
            self.assertFalse(gov.git("tag", "--list"))
            unexpected.unlink()
        folder.rename(folder.parent.parent / "missing")
        with self.assertRaisesRegex(ValueError, "Missing goal records"):
            self.publish()

    def test_dirty_or_divergent_release_blocked(self):
        Path("README.md").write_text("dirty")
        with self.assertRaisesRegex(ValueError, "clean dev"):
            self.publish()
        self.change("dev")
        gov.git("switch", "-q", "master")
        self.change("divergence")
        gov.git("switch", "-q", "dev")
        with self.assertRaisesRegex(ValueError, "Reconcile"):
            self.publish()
        self.assertFalse(gov.git("tag", "--list"))
