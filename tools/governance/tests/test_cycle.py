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
        tasks.main("transition G05 APPROVED".split())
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
