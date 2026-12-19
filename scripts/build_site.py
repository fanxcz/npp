#!/usr/bin/env python3
"""Build a dependency-free static site from README.md and docs/.

No frameworks, no third-party packages and no build step beyond Python's
standard library. The generated pages use relative-to-base links so the same
output works locally, from a subdirectory and on GitHub Pages project sites.
"""

import html
import json
import os
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "site"
BASE = os.environ.get("NPP_SITE_BASE", "").rstrip("/")
GITHUB = "https://github.com/fanxcz/npp/blob/main/"
SITE_TITLE = "N++"

LINK_MAP = {}
PATH_MAP = {}
CURRENT_SRC = None
PAGES = []

GROUPS = [
    ("Handbook", ("handbook-",)),
    ("Getting started", ("getting-started-",)),
    ("Language", ("language-", "language-spec", "manual", "cheatsheet", "semantics", "style-guide-npp")),
    ("Standard library", ("std-",)),
    ("Runtime", ("runtime-",)),
    ("Tooling", ("tooling-",)),
    ("Guides and examples", ("guides-", "examples-", "templates-", "applications")),
    ("Packages", ("packages-",)),
    ("Architecture", ("architecture",)),
    ("Development", ("development-", "build-", "contributing", "security", "reproducible-builds", "versioning", "README")),
    ("Modes and internals", ("mode-matrix", "interpreter-design", "jit-design", "assembler-design", "type-specialization", "backend-support-matrix")),
    ("Embedding", ("embedding",)),
    ("Releases", ("releases-", "CHANGELOG")),
    ("Reference", ("error-codes", "troubleshooting", "benchmarks")),
]

