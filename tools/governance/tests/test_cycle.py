"""The first release must close migrated proposals without recycling live IDs."""
from pathlib import Path
import unittest

import test_release as fixture
from test_release import gov, storage, tasks


class MigrationCycle(unittest.TestCase):
    def test_proposal_blocks_release_until_explicit_disposition(self):
        repo = fixture.Release()
        self.addCleanup(repo.doCleanups)
        repo.setUp()
        old = Path(".agents/work/G05/current.md")
        old.parent.mkdir(parents=True)
        old.write_text("---\nschema: 1\nid: G05\nstate: PROPOSED\nbranch: feat/old\n"
                       "revision: 1\nhistory: []\nwrites: []\nlevel: L2\ncriteria: AC-01\n"
                       "base: " + tasks.dev() + "\n---\n# Legacy\n")
        gov.git("switch", "-qc", "feat/old")
        self.assertEqual("PROPOSED", tasks.main(["status", "G05"])["goal"]["state"])
        gov.git("switch", "-q", "dev")
        # The ignored legacy directory is present in actual repositories.
        with Path(".git/info/exclude").open("a") as stream:
            stream.write("\n/.agents/work/\n")
        with self.assertRaisesRegex(ValueError, "Open goal"):
            repo.publish()
        gov.git("switch", "-q", "feat/old")
        tasks.main("add G05 T01 --title Draft --criteria AC01".split())
        for command, error in (
            ("assign G05 T01 --owner early --writes x.cpp", "Approve or cancel"),
            ("add G05 T02 --title Draft --criteria AC01 --owner early --writes x.cpp", "unassigned"),
            ("transition G05 BLOCKED --reason pending", "Approve or cancel"),
        ):
            with self.subTest(command=command), self.assertRaisesRegex(ValueError, error):
                tasks.main(command.split())
        with storage.lock():
            path = storage.root() / "G05/current.md"
            record, body = tasks.read(path)
            record.update(state="BLOCKED", previous="PROPOSED")
            tasks.save(path, record, body)
        with self.assertRaisesRegex(ValueError, "Restore"):
            tasks.main("rebase G05 --reason moved".split())
        tasks.main("transition G05 PROPOSED".split())
        with self.assertRaisesRegex(ValueError, "Explicit approval"):
            tasks.main("transition G05 APPROVED".split())
        tasks.main("transition G05 APPROVED --approved".split())
        approved = tasks.main(["status", "G05"])["goal"]
        self.assertEqual(("APPROVED", "user", "Legacy"),
                         (approved["state"], approved["approval"], approved["title"]))
        tasks.main("transition G05 CANCELLED --reason withdrawn".split())
        gov.git("switch", "-qc", "feat/new")
        self.assertEqual("G06", repo.create()["id"])
        tasks.main("transition G06 CANCELLED --reason withdrawn".split())
        gov.git("switch", "-q", "dev")
        repo.publish()
        with storage.lock():
            self.assertEqual([], list(storage.root().iterdir()))
        gov.git("switch", "-qc", "feat/fresh")
        self.assertEqual("G01", repo.create()["id"])


