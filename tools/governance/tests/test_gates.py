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

    def prepare(self):
        gov.run(["prepare", "--level", "L0", "--reason", "Typo"])

    def test_changed_page_needs_no_exemption(self):
        Path("docs/architecture.md").write_text("# New heading\n")
        gov.run(["i18n", "write", "docs/architecture.md", "--reviewed"])
        gov.run(["prepare", "--level", "L0", "--docs", "docs/architecture.md"])
        gov.git("add", "docs")
        gates.verify()

    def test_empty_goal_cannot_skip_review(self):
        with self.assertRaises(ValueError):
            gov.run(["prepare", "--level", "L2", "--goal=", "--reason", "Test"])

    def test_index_contents_override_unstaged_fix(self):
        self.prepare()
        p = Path("docs/architecture.md")
        p.write_text("# Wrong\n")
        gov.git("add", ".")
        p.write_text("# Map\n")
        with self.assertRaisesRegex(ValueError, "Documents changed"):
            gates.verify()

    def test_local_artwork_even_when_forced(self):
        self.prepare()
        for path in ("a.PnG", "diagram.vsdx"):
            Path(path).write_bytes(b"test")
            gov.git("add", "-f", path)
            with self.assertRaisesRegex(ValueError, "binary artwork"):
                gates.verify()
            gov.git("restore", "--staged", path)

    def test_exemption_message_and_base(self):
        self.prepare()
        Path("README.md").write_text("word")
        gov.git("add", ".")
        gates.verify()
        text = "docs: Fix spelling\n\nVerification: read diff"
        with self.assertRaisesRegex(ValueError, "Docs-Impact"):
            gates.message(text)
        gates.message(text + "\nDocs-Impact: Typo")
        gov.git("commit", "-qm", text)
        with self.assertRaisesRegex(ValueError, "HEAD changed"):
            gov.check_snapshot(None)

    def test_l2_preparation_through_finish(self):
        def task(args):
            return tasks.main(args.split())
        task("create G01 --title Test --criteria AC1")
        task("add G01 T01 --title Test --criteria AC1 --owner writer --writes api.cpp")
        task("transition G01 APPROVED")
        task("transition G01 DOCUMENTED")
        gov.run("prepare --level L2 --goal G01 --reason refactor".split())
        task("transition G01 IMPLEMENTING")
        self.assertEqual("valid", task("resume G01")["snapshot"])
        task("transition G01 IN_PROGRESS --task T01 --actor writer")
        Path("api.cpp").write_text("test")
        gov.git("add", "api.cpp")
        with self.assertRaisesRegex(ValueError, "READY"):
            gates.verify()
        task("transition G01 IN_REVIEW --task T01 --actor writer")
        task("transition G01 VERIFIED --task T01 --actor writer --reviewer independent --evidence AC1")
        task("transition G01 REVIEWING")
        task("transition G01 VERIFYING --reviewer independent")
        task("transition G01 READY --evidence passed")
        gates.verify()
        gov.git("commit", "-qm", "refactor: Test")
        gov.run(["post-commit"])
        self.assertEqual("DONE", task("status G01")["goal"]["state"])
        task("clean G01")