STYLE = """
:root {
  color-scheme: light dark;
  --bg:#ffffff; --panel:#f7f8fa; --panel-2:#eef1f5; --fg:#16202b; --mut:#5c6875;
  --line:#dde3ea; --accent:#1667c4; --accent-2:#0f4f97; --code:#f2f5f9;
  --green:#187a43; --shadow:0 8px 28px rgba(20,40,70,.08);
}
@media (prefers-color-scheme: dark) {
  :root { --bg:#0f141b; --panel:#161d27; --panel-2:#1d2632; --fg:#e6edf5; --mut:#9aa8b8;
    --line:#2b3745; --accent:#77b6ff; --accent-2:#a5d0ff; --code:#1a222d;
    --green:#69d69a; --shadow:0 8px 28px rgba(0,0,0,.25); }
}
html[data-theme="dark"] { --bg:#0f141b; --panel:#161d27; --panel-2:#1d2632; --fg:#e6edf5;
  --mut:#9aa8b8; --line:#2b3745; --accent:#77b6ff; --accent-2:#a5d0ff; --code:#1a222d;
  --green:#69d69a; --shadow:0 8px 28px rgba(0,0,0,.25); }
html[data-theme="light"] { --bg:#fff; --panel:#f7f8fa; --panel-2:#eef1f5; --fg:#16202b;
  --mut:#5c6875; --line:#dde3ea; --accent:#1667c4; --accent-2:#0f4f97; --code:#f2f5f9;
  --green:#187a43; --shadow:0 8px 28px rgba(20,40,70,.08); }
* { box-sizing:border-box }
html { scroll-behavior:smooth; scroll-padding-top:5rem }
body { margin:0; background:var(--bg); color:var(--fg); font:16px/1.65 system-ui,-apple-system,"Segoe UI",sans-serif }
a { color:var(--accent); text-decoration:none }
a:hover { color:var(--accent-2); text-decoration:underline }
.topbar { position:sticky; top:0; z-index:20; display:flex; align-items:center; gap:1rem;
  height:3.75rem; padding:0 1.25rem; background:var(--bg); border-bottom:1px solid var(--line) }
.brand { font-weight:800; font-size:1.25rem; letter-spacing:-.02em; color:var(--fg) }
.brand:hover { text-decoration:none }
.topbar .spacer { flex:1 }
.searchbox { position:relative; width:min(26rem,42vw) }
.searchbox input { width:100%; padding:.5rem .8rem; border:1px solid var(--line); border-radius:.6rem;
  background:var(--panel); color:var(--fg); font:inherit; font-size:.9rem }
.searchbox input:focus { outline:2px solid var(--accent); outline-offset:1px }
.search-results { position:absolute; top:calc(100% + .35rem); left:0; right:0; max-height:24rem;
  overflow:auto; background:var(--bg); border:1px solid var(--line); border-radius:.6rem;
  box-shadow:var(--shadow); display:none }
.search-results.open { display:block }
.search-results a { display:block; padding:.5rem .8rem; border-bottom:1px solid var(--line); font-size:.9rem }
.search-results a small { display:block; color:var(--mut); font-size:.78rem }
.iconbtn { border:1px solid var(--line); background:var(--panel); color:var(--fg);
  border-radius:.5rem; padding:.35rem .6rem; cursor:pointer; font:inherit; font-size:.85rem }
.iconbtn:hover { border-color:var(--accent) }
.layout { display:grid; grid-template-columns:16rem minmax(0,1fr) 14rem; gap:2rem;
  max-width:90rem; margin:0 auto; padding:1.75rem 1.25rem 4rem }
.sidebar { position:sticky; top:4.75rem; align-self:start; max-height:calc(100vh - 6rem); overflow:auto;
  font-size:.88rem; padding-right:.5rem }
.sidebar h2 { font-size:.72rem; text-transform:uppercase; letter-spacing:.09em; color:var(--mut);
  margin:1.4rem 0 .4rem }
.sidebar details { margin:.2rem 0 }
.sidebar summary { cursor:pointer; padding:.3rem .25rem; font-weight:650; color:var(--fg) }
.sidebar a { display:block; padding:.22rem .25rem .22rem .75rem; color:var(--mut); border-radius:.35rem }
.sidebar a:hover, .sidebar a.active { color:var(--accent); background:var(--panel); text-decoration:none }
article { min-width:0 }
.crumbs { color:var(--mut); font-size:.82rem; margin-bottom:1.25rem }
.crumbs a { color:var(--mut) }
article h1 { font-size:2.25rem; line-height:1.2; letter-spacing:-.025em; margin:0 0 1rem }
article h2 { margin-top:2.4rem; padding-top:.6rem; border-top:1px solid var(--line); font-size:1.5rem }
article h3 { margin-top:1.8rem; font-size:1.15rem }
article h1 a, article h2 a, article h3 a { opacity:0; font-size:.8em; margin-left:.4rem }
article h1:hover a, article h2:hover a, article h3:hover a { opacity:1 }
p, li { max-width:72ch }
ul, ol { padding-left:1.5rem }
li { margin:.25rem 0 }
pre { position:relative; background:var(--code); border:1px solid var(--line); border-radius:.55rem;
  padding:1rem; overflow-x:auto; line-height:1.5 }
pre code { background:none; padding:0; font-size:.87rem }
code { background:var(--code); padding:.1rem .32rem; border-radius:.25rem; font-size:.9em }
blockquote { margin:1.2rem 0; padding:.5rem 1rem; border-left:3px solid var(--accent);
  background:var(--panel); color:var(--mut) }
table { border-collapse:collapse; width:100%; margin:1.2rem 0; font-size:.92rem; display:block; overflow-x:auto }
th,td { border:1px solid var(--line); padding:.5rem .7rem; text-align:left; vertical-align:top }
th { background:var(--panel) }
img { max-width:100% }
hr { border:0; border-top:1px solid var(--line); margin:2rem 0 }
.toc { position:sticky; top:4.75rem; align-self:start; font-size:.85rem; max-height:calc(100vh - 6rem); overflow:auto }
.toc h2 { font-size:.72rem; text-transform:uppercase; letter-spacing:.09em; color:var(--mut) }
.toc a { display:block; color:var(--mut); padding:.2rem 0 }
.menu-toggle { display:none; align-items:center; justify-content:center; min-width:2.4rem; min-height:2.4rem; font-size:1.1rem }
.nav-backdrop { display:none }
.toc a.lvl3 { padding-left:.9rem; font-size:.8rem }
.hero { padding:2.1rem 0 2.4rem; border-bottom:1px solid var(--line); margin-bottom:2rem }
.hero-top { display:flex; align-items:center; gap:.65rem; flex-wrap:wrap }
.hero .tag { display:inline-flex; align-items:center; background:var(--panel-2); border:1px solid var(--line);
  border-radius:2rem; padding:.28rem .75rem; font-size:.78rem; color:var(--mut); letter-spacing:.02em }
.hero .status { display:inline-flex; align-items:center; gap:.45rem; color:var(--mut); font-size:.78rem;
  font-weight:650; letter-spacing:.02em }
.hero .status:before { content:""; width:.45rem; height:.45rem; border-radius:50%; background:currentColor }
.hero h1 { font-size:clamp(2.8rem,6vw,4.7rem); line-height:1; letter-spacing:-.065em; margin:1.15rem 0 .85rem }
.hero h1 span { color:var(--mut); font-weight:500 }
.hero p.lead { font-size:1.12rem; color:var(--mut); max-width:66ch; margin:.5rem 0 1.5rem }
.hero-actions { display:flex; gap:.65rem; flex-wrap:wrap; margin:1.4rem 0 1.8rem }
.hero-actions a { display:inline-flex; align-items:center; justify-content:center; min-height:2.55rem;
  padding:.55rem .95rem; border:1px solid var(--line); border-radius:.5rem; color:var(--fg);
  font-size:.88rem; font-weight:650; background:var(--panel) }
.hero-actions a.primary { color:#fff; background:#175db5; border-color:#175db5 }
.hero-actions a:hover { border-color:var(--accent); text-decoration:none }
.hero-meta { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:.8rem;
  border-top:1px solid var(--line); padding-top:1.1rem }
.hero-meta div { display:flex; flex-direction:column; gap:.12rem; min-width:0 }
.hero-meta b { font-size:.75rem; text-transform:uppercase; letter-spacing:.08em; color:var(--mut) }
.hero-meta span { font-size:.88rem; font-weight:600 }
@media (max-width:640px) {
  .hero-meta { grid-template-columns:repeat(2,minmax(0,1fr)) }
}
.home-section { margin:2.1rem 0 }
.home-section h2 { font-size:1.2rem; letter-spacing:-.02em; margin:0 0 .7rem }
.home-section p { color:var(--mut); max-width:76ch }
.status-table { width:100%; border-collapse:collapse; margin:1rem 0; font-size:.9rem }
.status-table th,.status-table td { border-bottom:1px solid var(--line); padding:.75rem .65rem; text-align:left; vertical-align:top }
.status-table th { color:var(--mut); font-size:.75rem; text-transform:uppercase; letter-spacing:.06em }
.quickstart { margin:.75rem 0; border:1px solid var(--line); border-radius:.6rem; padding:1rem; background:var(--panel-2); overflow:auto }
.home-note { border-top:1px solid var(--line); padding-top:1rem; color:var(--mut); font-size:.86rem }
@media (max-width:640px) { .status-table { display:block; overflow-x:auto } }
.cards { display:grid; grid-template-columns:repeat(auto-fit,minmax(14rem,1fr)); gap:1rem; margin:1.5rem 0 }
.card { display:block; padding:1.1rem; background:var(--panel); border:1px solid var(--line);
  border-radius:.7rem; color:var(--fg) }
.card:hover { border-color:var(--accent); text-decoration:none; transform:translateY(-2px) }
.card b { display:block; margin-bottom:.3rem }
.card span { color:var(--mut); font-size:.88rem }
.badge { display:inline-block; padding:.15rem .5rem; border-radius:.3rem; background:var(--panel-2);
  color:var(--mut); font-size:.75rem; margin-right:.3rem }
footer { border-top:1px solid var(--line); margin-top:3rem; padding:1.25rem 0; color:var(--mut); font-size:.85rem }
@media (max-width:1100px) {
  .layout { grid-template-columns:minmax(0,1fr); padding:1rem }
  .toc { display:none }
  .menu-toggle { display:inline-flex }
  .sidebar { position:fixed; left:0; top:3.75rem; bottom:0; width:min(19rem,86vw);
    background:var(--bg); border-right:1px solid var(--line); padding:1rem;
    z-index:31; overflow:auto; transform:translateX(-105%); transition:transform .18s ease }
  body.nav-open .sidebar { transform:none }
  body.nav-open .nav-backdrop { display:block; position:fixed; inset:3.75rem 0 0 0;
    background:rgba(0,0,0,.35); z-index:30 }
  .searchbox { width:auto; flex:1 }
  .cards { grid-template-columns:repeat(2,minmax(0,1fr)) }
}
@media (max-width:640px) {
  .topbar { padding:0 .6rem; gap:.4rem; height:3.5rem }
  .topbar .badge { display:none }
  .topbar .iconbtn { padding:.25rem .4rem; font-size:.78rem }
  .searchbox input { font-size:.85rem }
  .cards { grid-template-columns:minmax(0,1fr) }
  .hero h1 { font-size:2rem }
  article h1 { font-size:1.7rem }
  article h2 { font-size:1.3rem }
  pre { font-size:.8rem; padding:.75rem }
  table { font-size:.8rem; display:block; overflow-x:auto }
  .crumbs { overflow:hidden; text-overflow:ellipsis; white-space:nowrap }
  .sidebar { top:3.5rem }
  body.nav-open .nav-backdrop { inset:3.5rem 0 0 0 }
}
@media (prefers-reduced-motion:reduce) {
  .sidebar { transition:none }
  html { scroll-behavior:auto }
}
"""

