"""A small Markdown to HTML converter for the docs pages. Standard library only.

It covers what the repository's Markdown uses: ATX headings, paragraphs, fenced
code, pipe tables, nested bullet and numbered lists, block quotes, rules, code
spans, links, images, bold and italics. Raw HTML is escaped, not passed through,
except the <details> and <summary> lines of a fold and comments on a line of
their own, which are dropped.

    render(text, link=fn, image=fn) -> Doc(html, headings, text)

`link(url)` rewrites every link target (return None to keep it as written).
`image(src, alt)` returns the HTML for an image, or None to show only its alt
text. A paragraph that is just one image becomes a <figure>.
Headings get GitHub-style ids, so "5a. Host functions" becomes
"5a-host-functions" and links written for GitHub keep working.
"""

from __future__ import annotations

import html
import re
from dataclasses import dataclass, field
from typing import Callable, Optional

LinkFn = Callable[[str], Optional[str]]
ImageFn = Callable[[str, str], Optional[str]]


@dataclass
class Heading:
    level: int
    id: str
    text: str


@dataclass
class Doc:
    html: str
    headings: list[Heading] = field(default_factory=list)
    sections: list[dict] = field(default_factory=list)   # [{id, title, text}] plain text per heading, for search


def slug(text: str) -> str:
    """GitHub's heading anchor: lower case, punctuation dropped, spaces to dashes."""
    s = re.sub(r"<[^>]+>", "", text).strip().lower()
    s = re.sub(r"[^\w\- ]", "", s)
    return s.replace(" ", "-")


def strip_inline(text: str) -> str:
    """Inline Markdown to plain text."""
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = re.sub(r"(\*\*|__|`)", "", text)
    text = re.sub(r"(?<!\w)[*_](\S[^*_]*?)[*_](?!\w)", r"\1", text)
    return text.replace("\\|", "|").replace("\\", "")


class _Inline:
    CODE = re.compile(r"(`+)(.+?)\1", re.S)
    LINK = re.compile(r"(!?)\[((?:[^\[\]]|\[[^\]]*\])*)\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")

    def __init__(self, link: LinkFn, image: ImageFn):
        self.link = link
        self.image = image

    def __call__(self, text: str) -> str:
        # Code spans and links are swapped for placeholders first, so nothing inside them is touched.
        spans: list[str] = []
        text = self.run(text, spans)
        while "\x00" in text:
            text = re.sub(r"\x00(\d+)\x00", lambda m: spans[int(m.group(1))], text)
        return text

    def run(self, text: str, spans: list[str]) -> str:
        def keep(s: str) -> str:
            spans.append(s)
            return f"\x00{len(spans) - 1}\x00"

        text = self.CODE.sub(lambda m: keep(f"<code>{html.escape(m.group(2).strip(), quote=False)}</code>"), text)
        text = re.sub(r"\\([\\`*_{}\[\]()#+\-.!|<>])", lambda m: keep(html.escape(m.group(1))), text)

        def link(m: re.Match) -> str:
            if m.group(1):
                img = self.image(m.group(3), m.group(2))
                return keep(img if img is not None else html.escape(m.group(2)))
            url = m.group(3)
            new = self.link(url)
            href = url if new is None else new
            attrs = ' target="_blank" rel="noopener"' if href.startswith("http") else ""
            return keep(f'<a href="{html.escape(href)}"{attrs}>{self.run(m.group(2), spans)}</a>')

        text = self.LINK.sub(link, text)
        text = re.sub(r"<(https?://[^>\s]+)>", lambda m: keep(f'<a href="{html.escape(m.group(1))}" target="_blank" rel="noopener">{html.escape(m.group(1))}</a>'), text)
        text = html.escape(text, quote=False)
        text = re.sub(r"\*\*(\S.*?\S|\S)\*\*", r"<strong>\1</strong>", text)
        text = re.sub(r"(?<![\w*])\*(\S.*?\S|\S)\*(?![\w*])", r"<em>\1</em>", text)
        text = re.sub(r"(?<![\w_])_(\S.*?\S|\S)_(?![\w_])", r"<em>\1</em>", text)
        return text


def _split_row(line: str) -> list[str]:
    line = line.strip()
    if line.startswith("|"):
        line = line[1:]
    if line.endswith("|") and not line.endswith("\\|"):
        line = line[:-1]
    cells, cur, i = [], "", 0
    while i < len(line):
        c = line[i]
        if c == "\\" and i + 1 < len(line) and line[i + 1] == "|":
            cur += "\\|"
            i += 2
            continue
        if c == "`":                             # a pipe inside a code span is not a separator
            j = line.find("`", i + 1)
            if j > 0:
                cur += line[i:j + 1].replace("\\|", "|")   # GitHub unescapes \| in code spans in tables
                i = j + 1
                continue
        if c == "|":
            cells.append(cur.strip())
            cur = ""
        else:
            cur += c
        i += 1
    cells.append(cur.strip())
    return cells


