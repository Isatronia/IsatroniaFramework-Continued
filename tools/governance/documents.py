"""Validate a supplied Git snapshot. Never fetch a missing target from disk."""
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
from html.parser import HTMLParser
import posixpath
import re
import unicodedata
from urllib.parse import unquote, urlsplit

from markdown_it import MarkdownIt
import yaml


LIMIT = 1500
ENTRY = "docs/architecture.md"
MARKDOWN = MarkdownIt("commonmark").enable("table")
HAN = re.compile("[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff\U00020000-\U0002fa1f\U00030000-\U0003347f]")
WORDS = re.compile(r"[^\W\d_]+|\d+")
HEADER = re.compile(r"\A---[ \t]*\n(.*?)^---[ \t]*(?:\n|$)", re.M | re.S)
GENERATED = {"schema", "revision", "state", "id", "base", "files", "writes",
             "index", "at", "commit", "previous",
             "owner", "authors", "depends", "level", "checkpoint", "reviewer",
             "sha256", "source_sha256", "translation_sha256"}


def _units(text):
    text, han = HAN.subn(" ", unicodedata.normalize("NFC", text))
    return han + len(WORDS.findall(text))


class _VisibleHTML(HTMLParser):
    def __init__(self):
        super().__init__()
        self.parts = []

    def handle_data(self, data):
        self.parts.append(data)


def _text(tokens):
    for token in tokens:
        if token.type in {"text", "code_inline", "code_block"}:
            yield token.content
        elif token.type == "html_block":
            parser = _VisibleHTML()
            parser.feed(token.content)
            parser.close()
            yield from parser.parts
        elif token.type in {"softbreak", "hardbreak"}:
            yield " "
        elif token.children:
            yield from _text(token.children)


def _metadata_units(node, seen, field=""):
    # Visit YAML aliases only once and avoid stringifying nested machine records.
    if id(node) in seen or field in GENERATED:
        return 0
    seen.add(id(node))
    if isinstance(node, yaml.MappingNode):
        return sum(_metadata_units(value, seen, key.value) for key, value in node.value
                   if isinstance(key, yaml.ScalarNode))
    if isinstance(node, yaml.SequenceNode):
        return sum(_metadata_units(value, seen, field) for value in node.value)
    text = node.value
    if field == "history":
        # Task transitions prefix a free-form reason with a revision and state.
        text = re.sub(r"^\d+ [A-Z_]+(?: |$)", "", text)
    return sum(_units(s) for s in _text(MARKDOWN.parse(text)))


def _parse(text):
    text = text.removeprefix("\ufeff").replace("\r\n", "\n")
    header = HEADER.match(text)
    metadata = 0
    if header:
        try:
            fields = yaml.compose(header[1], Loader=yaml.BaseLoader)
        except (yaml.YAMLError, ValueError, RecursionError):
            fields = None
        if isinstance(fields, yaml.MappingNode):
            metadata = _metadata_units(fields, set())
            text = text[header.end():]
    return metadata, MARKDOWN.parse(text)


def count(text: str) -> int:
    metadata, tokens = _parse(text)
    return metadata + sum(_units(s) for s in _text(tokens))


def _source(name):
    if name.endswith(".zh.md"):
        return name.removesuffix(".zh.md") + ".md"
    if name.endswith(".i18n.yaml"):
        return name.removesuffix(".i18n.yaml") + ".md"
    return name


def _translation(source):
    return source.removesuffix(".md") + ".zh.md"


def _formal(name):
    return name.startswith("docs/") and name.endswith(".md")


def _suffix_error(name):
    for suffix in (".i18n.yaml", ".zh.md", ".md"):
        if name.lower().endswith(suffix):
            return not name.endswith(suffix)
    return False


def _decode(data):
    return data.decode("utf-8").replace("\r\n", "\n")


def _record(files, source):
    translation = _translation(source)
    return {
        "schema": 1,
        "source": posixpath.basename(source),
        "translation": posixpath.basename(translation),
        "source_sha256": sha256(_decode(files[source]).encode()).hexdigest(),
        "translation_sha256": sha256(_decode(files[translation]).encode()).hexdigest(),
    }


def _anchors(tokens):
    # GitHub-style heading fragments, including repeated headings.
    anchors = {}
    for i, token in enumerate(tokens):
        if token.type != "heading_open":
            continue
        label = "".join(_text(tokens[i + 1].children)).lower()
        base = "".join(c for c in label if c in "-_ " or
                       unicodedata.category(c)[0] in "LMN").replace(" ", "-")
        slug = base
        suffix = 0
        while slug in anchors:
            suffix += 1
            slug = f"{base}-{suffix}"
        anchors[slug] = len(anchors)
    return anchors


@dataclass
class _Page:
    levels: list
    examples: list
    anchors: dict
    references: list


def _page(data):
    _, tokens = _parse(_decode(data))
    return _Page(
        [t.tag for t in tokens if t.type == "heading_open"],
        [(t.info, t.content) for t in tokens if t.type == "fence"],
        _anchors(tokens),
        [(t.type, t.attrGet("href" if t.type == "link_open" else "src"))
         for parent in tokens for t in parent.children or []
         if t.type in {"link_open", "image"}],
    )


