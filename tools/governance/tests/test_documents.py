"""Exercise documentation checks against in-memory Git snapshots."""
from hashlib import sha256
from pathlib import Path
import sys
import unittest

import yaml

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import documents


EN = "docs/architecture.md"
ZH = "docs/architecture.zh.md"
LOCK = "docs/architecture.i18n.yaml"


def sealed(files):
    result = dict(files)
    for path in files:
        if path.startswith("docs/") and path.endswith(".md") and not path.endswith(".zh.md"):
            result[path[:-3] + ".i18n.yaml"] = documents.seal(files, path).encode()
    return result


class CountTests(unittest.TestCase):
    def test_mixed_words_digits_and_han_extensions(self):
        self.assertEqual(8, documents.count("中文𠀀A12 + B64 café"))
        self.assertEqual(2, documents.count("e\u0301lan 2026"))

    def test_rendered_markdown_includes_labels_and_inline_code(self):
        text = """# Heading

| title | 列 |
| --- | --- |
| [two words](https://example.net/a/b) | `foo_123` |

![图](ignored.png)

~~~cpp
ignored words
~~~
"""
        self.assertEqual(8, documents.count(text))
        self.assertEqual(3, documents.count("<div>Hi **there** 123</div>"))
        self.assertEqual(2, documents.count("    indented prose"))

    def test_metadata_counts_prose_only(self):
        text = """---
schema: 1
base: b00a55
writes: [docs/page.md]
files: {src.cpp: 8255}
description: >
  Count 这个
criteria: "[see](../target.md)"
---
# Hi"""
        self.assertEqual(5, documents.count(text.replace("\n", "\r\n")))
        self.assertEqual(3, documents.count("---\nfirst line\n---\nbody"))

    def test_metadata_ignores_generated_history_but_counts_reasons(self):
        text = """---
index: e67a
previous: IMPLEMENTING
history: ["1 PROPOSED", "2 APPROVED 可行"]
reviews:
  - {revision: 2, reviewer: someone, at: 0fa, evidence: "tests passed"}
---
"""
        self.assertEqual(4, documents.count(text))


