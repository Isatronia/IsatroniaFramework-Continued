"""Run the checked-in hook entry points without touching the developer's index."""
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
    def test_commit_rejection_retry_and_cleanup(self):
        self.enterContext(chdir(self.enterContext(TemporaryDirectory())))
        env = os.environ.copy()
        env.pop("VIRTUAL_ENV", None)
        env.pop("UV_PROJECT_ENVIRONMENT", None)
        env["UV_OFFLINE"] = "1"
        gov.git("init", "-q")
        gov.git("config", "user.name", "Local check")
        gov.git("config", "user.email", "test@example.invalid")
        gov.git("config", "commit.gpgSign", "false")
        gov.git("config", "core.hooksPath", ".githooks")
        gov.git("config", "core.autocrlf", "false")
        Path("docs").mkdir()
        for name in ("architecture.md", "architecture.zh.md"):
            Path("docs", name).write_text("# Index\n")
        gov.run(["i18n", "write", "docs/architecture.md", "--reviewed"])
        gov.git("add", "docs")
        gov.git("commit", "-qm", "baseline")
        shutil.copytree(ROOT / ".githooks", ".githooks")
        for hook in Path(".githooks").iterdir():
            hook.chmod(0o755)
        tool = Path("tools/governance")
        tool.mkdir(parents=True)
        for name in ("gov.py", "gates.py", "tasks.py", "documents.py", "pyproject.toml",
                     "uv.lock", ".python-version"):
            shutil.copyfile(ROOT / tool / name, tool / name)
        gov.git("config", "--unset", "core.hooksPath")
        gov.run(["install-hooks"])
        Path("README.md").write_text("Small correction\n")
        gov.git("add", "README.md")

        def commit(message):
            return subprocess.run(["git", "commit", "-qm", message], env=env, capture_output=True)

        self.assertIn(b"Missing preparation", commit("docs: Check").stderr)
        gov.run(["prepare", "--level", "L0", "--reason", "Spelling"])
        self.assertIn(b"Verification:", commit("docs: Check").stderr)
        self.assertTrue(gov.snapshot_path().exists())
        result = commit("docs: Correct spelling\n\nVerification: read diff\nDocs-Impact: Spelling")
        self.assertEqual(0, result.returncode, result.stderr)
        self.assertFalse(gov.snapshot_path().exists(), result.stderr)
        self.assertEqual(b"2", gov.git("rev-list", "--count", "HEAD").strip())
