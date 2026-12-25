#!/usr/bin/env python3
"""Single source of truth for the numbers shown in README.md and docs/index.html.

Line counts and source sizes are read from the files in this repository.
Compiled/emitted sizes (binaries, Java classes) are recorded below because
they depend on a build; update them here after rebuilding a station.

Usage:
  python3 tools/update_stats.py          # rewrite stats in README + docs page
  python3 tools/update_stats.py --check  # exit 1 if the files are out of date
"""
import json
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
DOCS = ROOT / "docs" / "index.html"

# key, order in the README table, era, language, station link, recorded build size
STATIONS = [
    dict(key="asm", doc_name="assembly", n=1, era="The deep past", lang="x86-64 Assembly", link="[`asm/`](asm/)",
         sources=["asm/2048.s"], size=13104, stat="Binary", count_label="", readme_lines=None),
    dict(key="c", n=2, era="c. 2006", lang="C", link="[`c/`](c/)",
         sources=["c/main.c"], size=21768, stat="Binary"),
    dict(key="cpp", doc_name="c++", n=3, era="c. 2010", lang="C++", link="[`cpp/`](cpp/)",
         sources=["cpp/main.cpp"], size=45696, stat="Binary"),
    dict(key="java", n=4, era="c. 2012", lang="Java", link="[`java/`](java/)",
         sources=["java/Main.java"], size=24637, stat="Bytecode", size_note="+ JVM"),
    dict(key="web", n=5, era="c. 2016", lang="JavaScript + Canvas", link="[`web/`](web/)",
         sources=["web/index.html"], size=None, stat="Whole file", count_label=""),
    dict(key="python", n=6, era="c. 2022", lang="Python + Pygame",
         link="[`main.py`](https://github.com/danielsolo707/pygame-2048/blob/main/main.py) + [`game/`](https://github.com/danielsolo707/pygame-2048/tree/main/game)",
         sources=["main.py", "game/*.py"], size=None, stat="Source", size_note="+ Pygame"),
    dict(key="go", n=7, era="The modern era", lang="Go", link="[`go-or-ts/`](go-or-ts/)",
         sources=["go-or-ts/main.go", "go-or-ts/game.go"], test_sources=["go-or-ts/game_test.go"],
         size=1605784, stat="Static binary", count_label="+ {tests} tests"),
    dict(key="rust", n=8, era="2026", lang="Rust", link="[`rust/`](rust/)",
         sources=["rust/src/main.rs"], size=377816, stat="Binary", count_label="incl. tests"),
    dict(key="blood", n=9, era="2026, pre-alpha", lang="Blood 0.0.23", link="[`blood/`](blood/)",
         sources=["blood/main.blood"], size=243976, stat="Binary"),
]
# names used in the size-comparison chart on the docs page
CHART_NAME = {
    "asm": "Assembly", "python": "Python src ★", "web": "Web file", "c": "C",
    "java": "Java classes", "cpp": "C++", "blood": "Blood", "rust": "Rust", "go": "Go",
}
CHART_YEAR = {
    "asm": "deep past", "python": "~2022", "web": "~2016", "c": "~2006",
    "java": "~2012", "cpp": "~2010", "blood": "2026", "rust": "2026", "go": "modern era",
}
SORT_KEY = {"asm": "assembly", "web": "web", "java": "java", "python": "python",
            "cpp": "c++", "blood": "blood", "rust": "rust", "go": "go", "c": "c"}


def read_lf_bytes(path: Path) -> bytes:
    return path.read_bytes().replace(b"\r\n", b"\n")


def count_lines(path: Path) -> int:
    data = read_lf_bytes(path)
    if not data:
        return 0
    return data.count(b"\n") + (0 if data.endswith(b"\n") else 1)


def expand(pattern: str):
    if any(ch in pattern for ch in "*?["):
        return sorted(ROOT.glob(pattern))
    return [ROOT / pattern]


def station_numbers(st: dict) -> dict:
    files = [p for pattern in st["sources"] for p in expand(pattern)]
    lines = sum(count_lines(p) for p in files)
    if st["size"] is None:
        size = sum(len(read_lf_bytes(p)) for p in files)
    else:
        size = st["size"]
    tests = None
    if st.get("test_sources"):
        tests = sum(count_lines(p) for pattern in st["test_sources"] for p in expand(pattern))
    return dict(st, lines_value=lines, tests_value=tests, size_value=size)


def width_pct(size: int) -> str:
    # log scale from 1 KB (1,000 B) to 2 MB (2,000,000 B)
    w = 100.0 * math.log10(size / 1000.0) / math.log10(2000.0)
    return f"{max(0.0, min(100.0, w)):.1f}%"


def human_size(size: int) -> str:
    if size >= 1_000_000:
        return f"{size / 1_048_576:.2f} MiB"
    if size >= 102_400:
        kib = f"{size / 1024:.1f}"
        return kib[:-2] + " KiB" if kib.endswith(".0") else kib + " KiB"
    return f"{size / 1024:.1f} KiB"


def fmt(n: int) -> str:
    return f"{n:,}"


def lines_html(st: dict) -> str:
    label = st.get("count_label") or ""
    if st.get("tests_value") is not None:
        label = label.format(tests=st["tests_value"])
    return fmt(st["lines_value"]) + (f" <small>{label}</small>" if label else "")


def lines_readme(st: dict) -> str:
    if st.get("tests_value") is not None:
        return f"{fmt(st['lines_value'])} + {fmt(st['tests_value'])}"
    return fmt(st["lines_value"])