class PairTests(unittest.TestCase):
    def setUp(self):
        self.files = sealed({EN: b"# Title\n", ZH: "# 标题\n".encode()})

    def test_exact_schema_hashes_and_line_endings(self):
        record = yaml.safe_load(self.files[LOCK])
        self.assertEqual(record, {
            "schema": 1, "source": "architecture.md", "translation": "architecture.zh.md",
            "source_sha256": sha256(self.files[EN]).hexdigest(),
            "translation_sha256": sha256(self.files[ZH]).hexdigest(),
        })
        self.files[EN] = b"# Title\r\n"
        self.assertEqual([], documents.check(self.files, set()))
        self.files[EN] = b"# Title"
        self.assertIn("SHA-256", str(documents.check(self.files, set())))

    def test_either_page_can_invalidate_a_seal(self):
        for page in [EN, ZH]:
            changed = self.files | {page: self.files[page] + b"Edited."}
            self.assertIn(LOCK, str(documents.check(changed, set())))
            self.assertEqual([], documents.check(sealed(changed), set()))

    def test_missing_or_invalid_members(self):
        for name in [EN, ZH, LOCK]:
            with self.subTest(name=name):
                incomplete = dict(self.files)
                del incomplete[name]
                self.assertIn(name, str(documents.check(incomplete, {name})))
                self.assertTrue(documents.check(self.files | {name: b"\xff"}, set()))
        for bad in [b"[]", b"schema: [", self.files[LOCK] + b"schema: 1\n",
                    self.files[LOCK].replace(b"schema: 1", b"schema: true"),
                    self.files[LOCK].replace(b"architecture.md", b"other.md")]:
            self.assertIn(LOCK, str(documents.check(self.files | {LOCK: bad}, set())))
        self.assertTrue(documents.check(self.files | {"docs/old.i18n.yaml": b""}, set()))

    def test_explicit_sealing_requires_complete_english_source(self):
        for invalid in [ZH, LOCK, "notes.md", "docs/missing.md"]:
            with self.assertRaises(ValueError):
                documents.seal(self.files, invalid)
        with self.assertRaises(ValueError):
            documents.seal({EN: b""}, EN)

    def test_incorrect_suffix_case_cannot_hide_orphan_pages(self):
        for suffix in [".MD", ".Zh.md", ".ZH.MD", ".I18N.YAML"]:
            name = f"docs/unreachable{suffix}"
            self.assertIn("lowercase", str(documents.check(self.files | {name: b""}, set())))
            with self.assertRaises(ValueError):
                documents.seal(self.files | {name: b""}, name)

    def test_limit_covers_all_formal_and_changed_other_markdown(self):
        other = ".agents/skills/sample/SKILL.md"
        files = self.files | {other: b"a " * 1500}
        self.assertEqual([], documents.check(files, {other}))
        files[other] += b"one"
        self.assertEqual([], documents.check(files, {"deleted.md"}))
        self.assertIn("1501", str(documents.check(files, {other})))
        files[ZH] = ("字" * 1501).encode()
        self.assertIn("1501", str(documents.check(files, set())))
        with self.assertRaisesRegex(ValueError, "1500"):
            documents.seal(files, EN)

    def test_heading_sequence_and_fenced_examples(self):
        en = b"# Page\n\n## Example\n\n```cpp\nint x;\n```\n"
        zh = "# 页面\n\n## 示例\n\n```cpp\nint x;\n```\n".encode()
        self.assertEqual([], documents.check(sealed({EN: en, ZH: zh}), set()))
        for old, new in [(b"##", b"###"), (b"x;", b"y;"), (b"cpp", b"html")]:
            with self.assertRaises(ValueError):
                documents.seal({EN: en, ZH: zh.replace(old, new)}, EN)


class NavigationTests(unittest.TestCase):
    def setUp(self):
        self.files = {
            EN: b"# Home\n[Switch](architecture.zh.md) [Next](s/one.md#part-1)",
            ZH: "# 入口\n[English](architecture.md) [转到](s/one.zh.md#节-1)".encode(),
            "docs/s/one.md": b"# Module\n## Part\n## Part\n[Home](../architecture.md)",
            "docs/s/one.zh.md": "# 模块\n## 节\n## 节\n[入口](../architecture.zh.md)".encode(),
        }

    def test_switches_cycles_translated_anchors_and_source_links(self):
        self.files["src/Foo Bar.h"] = b""
        for name in (EN, ZH):
            self.files[name] += b" [src](../src/Foo%20Bar.h#L20) [www](https://example.com/x)"
        self.assertEqual([], documents.check(sealed(self.files), set()))

    def test_invalid_reference_targets(self):
        for target, expected in [
            (b"s/One.md", "missing target"),
            (b"s/one.zh.md", "cross-language"),
            (b"/docs/s/one.md", "relative"),
            (b"C:/docs/s/one.md", "relative"),
            (b"s/one.md#missing", "unknown heading"),
            (b"s/one.md#part", "reference targets"),
            (b"https://example.com", "unreachable"),
        ]:
            with self.subTest(target=target):
                files = self.files | {EN: self.files[EN].replace(b"s/one.md#part-1", target)}
                self.assertIn(expected, str(documents.links(files)))

    def test_image_and_external_references_do_not_create_edges(self):
        files = self.files | {EN: b"![Image](s/one.md)", ZH: b"![Image](s/one.zh.md)"}
        self.assertEqual(2, len(documents.links(files)))
        files = self.files | {EN: b"[External](https://example.org/docs/s/one.md)"}
        self.assertIn("unreachable", str(documents.links(files)))
        self.assertEqual(2, len(documents.links({})))
