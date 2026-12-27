"""Exercise the real prepared state against disposable Git indexes."""
from contextlib import chdir
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import gov
import tasks
import gates
import release
import storage


class Gates(unittest.TestCase):
    def setUp(self):
        self.enterContext(chdir(self.enterContext(TemporaryDirectory())))
        gov.git("init", "-q")
        gov.git("config", "user.name", "Gate test")
        gov.git("config", "user.email", "test@example.invalid")
        gov.git("config", "core.hooksPath", ".git/disabled")
        Path(".gitignore").write_text(".agents/work/\n")
        Path("docs").mkdir()
        for name in ("architecture.md", "architecture.zh.md"):
            Path("docs", name).write_text("# Map\n")
        gov.run(["i18n", "write", "docs/architecture.md", "--reviewed"])
        gov.git("add", ".")
        gov.git("commit", "-qm", "initial")

        gov.git("branch", "dev")
        gov.git("switch", "-qc", "feat/topic")

    def prepare(self):
        gov.run(["prepare", "--level", "L0", "--reason", "Typo"])

    def commit(self, name="README.md", text="text"):
        Path(name).write_text(text)
        gov.git("add", name)
        gov.git("commit", "-qm", "docs: Change file")

    def test_requires_committed_spec_and_detects_revisions(self):
        path = "docs/architecture.md"
        Path(path).write_text("# New heading\n")
        gov.run(["i18n", "write", path, "--reviewed"])
        with self.assertRaisesRegex(ValueError, "Commit formal"):
            gov.run(["prepare", "--level", "L0"])
        gov.git("add", "docs")
        gov.git("commit", "-qm", "docs: Update heading")
        result = gov.run(["prepare", "--level", "L0", "--docs", path])
        self.assertEqual(tasks.head(), result["documentation"])
        self.commit()
        self.commit("another.md")
        gates.verify()
        self.commit(path, "# Changed again")
        with self.assertRaisesRegex(ValueError, "Documents changed"):
            gates.verify()

    def test_temporary_output_cannot_hide_in_history(self):
        self.prepare()
        Path("out").mkdir()
        self.commit("out/junk")
        gov.git("rm", "-q", "out/junk")
        self.commit()
        with self.assertRaisesRegex(ValueError, "generated output"):
            gates.verify()

    def test_side_branch_history_is_also_checked(self):
        self.prepare()
        gov.git("switch", "-qc", "side")
        Path("out").mkdir()
        self.commit("out/generated")
        gov.git("rm", "-q", "out/generated")
        self.commit("side.txt")
        gov.git("switch", "-q", "feat/topic")
        gov.git("merge", "-q", "--no-ff", "--no-edit", "side")
        with self.assertRaisesRegex(ValueError, "generated output"):
            gates.verify()

    def test_empty_goal_cannot_skip_review(self):
        with self.assertRaises(ValueError):
            gov.run(["prepare", "--level", "L2", "--goal=", "--reason", "Test"])

    def test_drift_and_dirty_index_leave_goal_intact(self):
        self.prepare()
        self.commit()
        Path("other").write_text("x")
        gov.git("add", "other")
        with self.assertRaisesRegex(ValueError, "Commit tracked"):
            gates.verify()
        gov.git("commit", "-qm", "test: Record other")
        gov.git("branch", "-f", "dev", "HEAD^")
        with self.assertRaisesRegex(ValueError, "baseline|dev|prepare"):
            gates.verify()
        self.assertTrue(gov.snapshot_path().is_file())

    def test_exemption_and_explicit_branch_retention(self):
        self.prepare()
        self.commit()
        before = tasks.dev()
        with self.assertRaisesRegex(ValueError, "Cleanup"):
            gov.run("integrate --verification reviewed --target dev --delete-topic other".split())
        self.assertEqual(before, tasks.dev())
        gov.run("integrate --verification reviewed --target dev".split())
        self.assertEqual("dev", tasks.branch())
        self.assertIn(b"Docs-Impact: Typo", gov.git("log", "-1", "--format=%B"))
        self.assertTrue(gov.ancestor("feat/topic", "dev"))

    def test_l2_preparation_through_finish(self):
        def task(args):
            return tasks.main(args.split())
        task("create G01 --approved --title Test --criteria AC01")
        with self.assertRaisesRegex(ValueError, "active goal"):
            self.prepare()
        task("add G01 T01 --title Test --criteria AC01 --owner writer --writes api.cpp")
        task("transition G01 DOCUMENTED")
        gov.run("prepare --level L2 --goal G01 --reason refactor".split())
        task("transition G01 IMPLEMENTING")
        self.assertEqual("valid", task("resume G01")["snapshot"])
        task("transition G01 IN_PROGRESS --task T01 --actor writer")
        Path("api.cpp").write_text("test")
        gov.git("add", "api.cpp")
        gov.git("commit", "-qm", "refactor: Change API")
        with self.assertRaisesRegex(ValueError, "READY"):
            gates.verify()
        task("transition G01 IN_REVIEW --task T01 --actor writer")
        task("transition G01 VERIFIED --task T01 --actor writer --reviewer independent --evidence AC01")
        task("transition G01 REVIEWING")
        task("transition G01 VERIFYING --reviewer independent")
        task("transition G01 READY --evidence passed --outcome Tested")
        gates.verify()
        before = tasks.dev()
        tip = tasks.head()
        gov.run("integrate --goal G01 --target dev --verification tested --delete-topic feat/topic".split())
        self.assertEqual("dev", tasks.branch())
        self.assertEqual([before, tip], gov.git("show", "-s", "--format=%P").decode().split())
        self.assertFalse(gov.git("branch", "--list", "feat/topic"))
        self.assertEqual("DONE", task("status G01")["goal"]["state"])
        self.assertIn(b"Goal: G01\nGoal-Title: Test\nOutcome: Tested\nGoal-Verification: passed",
                      gov.git("log", "-1", "--format=%B"))
        task("clean G01")

    def test_correction_summaries_and_group_finish(self):
        def task(args):
            return tasks.main(args.split())

        def complete(goal, outcome):
            task(f"transition {goal} DOCUMENTED")
            gov.run(f"prepare --level L1 --goal {goal} --reason refactor".split())
            task(f"transition {goal} IMPLEMENTING")
            self.commit("api.cpp", outcome)
            task(f"transition {goal} REVIEWING")
            task(f"transition {goal} VERIFYING")
            task(f"transition {goal} READY --outcome {outcome} --evidence passed")

        task("create G01 --approved --title Main --level L1 --criteria AC01 --writes api.cpp")
        complete("G01", "Added")
        task("create G01+ --inherit --title Fix --level L1 --criteria AC01 --writes api.cpp")
        with self.assertRaises(ValueError):
            gates.verify()
        complete("G01A", "Fixed")
        gov.run("integrate --goal G01A --target dev --verification tested".split())
        body = gov.git("log", "-1", "--format=%B")
        for goal, title, outcome in (("G01", "Main", "Added"), ("G01A", "Fix", "Fixed")):
            self.assertEqual("DONE", task("status "+goal)["goal"]["state"])
            self.assertIn(f"Goal: {goal}\nGoal-Title: {title}\nOutcome: {outcome}\n".encode(), body)
        with storage.lock():
            release.check_closed(tasks.dev())