def _target(name, url):
    parts = urlsplit(url)
    if len(parts.scheme) == 1:
        raise ValueError("expected a relative Markdown path")
    if parts.scheme or parts.netloc:
        return None
    path = unquote(parts.path, errors="strict")
    if path.startswith("/") or "\\" in path:
        raise ValueError("expected a relative Markdown path")
    target = posixpath.normpath(posixpath.join(posixpath.dirname(name), path)) if path else name
    return target, unquote(parts.fragment, errors="strict"), parts.query


def _inspect(files, *, pair=None, navigate=True):
    errors = []
    pages = {}

    def resolve(name):
        if name not in pages:
            pages[name] = _page(files[name])
        return pages[name]

    names = sorted(n for n in files if _formal(n) and (pair is None or _source(n) == pair))
    edges = {name: set() for name in names}
    targets = {}
    for name in names:
        try:
            page = resolve(name)
        except ValueError as exc:
            errors.append(f"{name}: {exc}")
            continue
        targets[name] = Counter()
        for kind, url in page.references:
            try:
                result = _target(name, url)
                if result is None:
                    targets[name][kind, url] += 1
                    continue
                target, fragment, query = result
                if target not in files:
                    raise ValueError("missing target or incorrect path case")
                if fragment and target.endswith(".md"):
                    anchors = resolve(target).anchors
                    if fragment not in anchors:
                        raise ValueError("unknown heading fragment")
                    if _formal(target):
                        fragment = anchors[fragment]  # Compare translated headings by position.
                if _formal(target):
                    if name.endswith(".zh.md") != target.endswith(".zh.md"):
                        if _source(target) != _source(name):
                            raise ValueError("cross-language link outside pair")
                        continue
                    if kind == "link_open":
                        edges[name].add(target)
                    target = _source(target)
                targets[name][kind, target, fragment, query] += 1
            except ValueError as exc:
                errors.append(f"{name}: {url}: {exc}")

    for source in targets:
        translation = _translation(source)
        if source.endswith(".zh.md") or translation not in targets:
            continue
        original, translated = pages[source], pages[translation]
        if original.levels != translated.levels:
            errors.append(f"{translation}: heading levels differ from {source}")
        if original.examples != translated.examples:
            errors.append(f"{translation}: fenced code differs from {source}")
        if targets[source] != targets[translation]:
            errors.append(f"{translation}: reference targets differ from {source}")

    if navigate:
        for root in (ENTRY, _translation(ENTRY)):
            if root not in edges:
                errors.append(f"{root}: missing architecture entry")
                continue
            seen = set()
            pending = [root]
            while pending:
                name = pending.pop()
                if name not in seen:
                    seen.add(name)
                    pending.extend(edges[name])
            for name in names:
                if name.endswith(".zh.md") == root.endswith(".zh.md") and name not in seen:
                    errors.append(f"{name}: unreachable from {root}")
    return errors


def links(files: dict[str, bytes]) -> list[str]:
    return _inspect(files)


def seal(files: dict[str, bytes], source: str) -> str:
    if not _formal(source) or _suffix_error(source) or _source(source) != source:
        raise ValueError(f"{source}: expected an English docs page")
    for name in (source, _translation(source)):
        if name not in files:
            raise ValueError(f"{name}: missing page")
        if count(_decode(files[name])) > LIMIT:
            raise ValueError(f"{name}: exceeds {LIMIT} units")
    errors = _inspect(files, pair=source, navigate=False)
    if errors:
        raise ValueError("\n".join(errors))
    return yaml.safe_dump(_record(files, source), allow_unicode=True, sort_keys=False)


def _verify(raw, expected):
    # Duplicate YAML keys must not silently replace a reviewed digest.
    node = yaml.compose(raw, Loader=yaml.SafeLoader)
    if not isinstance(node, yaml.MappingNode) or len(node.value) != len(expected):
        return False
    actual = yaml.safe_load(raw)
    return actual == expected and type(actual["schema"]) is int


def check(files: dict[str, bytes], changed: set[str]) -> list[str]:
    errors = links(files)
    sources = set()
    for name in sorted(files):
        if name.startswith("docs/") and _suffix_error(name):
            errors.append(f"{name}: use lowercase .md, .zh.md or .i18n.yaml")
        if name.startswith("docs/") and name.endswith((".md", ".i18n.yaml")):
            sources.add(_source(name))
        if _formal(name) or (name in changed and name.lower().endswith(".md")):
            try:
                size = count(_decode(files[name]))
                if size > LIMIT:
                    errors.append(f"{name}: {size} units exceeds {LIMIT}, split the page")
            except ValueError as exc:
                errors.append(f"{name}: {exc}")
    for source in sorted(sources):
        sidecar = source.removesuffix(".md") + ".i18n.yaml"
        missing = [n for n in (source, _translation(source), sidecar) if n not in files]
        if missing:
            errors.extend(f"{name}: missing pair member" for name in missing)
            continue
        try:
            if not _verify(_decode(files[sidecar]), _record(files, source)):
                errors.append(f"{sidecar}: invalid schema, filenames or stale SHA-256")
        except (ValueError, yaml.YAMLError, RecursionError) as exc:
            errors.append(f"{sidecar}: {exc}")
    return errors