SCRIPT = """
(function () {
  const root = document.documentElement;
  const saved = localStorage.getItem('npp-theme');
  if (saved) root.dataset.theme = saved;
  document.querySelectorAll('[data-theme-toggle]').forEach(function (btn) {
    btn.addEventListener('click', function () {
      const next = root.dataset.theme === 'dark' ? 'light' : 'dark';
      root.dataset.theme = next;
      localStorage.setItem('npp-theme', next);
    });
  });
  const navToggle = document.querySelector('[data-nav-toggle]');
  const navClose = document.querySelector('[data-nav-close]');
  function setNav(open) { document.body.classList.toggle('nav-open', open); }
  if (navToggle) navToggle.addEventListener('click', function () {
    setNav(!document.body.classList.contains('nav-open'));
  });
  if (navClose) navClose.addEventListener('click', function () { setNav(false); });
  document.querySelectorAll('.sidebar a').forEach(function (a) {
    a.addEventListener('click', function () { setNav(false); });
  });
  document.addEventListener('keydown', function (e) {
    if (e.key === 'Escape') setNav(false);
  });
  const input = document.getElementById('site-search');
  const box = document.getElementById('search-results');
  if (input && box && window.NPP_PAGES) {
    input.addEventListener('input', function () {
      const q = input.value.trim().toLowerCase();
      box.innerHTML = '';
      if (!q) { box.classList.remove('open'); return; }
      const hits = window.NPP_PAGES.filter(function (p) {
        return (p.title + ' ' + p.path + ' ' + p.summary).toLowerCase().indexOf(q) >= 0;
      }).slice(0, 12);
      hits.forEach(function (p) {
        const a = document.createElement('a');
        a.href = p.href;
        a.textContent = p.title;
        const s = document.createElement('small');
        s.textContent = p.path;
        a.appendChild(s);
        box.appendChild(a);
      });
      box.classList.add('open');
    });
    document.addEventListener('click', function (e) {
      if (!e.target.closest('.searchbox')) box.classList.remove('open');
    });
  }
  document.querySelectorAll('pre').forEach(function (pre) {
    const btn = document.createElement('button');
    btn.className = 'iconbtn';
    btn.textContent = 'copy';
    btn.style.cssText = 'position:absolute;top:.5rem;right:.5rem;font-size:.72rem;padding:.15rem .45rem';
    btn.addEventListener('click', function () {
      navigator.clipboard.writeText(pre.querySelector('code').textContent);
      btn.textContent = 'copied';
      setTimeout(function () { btn.textContent = 'copy'; }, 1200);
    });
    pre.appendChild(btn);
  });
})();
"""