def size_small(st: dict) -> str:
    if st.get("size_note"):
        return f"B · {st['size_note']}"
    return f"B · {human_size(st['size_value'])}"


def new_readme_table(data) -> str:
    out = ["| # | Era | Language | Lines | Size | Station |",
           "|---|-----|----------|------:|-----:|---------|"]
    for st in sorted(data, key=lambda x: x["n"]):
        out.append(f"| {st['n']} | {st['era']} | {st['lang']} | {lines_readme(st)} | "
                   f"{fmt(st['size_value'])} B | {st['link']} |")
    return "\n".join(out)


def update_readme(text: str, data) -> str:
    pat = re.compile(r"\| # \| Era \| Language \| Lines \| Size \| Station \|\n"
                     r"\|[-| :]+\|\n(?:\|.*\|\n)+")
    m = pat.search(text)
    if not m:
        raise SystemExit("README station table not found")
    return text[:m.start()] + new_readme_table(data) + "\n" + text[m.end():]


def update_docs(text: str, data) -> str:
    for st in data:
        m = re.search(r'<article class="station[^"]*"[^>]*data-name="' + re.escape(st.get("doc_name", st["key"])) + r'[^"]*"', text)
        if not m:
            raise SystemExit(f"docs station block not found: {st['key']}")
        end = text.index("</article>", m.start())
        block = text[m.start():end]
        block, n = re.subn(r'(<div class="k">Lines of code</div><div class="v">).*?(</div></div>)',
                           lambda mm: mm.group(1) + lines_html(st) + mm.group(2), block, count=1)
        if n != 1:
            raise SystemExit(f"lines stat not found for {st['key']}")
        block, n = re.subn(r'(<div class="k">' + re.escape(st["stat"]) + r'</div><div class="v">)[\d,]+ <small>.*?</small>(</div></div>)',
                           lambda mm: mm.group(1) + fmt(st["size_value"]) + " <small>" + size_small(st) + "</small>" + mm.group(2),
                           block, count=1)
        if n != 1:
            raise SystemExit(f"size stat not found for {st['key']}")
        block, n = re.subn(r'(<div class="sizebar"><div class="track"><div class="fill" style="--w:)[0-9.]+%',
                           lambda mm: mm.group(1) + width_pct(st["size_value"]), block, count=1)
        if n != 1:
            raise SystemExit(f"sizebar not found for {st['key']}")
        text = text[:m.start()] + block + text[end:]

    rows = []
    for st in sorted(data, key=lambda x: x["size_value"]):
        key = st["key"]
        me = " me" if key == "python" else ""
        rows.append(f'    <div class="cmp-row{me}"><span class="name">{CHART_NAME[key]} <span class="yr">{CHART_YEAR[key]}</span></span>\n'
                    f'      <div class="cmp-bar"><div class="fill" style="--w:{width_pct(st["size_value"])}"></div></div>'
                    f'<span class="bytes">{fmt(st["size_value"])} B</span></div>')
    start_marker = '    <div class="cmp-row'
    a = text.index(start_marker)
    axis_m = re.search(r'    <div class="cmp-axis"[^>]*>', text[a:])
    if not axis_m:
        raise SystemExit("docs comparison axis not found")
    b = a + axis_m.start()
    text = text[:a] + "\n".join(rows) + "\n\n" + text[b:]

    # Sync embedded JSON metrics block when present (used by interactive lenses & diff UI).
    stats_pat = re.compile(
        r'(<script id="station-stats" type="application/json">\n?)(.*?)(\n?</script>)',
        re.S,
    )
    if stats_pat.search(text):
        payload = {
            st["key"]: {
                "n": st["n"],
                "name": CHART_NAME[st["key"]],
                "era": st["era"],
                "lang": st["lang"],
                "lines": st["lines_value"],
                "tests": st["tests_value"],
                "size": st["size_value"],
                "stat": st["stat"],
                "sizeNote": st.get("size_note") or "",
                "sizeHuman": human_size(st["size_value"]),
                "bytesPerLine": round(st["size_value"] / max(1, st["lines_value"]), 1),
                "widthPct": float(width_pct(st["size_value"]).rstrip("%")),
            }
            for st in sorted(data, key=lambda x: x["n"])
        }
        encoded = json.dumps(payload, ensure_ascii=False, indent=2)
        text = stats_pat.sub(lambda mm: mm.group(1) + encoded + mm.group(3), text, count=1)

    return text


def main() -> int:
    data = [station_numbers(st) for st in STATIONS]
    readme_old = README.read_text(encoding="utf-8")
    docs_old = DOCS.read_text(encoding="utf-8")
    readme_new = update_readme(readme_old, data)
    docs_new = update_docs(docs_old, data)
    if "--check" in sys.argv:
        stale = []
        if readme_new != readme_old:
            stale.append("README.md")
        if docs_new != docs_old:
            stale.append("docs/index.html")
        if stale:
            print("Stats are stale in: " + ", ".join(stale) + "\nRun: python3 tools/update_stats.py")
            return 1
        print("Stats are up to date.")
        return 0
    README.write_text(readme_new, encoding="utf-8", newline="\n")
    DOCS.write_text(docs_new, encoding="utf-8", newline="\n")
    for st in data:
        print(f"{st['key']:7} {lines_readme(st):>10} lines  {fmt(st['size_value']):>11} B  {width_pct(st['size_value'])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
