"""Exercise the checked-in hook entry points in disposable local repositories."""
from contextlib import chdir
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/governance"))
import gov


class HookIntegration(unittest.TestCase):
    def setUp(self):
        self.enterContext(chdir(self.enterContext(TemporaryDirectory())))
        self.env = os.environ.copy()
        self.env.pop("VIRTUAL_ENV", None)
        self.env.pop("UV_PROJECT_ENVIRONMENT", None)
        self.env["UV_OFFLINE"] = "1"
        gov.git("init", "-q", "-b", "feat/example")
        gov.git("config", "user.name", "Local check")
        gov.git("config", "user.email", "test@example.invalid")
        gov.git("config", "commit.gpgSign", "false")
        gov.git("config", "core.hooksPath", ".githooks")
        gov.git("config", "core.autocrlf", "false")
        gov.git("commit", "-qm", "baseline", "--allow-empty")
        for branch in ("master", "dev"):
            gov.git("branch", branch)
        shutil.copytree(ROOT / ".githooks", ".githooks")
        for hook in Path(".githooks").iterdir():
            hook.chmod(0o755)
        tool = Path("tools/governance")
        tool.mkdir(parents=True)
        for src in (ROOT / tool).glob("*.py"):
            shutil.copyfile(src, tool / src.name)
        for name in ("pyproject.toml", "uv.lock", ".python-version"):
            shutil.copyfile(ROOT / tool / name, tool / name)
        gov.run(["install-hooks"])

    def invoke(self, *args, error=None):
        result = subprocess.run(["git", *args], capture_output=True, env=self.env)
        if error:
            self.assertNotEqual(0, result.returncode)
            self.assertIn(error, result.stderr)
        else:
            self.assertEqual(0, result.returncode, result.stderr)
            self.assertNotIn(b"Traceback", result.stderr)

    def test_topic_commits_preserve_preparation_and_unfinished_goal(self):
        Path("README.md").write_text("Small correction\n")
        gov.git("add", "README.md")
        self.invoke("commit", "-qm", "bad", error=b"conventional subject")
        self.invoke("commit", "-qm", "docs: Correct spelling")
        goal = Path(".agents/work/G01/current.md")
        goal.parent.mkdir(parents=True)
        goal.write_text("IMPLEMENTING")
        gov.snapshot_path().write_text("kept")
        Path("example.cpp").write_text("int example;\n")
        gov.git("add", "example.cpp")
        self.invoke("commit", "-qm", "feat: Add example")
        self.assertEqual("kept", gov.snapshot_path().read_text())
        self.assertEqual("IMPLEMENTING", goal.read_text())
        self.assertEqual(b"3", gov.git("rev-list", "--count", "HEAD").strip())

    def test_generated_output_and_temporary_work_are_excluded(self):
        for name in ("out/build.cache", ".agents/work/G01/current.md"):
            path = Path(name)
            path.parent.mkdir(parents=True)
            path.write_text("private")
            gov.git("add", "-f", name)
            self.invoke("commit", "-qm", "chore: Add record", error=name.encode())
            gov.git("restore", "--staged", name)

    def test_long_lived_branches_reject_direct_commits_and_default_merges(self):
        Path("file").write_text("example")
        gov.git("add", "file")
        self.invoke("commit", "-qm", "feat: Add example")
        for branch in ("dev", "master"):
            gov.git("switch", "-q", branch)
            before = gov.git("rev-parse", "HEAD")
            self.invoke("commit", "-qm", "fix: Direct change", "--allow-empty",
                        error=b"Protected branch")
            self.invoke("merge", "--no-edit", "feat/example", error=b"Protected branch")
            self.assertEqual(before, gov.git("rev-parse", "HEAD"))
            if Path(".git/MERGE_HEAD").exists():
                gov.git("merge", "--abort")
