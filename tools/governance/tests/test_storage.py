"""Exercise shared storage without writing to the caller's Git directory."""
from contextlib import chdir
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import storage


class StorageTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(chdir(self.enterContext(TemporaryDirectory())))
        self.main = Path.cwd() / "repo"
        self.main.mkdir()
        self.enterContext(chdir(self.main))
        self.git("init", "-q", "-b", "dev")
        self.git("config", "user.name", "Storage")
        self.git("config", "user.email", "test@example.invalid")
        self.git("config", "core.hooksPath", ".git/disabled")
        self.git("commit", "-q", "--allow-empty", "-m", "init")

    def git(self, *args):
        subprocess.run(["git", *args], check=True, capture_output=True)

    def test_canonical_ids(self):
        for value in ("G01", "G10", "G01A", "G99Z", "G100"):
            self.assertEqual(storage.goal_id(value), value)
        for value in ("G00", "G1", "G001", "G01AA", "G01a", "g01", "T01", "G-01"):
            with self.assertRaises(ValueError):
                storage.goal_id(value)
        for prefix in ("AC", "Q", "T"):
            for tail in ("0", "00", "-01", "01A", "０１", "001"):
                with self.assertRaises(ValueError):
                    storage.local_id(prefix + tail, prefix)
            self.assertEqual(prefix+"100", storage.local_id(prefix+"100", prefix))

    def test_two_worktrees_allocate_under_one_lock(self):
        other = self.main.parent / "other"
        self.git("worktree", "add", "-b", "other", str(other))
        script = ("import storage\nwith storage.lock(): print(storage.allocate('AUTO'))")
        processes = [subprocess.Popen([sys.executable, "-c",
                                      f"import sys;sys.path.insert(0,{sys.path[0]!r})\n{script}"],
                                      stdout=subprocess.PIPE, cwd=where)
                     for where in (self.main, other)]
        self.assertEqual(sorted(p.communicate(timeout=30)[0].strip() for p in processes),
                         [b"G01", b"G02"])
        with storage.lock():
            self.assertEqual(storage.allocate("AUTO"), "G03")
            with self.assertRaises(ValueError):
                storage.allocate("G02")

    def test_upgrade_and_suffix_exhaustion(self):
        self.git("commit", "-q", "--allow-empty", "-m", "merge\n\nGoal: G07")
        legacy = Path(".agents/work/G05/current.md")
        legacy.parent.mkdir(parents=True)
        legacy.write_text("---\nschema: 1\nid: G05\nstate: PROPOSED\n---\n# Legacy\n")
        with storage.lock():
            new = storage.root() / "G05/current.md"
            self.assertIn("state: PROPOSED", new.read_text(encoding="utf8"))
            self.assertEqual("G08", storage.allocate("AUTO"))
            for letter in "ABCDEFGHIJKLMNOPQRSTUVWXYZ":
                self.assertEqual("G05"+letter, storage.allocate("G05+"))
            with self.assertRaises(ValueError):
                storage.allocate("G05+")
        with storage.lock():
            self.assertEqual(8, storage.cycle()["last"])