def slug(text: str) -> str:
    text = re.sub(r"<[^>]+>", "", text)
    text = re.sub(r"[^a-z0-9А-Яа-яЁё]+", "-", text.lower())
    return text.strip("-") or "section"


def make_href(path: str) -> str:
    return f"{BASE}/{path.lstrip('/')}"


def doc_href(key: str) -> str:
    """Link to a generated docs page by its path relative to docs/."""
    dest = PATH_MAP.get(key, key)
    if dest == "README":
        return make_href("docs/README.html")
    return make_href(f"docs/{dest}.html")


def resolve_target(target: str) -> str:
    if target.startswith(("http://", "https://", "mailto:")):
        return target
    if CURRENT_SRC is None:
        return make_href(target)
    try:
        resolved = (CURRENT_SRC.parent / target).resolve()
    except (OSError, ValueError):
        return GITHUB + target.lstrip("/")

    if resolved.is_relative_to(ROOT / "docs"):
        rel = resolved.relative_to(ROOT / "docs")
        if resolved.suffix == ".md":
            key = rel.with_suffix("").as_posix()
            if key in PATH_MAP:
                return doc_href(key)
            if key == "index" and "README" in PATH_MAP:
                return doc_href("README")
        elif resolved.is_dir():
            key = (rel / "index").as_posix()
            if key in PATH_MAP:
                return doc_href(key)
            return doc_href("README")
        return make_href(f"docs/{rel.as_posix()}")

    if resolved.is_relative_to(ROOT):
        return GITHUB + resolved.relative_to(ROOT).as_posix()
    return GITHUB + target.lstrip("/")