class Proposals(unittest.TestCase):
    def setUp(self):
        self.repo = fixture.Release()
        self.addCleanup(self.repo.doCleanups)
        self.repo.setUp()
        self.run_task("propose AUTO --title Draft --criteria AC01")

    def run_task(self, command):
        return tasks.main(command.split())

    def test_unbound_revision_and_approval(self):
        self.run_task("add G01 T01 --title Example --criteria AC01")
        for command, error in (
            ("propose AUTO --title Test --criteria AC01 --approved", "Use propose AUTO"),
            ("propose AUTO --title Test --criteria AC01 --writes file", "Use propose AUTO"),
            ("assign G01 T01 --owner test --writes file", "Invalid proposal action"),
            ("add G01 T02 --title Early --criteria AC01 --owner test", "unassigned"),
            ("transition G01 APPROVED --approved", "Use a feature branch"),
            ("transition G01 DOCUMENTED", "Explicit approval"),
            ("transition G01 BLOCKED --reason pending", "Explicit approval"),
            ("rebase G01 --reason test", "Proposals must be approved"),
            ("revise G01 --criteria AC02 --reason replace", "Preserve existing criterion"),
            ("revise G01 --level L1 --reason lower", "L1 cannot have child tasks"),
        ):
            with self.subTest(command=command), self.assertRaisesRegex(ValueError, error):
                self.run_task(command)
        draft = self.run_task("revise G01 --title Updated --criteria AC01 --reason detail")
        self.assertEqual("Draft", draft["revisions"][0]["title"])
        self.assertEqual("PROPOSED", draft["state"])
        self.assertIsNone(draft["branch"])
        self.assertFalse(self.run_task("resume G01")["branch_changed"])
        self.assertEqual({}, self.run_task("resume G01")["owners"])
        with self.assertRaisesRegex(ValueError, "Open goal"):
            self.repo.publish()
        self.repo.change("next")
        gov.git("switch", "-qc", "feat/implementation")
        with self.assertRaisesRegex(ValueError, "Explicit approval"):
            self.run_task("transition G01 APPROVED")
        approved = self.run_task("transition G01 APPROVED --approved")
        self.assertEqual(("APPROVED", "feat/implementation", tasks.dev()),
                         (approved["state"], approved["branch"], approved["base"]))
        self.assertEqual({"T01": "PENDING"}, self.run_task("status G01")["tasks"])
        with self.assertRaisesRegex(ValueError, "Only unbound proposals"):
            self.run_task("revise G01 --title Late --reason test")

    def test_level_and_questions_revision(self):
        self.run_task("revise G01 --level L1 --reason narrow")
        same = self.run_task("revise G01 --title New --reason rename")
        self.assertEqual("L1", same["level"])
        revised = self.run_task("revise G01 --level L2 --questions Q01 --reason expand")
        self.assertEqual(("L2", ["Q01"]), (revised["level"], revised["questions"]))
        previous = revised["revisions"][-1]
        self.assertEqual(("L1", []), (previous["level"], previous["questions"]))
        for option, error in (("--questions Q01 Q01", "Duplicate question"),
                              ("--questions Q02", "Preserve existing question"),
                              ("--questions Q1", "Invalid Q ID"),
                              ("--title Other --depends T01", "Unsupported revision")):
            with self.subTest(option=option), self.assertRaisesRegex(ValueError, error):
                self.run_task("revise G01 --reason test " + option)
        self.assertEqual(revised, self.run_task("status G01")["goal"])

    def test_approval_requires_unused_clean_topic_at_dev(self):
        approve = "transition G01 APPROVED --approved"
        gov.git("branch", "feat/behind")
        self.repo.change("advance dev")
        gov.git("switch", "-q", "feat/behind")
        with self.assertRaisesRegex(ValueError, "Merge dev into the feature branch first"):
            self.run_task(approve)
        gov.git("switch", "-qc", "feat/ahead", "dev")
        self.repo.change("ahead")
        with self.assertRaisesRegex(ValueError, "Use a clean topic at dev"):
            self.run_task(approve)
        gov.git("switch", "-qc", "feat/occupied", "dev")
        readme = Path("README.md")
        original = readme.read_bytes()
        readme.write_bytes(b"dirty")
        with self.assertRaisesRegex(ValueError, "Use a clean topic at dev"):
            self.run_task(approve)
        readme.write_bytes(original)
        self.repo.create()
        with self.assertRaisesRegex(ValueError, "Use a separate branch"):
            self.run_task(approve)
        self.assertEqual("PROPOSED", self.run_task("status G01")["goal"]["state"])

    def test_cancel_and_l1_ownership(self):
        self.run_task("transition G01 CANCELLED --reason withdrawn")
        second = self.run_task("propose AUTO --title Second --criteria AC01 --level L1")
        self.assertEqual("G02", second["id"])
        gov.git("switch", "-qc", "feat/new")
        with self.assertRaisesRegex(ValueError, "Only L1 requires"):
            self.run_task("transition G02 APPROVED --approved")
        self.run_task("transition G02 APPROVED --approved --writes file")
        self.assertIn("file", self.run_task("resume G02")["owners"])