LIST_ITEM = re.compile(r"^( *)([*+-]|\d+[.)])\s+(.*)$")
FOLD = re.compile(r"^\s*(<details>|</details>|<summary>[^<]*</summary>)\s*$")
RELEASE_MARK = re.compile(r"\s*(#|//) x-release-please-version\s*$")   # for the release bot, not for readers
COMMENT = re.compile(r"^\s*<!--.*-->\s*$")
FENCE = re.compile(r"^( *)(```+|~~~+)\s*([\w+#.-]*)\s*(.*)$")


class _Blocks:
    def __init__(self, link: LinkFn, image: ImageFn):
        self.inline = _Inline(link, image)
        self.headings: list[Heading] = []
        self.ids: dict[str, int] = {}
        self.sections: list[dict] = [{"id": "", "title": "", "text": []}]

    def add_text(self, text: str) -> None:
        if text:
            self.sections[-1]["text"].append(text)

    def heading_id(self, text: str) -> str:
        base = slug(text)
        n = self.ids.get(base, 0)
        self.ids[base] = n + 1
        return base if n == 0 else f"{base}-{n}"

    def render(self, lines: list[str]) -> str:
        out: list[str] = []
        i = 0
        while i < len(lines):
            line = lines[i]
            if not line.strip() or FOLD.match(line) or COMMENT.match(line):
                # A <details> fold keeps a long run of examples short on GitHub. The site shows the
                # code inside as it is (code blocks marked "tab" become tabs), so the fold goes.
                i += 1
                continue
            if m := FENCE.match(line):
                indent, fence, lang, meta = len(m.group(1)), m.group(2), m.group(3).lower(), m.group(4).strip()
                body = []
                i += 1
                while i < len(lines) and not lines[i].strip().startswith(fence):
                    line_i = lines[i]
                    body.append(line_i[indent:] if not line_i[:indent].strip() else line_i.lstrip())
                    i += 1
                i += 1
                code = "\n".join(RELEASE_MARK.sub("", line) for line in body)
                attrs = f' data-lang="{html.escape(lang)}"' + (f' data-meta="{html.escape(meta)}"' if meta else "")
                out.append(f'<pre class="code-block"{attrs}><code>{html.escape(code, quote=False)}</code></pre>')
                continue
            if m := re.match(r"^(#{1,6})\s+(.*?)\s*#*\s*$", line):
                level, raw = len(m.group(1)), m.group(2)
                plain = strip_inline(raw)
                hid = self.heading_id(plain)
                self.headings.append(Heading(level, hid, plain))
                self.sections.append({"id": hid, "title": plain, "level": level, "text": []})
                out.append(f'<h{level} id="{hid}">{self.inline(raw)}</h{level}>')
                i += 1
                continue
            if re.match(r"^ {0,3}([-*_])( *\1){2,}\s*$", line):
                out.append("<hr>")
                i += 1
                continue
            if line.lstrip().startswith(">"):
                quote = []
                while i < len(lines) and lines[i].lstrip().startswith(">"):
                    quote.append(re.sub(r"^\s*> ?", "", lines[i]))
                    i += 1
                alert = re.match(r"^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*$", quote[0].strip()) if quote else None
                if alert:   # GitHub's alert syntax: > [!WARNING]
                    kind = alert.group(1)
                    tone = "warn" if kind in ("WARNING", "CAUTION", "IMPORTANT") else "note"
                    out.append(f'<div class="callout callout-{tone}" role="note"><p class="callout-title">'
                               f'<svg class="icon" aria-hidden="true"><use href="#i-{"alert" if tone == "warn" else "info"}"/></svg>{kind.title()}</p>'
                               f"{self.render(quote[1:])}</div>")
                else:
                    out.append(f"<blockquote>{self.render(quote)}</blockquote>")
                continue
            if "|" in line and i + 1 < len(lines) and re.match(r"^\s*\|?\s*:?-{2,}:?\s*(\|\s*:?-{2,}:?\s*)*\|?\s*$", lines[i + 1]):
                head = _split_row(line)
                aligns = []
                for c in _split_row(lines[i + 1]):
                    aligns.append("center" if c.startswith(":") and c.endswith(":") else "right" if c.endswith(":") else "")
                i += 2
                rows = []
                while i < len(lines) and "|" in lines[i] and lines[i].strip():
                    rows.append(_split_row(lines[i]))
                    i += 1

                def cell(tag: str, text: str, k: int) -> str:
                    a = f' style="text-align:{aligns[k]}"' if k < len(aligns) and aligns[k] else ""
                    self.add_text(strip_inline(text))
                    return f"<{tag}{a}>{self.inline(text)}</{tag}>"

                thead = "".join(cell("th", c, k) for k, c in enumerate(head))
                tbody = "".join("<tr>" + "".join(cell("td", c, k) for k, c in enumerate(r)) + "</tr>" for r in rows)
                empty_head = not any(c.strip() for c in head)
                out.append('<div class="table-wrap"><table>' + ("" if empty_head else f"<thead><tr>{thead}</tr></thead>") + f"<tbody>{tbody}</tbody></table></div>")
                continue
            if m := LIST_ITEM.match(line):
                i, block = self.list(lines, i, len(m.group(1)))
                out.append(block)
                continue
            para = []
            while i < len(lines) and lines[i].strip() and not FENCE.match(lines[i]) and not re.match(r"^#{1,6}\s", lines[i]) \
                    and not lines[i].lstrip().startswith(">") and not (para and LIST_ITEM.match(lines[i])):
                para.append(lines[i].strip())
                i += 1
            text = " ".join(para)
            self.add_text(strip_inline(text))
            body = self.inline(text)
            if _Inline.LINK.fullmatch(text) and text.startswith("!") and body.startswith("<"):
                out.append(f'<figure class="doc-figure">{body}</figure>')
            else:
                out.append(f"<p>{body}</p>")
        return "\n".join(out)

    def list(self, lines: list[str], i: int, indent: int) -> tuple[int, str]:
        first = LIST_ITEM.match(lines[i])
        ordered = first.group(2)[0].isdigit()
        start = int(first.group(2)[:-1]) if ordered else 1
        items: list[str] = []
        while i < len(lines):
            m = LIST_ITEM.match(lines[i])
            if not m or len(m.group(1)) != indent or m.group(2)[0].isdigit() != ordered:
                break
            content_indent = len(m.group(1)) + len(m.group(2)) + 1
            body = [m.group(3)]
            i += 1
            while i < len(lines):
                nxt = lines[i]
                if not nxt.strip():
                    # A blank line continues the item only if indented content follows.
                    j = i + 1
                    while j < len(lines) and not lines[j].strip():
                        j += 1
                    if j < len(lines) and len(lines[j]) - len(lines[j].lstrip()) >= content_indent:
                        body.extend([""] * (j - i))
                        i = j
                        continue
                    break
                lead = len(nxt) - len(nxt.lstrip())
                if lead < content_indent and (LIST_ITEM.match(nxt) or lead <= indent):
                    if LIST_ITEM.match(nxt) or not body[-1]:
                        break
                    if lead <= indent and (FENCE.match(nxt) or nxt.lstrip().startswith(("#", ">", "|"))):
                        break
                body.append(nxt[min(lead, content_indent):])
                i += 1
            if len(body) == 1 or (not any(not b.strip() for b in body) and not any(LIST_ITEM.match(b) or FENCE.match(b) for b in body[1:])):
                text = " ".join(b.strip() for b in body)
                self.add_text(strip_inline(text))
                items.append(f"<li>{self.inline(text)}</li>")
            else:
                inner = self.render(body)
                # Tight items: unwrap a lone leading paragraph.
                if not any(not b.strip() for b in body):
                    inner = re.sub(r"^<p>(.*?)</p>", r"\1", inner, count=1, flags=re.S)
                items.append(f"<li>{inner}</li>")
            while i < len(lines) and not lines[i].strip():
                j = i + 1
                if j < len(lines) and (m2 := LIST_ITEM.match(lines[j])) and len(m2.group(1)) == indent:
                    i = j
                else:
                    break
        tag = "ol" if ordered else "ul"
        attr = f' start="{start}"' if ordered and start != 1 else ""
        return i, f"<{tag}{attr}>" + "".join(items) + f"</{tag}>"


def render(text: str, link: LinkFn = lambda url: None, image: ImageFn = lambda src, alt: None) -> Doc:
    """Markdown to HTML."""
    lines = text.replace("\r\n", "\n").replace("\t", "    ").split("\n")
    b = _Blocks(link, image)
    out = b.render(lines)
    sections = [{**sec, "text": " ".join(sec["text"])} for sec in b.sections if sec["text"] or sec["id"]]
    return Doc(out, b.headings, sections)