def link(match: re.Match) -> str:
    label, target = match.group(1), match.group(2)
    fragment = ""
    if "#" in target:
        target, frag = target.split("#", 1)
        fragment = "#" + slug(frag)
    url = resolve_target(target)
    return f'<a href="{html.escape(url + fragment)}">{label}</a>'


def inline(text: str) -> str:
    text = html.escape(text)
    images = []

    def image(match: re.Match) -> str:
        alt, src = match.group(1), match.group(2)
        images.append(f'<img src="{html.escape(src)}" alt="{html.escape(alt)}">')
        return f"\x00IMG{len(images) - 1}\x00"

    text = re.sub(r"!\[([^\]]*)\]\(([^)]+)\)", image, text)
    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", link, text)
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
    for i, image_html in enumerate(images):
        text = text.replace(f"\x00IMG{i}\x00", image_html)
    return text


def markdown(text: str):
    lines = text.splitlines()
    out = []
    toc = []
    summary = []
    i = 0
    while i < len(lines):
        before = i
        line = lines[i]
        if line.startswith("```"):
            lang = line[3:].strip()
            i += 1
            code = []
            while i < len(lines) and not lines[i].startswith("```"):
                code.append(lines[i])
                i += 1
            i += 1
            cls = f' class="language-{html.escape(lang)}"' if lang else ""
            out.append(f"<pre><code{cls}>{html.escape(chr(10).join(code))}</code></pre>")
            continue
        if line.startswith("#"):
            level = len(line) - len(line.lstrip("#"))
            title = line[level:].strip()
            ident = slug(title)
            if level > 1:
                toc.append((level, ident, title))
            out.append(f'<h{level} id="{ident}">{inline(title)}<a href="#{ident}" aria-label="link">#</a></h{level}>')
            i += 1
            continue
        if not line.strip():
            i += 1
            continue
        if re.match(r"^\s*(---|\*\*\*|___)\s*$", line):
            out.append("<hr>")
            i += 1
            continue
        if line.startswith("|") and i + 1 < len(lines) and re.match(r"^\|[\s:|-]+\|$", lines[i + 1]):
            header = [c.strip() for c in line.strip("|").split("|")]
            i += 2
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append([c.strip() for c in lines[i].strip("|").split("|")])
                i += 1
            out.append("<table><thead><tr>" + "".join(f"<th>{inline(c)}</th>" for c in header) + "</tr></thead><tbody>")
            for row in rows:
                out.append("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in row) + "</tr>")
            out.append("</tbody></table>")
            continue
        if line.startswith("> "):
            quote = []
            while i < len(lines) and lines[i].startswith("> "):
                quote.append(lines[i][2:])
                i += 1
            out.append(f"<blockquote>{inline(' '.join(quote))}</blockquote>")
            continue
        if re.match(r"^\s*[-*] ", line):
            items = []
            while i < len(lines) and re.match(r"^\s*[-*] ", lines[i]):
                items.append(inline(re.sub(r"^\s*[-*] ", "", lines[i])))
                i += 1
            out.append("<ul>" + "".join(f"<li>{item}</li>" for item in items) + "</ul>")
            continue
        if re.match(r"^\s*\d+\. ", line):
            items = []
            while i < len(lines) and re.match(r"^\s*\d+\. ", lines[i]):
                items.append(inline(re.sub(r"^\s*\d+\. ", "", lines[i])))
                i += 1
            out.append("<ol>" + "".join(f"<li>{item}</li>" for item in items) + "</ol>")
            continue
        para = []
        while i < len(lines) and lines[i].strip() and not lines[i].startswith(("#", "```", "|", "> ")) \
                and not re.match(r"^\s*([-*] |\d+\. )", lines[i]) \
                and not re.match(r"^\s*(---|\*\*\*|___)\s*$", lines[i]):
            para.append(lines[i].strip())
            i += 1
        if para:
            text_para = " ".join(para)
            if not summary:
                summary.append(text_para[:180])
            out.append(f"<p>{inline(text_para)}</p>")
        if i == before:
            out.append(f"<p>{inline(line)}</p>")
            i += 1
    return "\n".join(out), toc, summary[0] if summary else ""


def group_for(dest: str) -> str:
    for name, prefixes in GROUPS:
        if dest.startswith(prefixes):
            return name
    return "Reference"


def sidebar(active: str) -> str:
    parts = ['<nav class="sidebar" aria-label="Documentation">']
    for name, _ in GROUPS:
        entries = [p for p in PAGES if p["group"] == name]
        if not entries:
            continue
        parts.append(f"<details {'open' if name in ('Handbook', 'Getting started', 'Releases') else ''}>")
        parts.append(f"<summary>{html.escape(name)}</summary>")
        for page in entries:
            cls = " class=\"active\"" if page["href"].endswith(active) else ""
            parts.append(f'<a href="{html.escape(page["href"])}"{cls}>{html.escape(page["title"])}</a>')
        parts.append("</details>")
    parts.append("</nav>")
    return "\n".join(parts)


def page(title: str, body: str, toc, summary: str, active: str, landing: bool = False) -> str:
    group = group_for(active.replace(".html", "")) if not landing else "Home"
    crumbs = f'<div class="crumbs"><a href="{make_href("index.html")}">Home</a> / {html.escape(group)} / {html.escape(title)}</div>'
    her = ""
    if landing:
        her = (
            '<section class="hero">'
            '<div class="hero-top"><span class="tag">N++ 4.0.0-dev.2 · C++20 · MIT</span>'
            '<span class="status">Development preview</span></div>'
            '<h1>N++ <span>systems language</span></h1>'
            '<p class="lead">A statically typed language with a native compiler, bytecode VM, tree interpreter, '
            'and an LLVM compilation path. The language, compiler and runtime are developed in one repository; '
            'backend support is documented feature by feature.</p>'
            '<div class="hero-actions">'
            f'<a class="primary" href="{doc_href("getting-started/quickstart")}">Get started</a>'
            f'<a href="{doc_href("architecture/compiler-pipeline")}">Compiler architecture</a>'
            '<a href="https://github.com/fanxcz/npp/releases">Releases</a>'
            '<a href="https://github.com/fanxcz/npp">Source code</a>'
            '</div>'
            '<div class="hero-meta">'
            '<div><b>Source</b><span>.npp</span></div>'
            '<div><b>Compiler</b><span>C++20</span></div>'
            '<div><b>Native targets</b><span>Windows x64 · Linux x64</span></div>'
            '<div><b>Assembler</b><span>EasyASM · experimental</span></div>'
            '</div>'
            '<div class="cards">'
            f'<a class="card" href="{doc_href("getting-started/quickstart")}"><b>Quick start</b><span>Install the compiler and build a first project.</span></a>'
            f'<a class="card" href="{doc_href("architecture/compiler-pipeline")}"><b>Compiler pipeline</b><span>Lexer, parser, semantic analysis, IR and code generation.</span></a>'
            f'<a class="card" href="{doc_href("handbook/backends")}"><b>Execution backends</b><span>Native, LLVM, VM, interpreter and optional JIT, with current limits.</span></a>'
            f'<a class="card" href="{doc_href("assembler-integration")}"><b>EasyASM integration</b><span>Experimental x86-64 backend and its validation boundary.</span></a>'
            '</div></section>'
        )
    toc_html = ""
    if toc:
        links = "".join(
            f'<a class="{"lvl3" if level == 3 else ""}" href="#{ident}">{html.escape(text)}</a>'
            for level, ident, text in toc
        )
        toc_html = f'<aside class="toc"><h2>On this page</h2>{links}</aside>'
    theme_btn = '<button class="iconbtn" data-theme-toggle type="button">theme</button>'
    github = '<a class="iconbtn" href="https://github.com/fanxcz/npp">GitHub</a>'
    return (
        '<!doctype html><html lang="en"><head><meta charset="utf-8">'
        '<meta name="viewport" content="width=device-width,initial-scale=1">'
        f'<meta name="description" content="{html.escape(summary or "N++ language documentation")}">'
        f'<title>{html.escape(title)} · N++</title><style>{STYLE}</style></head><body>'
        '<header class="topbar">'
        '<button class="iconbtn menu-toggle" type="button" data-nav-toggle aria-label="Open navigation">☰</button>'
        f'<a class="brand" href="{make_href("index.html")}">N++</a>'
        '<span class="badge">documentation</span><span class="spacer"></span>'
        '<div class="searchbox"><input id="site-search" type="search" placeholder="Search documentation…" autocomplete="off">'
        '<div class="search-results" id="search-results"></div></div>'
        f'{theme_btn}{github}</header>'
        '<div class="nav-backdrop" data-nav-close></div>'
        f'<div class="layout">{sidebar(active)}<article>{crumbs}{her}{body}'
        '<footer>N++ 4.0.0-dev.2 · development preview · '
        '<a href="https://github.com/fanxcz/npp">source</a> · '
        f'<a href="{make_href("docs/README.html")}">all docs</a>'
        '</footer></article>' + toc_html + '</div>'
        f'<script>window.NPP_PAGES={json.dumps(PAGES, ensure_ascii=False)};</script><script>{SCRIPT}</script>'
        '</body></html>'
    )


def main() -> None:
    global CURRENT_SRC
    if OUT.exists():
        shutil.rmtree(OUT)
    (OUT / "docs").mkdir(parents=True)

    pages = []
    for src in sorted((ROOT / "docs").rglob("*.md")):
        rel = src.relative_to(ROOT / "docs").with_suffix("")
        dest = "-".join(rel.parts)
        pages.append((src, dest, src.stem or dest))
        LINK_MAP.setdefault(src.stem, dest)
        PATH_MAP[rel.as_posix()] = dest
    for name in ("CHANGELOG.md", "CONTRIBUTING.md", "SECURITY.md"):
        src = ROOT / name
        if src.exists():
            pages.append((src, src.stem, src.stem))
            LINK_MAP.setdefault(src.stem, src.stem)
            PATH_MAP[src.stem] = src.stem

    for src, dest, stem in pages:
        CURRENT_SRC = src
        text = src.read_text(encoding="utf-8")
        title_match = re.search(r"^#\s+(.+)$", text, re.MULTILINE)
        title = title_match.group(1).strip() if title_match else stem
        plain = re.sub(r"\s+", " ", "\n".join(
            line for line in text.splitlines()
            if line.strip() and not line.startswith(("#", "```", "|", ">", "-")))[:400]).strip()
        PAGES.append({"title": title, "path": f"docs/{dest}.md",
                      "href": make_href(f"docs/{dest}.html"), "summary": plain[:180],
                      "group": group_for(dest)})

    for src, dest, stem in pages:
        CURRENT_SRC = src
        text = src.read_text(encoding="utf-8")
        title_match = re.search(r"^#\s+(.+)$", text, re.MULTILINE)
        title = title_match.group(1).strip() if title_match else stem
        body, toc, summary = markdown(text)
        (OUT / "docs" / f"{dest}.html").write_text(
            page(title, body, toc, summary, f"{dest}.html"), encoding="utf-8"
        )

    # Pretty aliases: keep both /docs/handbook-accounting.html (the generated
    # flat filename) and /docs/handbook/accounting.html (the source path).
    for key, dest in PATH_MAP.items():
        if "/" not in key:
            continue
        alias = OUT / "docs" / f"{key}.html"
        alias.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(OUT / "docs" / f"{dest}.html", alias)

    CURRENT_SRC = ROOT / "README.md"
    landing_body = (
        '<section class="home-section"><h2>Compiler backends</h2>'
        '<p>The backend is selected explicitly when a program needs a specific output path. '
        'The EasyASM backend is experimental and is not selected by the automatic backend resolver.</p>'
        '<table class="status-table"><thead><tr><th>Backend</th><th>Target</th><th>Scope</th></tr></thead><tbody>'
        '<tr><td><b>Native</b></td><td>Windows x64, Linux x64</td><td>Built-in machine-code emitter for its documented subset.</td></tr>'
        '<tr><td><b>LLVM</b></td><td>Toolchain-dependent</td><td>Broader language coverage through LLVM IR and the configured compiler.</td></tr>'
        '<tr><td><b>EasyASM</b></td><td>Linux x64</td><td>Experimental scalar IR, stack locals, System V calls, control flow and printing.</td></tr>'
        '</tbody></table></section>'
        '<section class="home-section"><h2>Build a first program</h2>'
        '<pre class="quickstart"><code>fn main() {\n    print("Hello from N++");\n}</code></pre>'
        '<p>Save the source as <code>main.npp</code>, then run:</p>'
        '<pre class="quickstart"><code>npp check main.npp\nnpp run main.npp</code></pre>'
        '<p>For a project scaffold, use <code>npp new HelloNpp --template cli</code>.</p></section>'
        '<section class="home-section"><h2>Engineering references</h2>'
        '<ul>'
        f'<li><a href="{doc_href("architecture/compiler-pipeline")}">Compiler pipeline and intermediate representations</a></li>'
        f'<li><a href="{doc_href("backend-support-matrix")}">Backend support matrix</a></li>'
        f'<li><a href="{doc_href("assembler-integration")}">EasyASM integration and validation boundary</a></li>'
        f'<li><a href="{doc_href("release-process")}">Release process and CI requirements</a></li>'
        '<li><a href="https://github.com/fanxcz/npp/releases">Versioned downloads and checksums</a></li>'
        '</ul></section>'
        '<p class="home-note">N++ 4.0.0-dev.2 is a development preview. Use the backend support matrix and release notes to distinguish implemented features from planned work.</p>'
    )
    (OUT / "index.html").write_text(
        page("N++", landing_body, [], "N++ language, compiler and backend documentation",
             "index.html", landing=True), encoding="utf-8"
    )
    PAGES.insert(0, {"title": "N++ home", "path": "README.md", "href": make_href("index.html"),
                     "summary": "Project overview", "group": "Home"})

    assets = ROOT / "docs" / "assets"
    if assets.is_dir():
        shutil.copytree(assets, OUT / "docs" / "assets", dirs_exist_ok=True)

    aliases = {
        "quickstart": "getting-started-quickstart",
        "semantics": "language-semantics",
        "language": "language-spec",
        "embedding": "embedding",
        "benchmarks": "benchmarks",
        "commands": "tooling-commands",
        "interpreter": "interpreter-design",
        "jit": "jit-design",
        "modes": "mode-matrix",
    }
    for alias, stem in aliases.items():
        source = OUT / "docs" / f"{stem}.html"
        if source.exists() and alias != stem:
            shutil.copyfile(source, OUT / "docs" / f"{alias}.html")
    CURRENT_SRC = ROOT / "docs" / "README.md"
    readme_index = CURRENT_SRC.read_text(encoding="utf-8")
    (OUT / "docs" / "index.html").write_text(
        page("Documentation index", markdown(readme_index)[0],
             [], "Documentation index", "README.html"), encoding="utf-8"
    )
    (OUT / "search-index.json").write_text(
        json.dumps(PAGES, ensure_ascii=False, indent=1), encoding="utf-8"
    )
    print(f"site: {OUT}, {len(pages)} doc pages")


if __name__ == "__main__":
    main()
