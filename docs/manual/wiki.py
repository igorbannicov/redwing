"""Manual -> GitHub wiki: python3 docs/manual/wiki.py [--no-push]
Splits redwing.md into one wiki page per chapter (# heading), writes Home, _Sidebar, _Footer, copies the screenshots,
commits and pushes to the wiki (cloned in ~/Projects/wikis/redwing). The wiki is generated: edit redwing.md, never the wiki."""
import re, shutil, subprocess, sys
from pathlib import Path

root = Path(__file__).resolve().parent
repo = Path.home() / "Projects" / "wikis" / "redwing"
ALERT = {"note": "NOTE", "tip": "TIP", "warning": "WARNING"}


def slug(title):
    return re.sub(r"-+", "-", re.sub(r"[^\w]+", "-", title)).strip("-")


def admonitions(body):
    out, lines, i = [], body.split("\n"), 0
    while i < len(lines):
        m = re.match(r'!!! (\w+) "([^"]*)"', lines[i])
        if not m:
            out.append(lines[i]); i += 1; continue
        out += [f"> [!{ALERT.get(m.group(1), 'NOTE')}]", f"> **{m.group(2)}**", ">"]
        i += 1
        while i < len(lines) and (lines[i].startswith("    ") or not lines[i].strip()):
            if not lines[i].strip() and (i + 1 >= len(lines) or not lines[i + 1].startswith("    ")):
                break
            out.append("> " + lines[i][4:] if lines[i].strip() else ">")
            i += 1
    return "\n".join(out)


def build():
    text = (root / "redwing.md").read_text(encoding="utf-8")
    meta, body = {}, text
    m = re.match(r"---\n(.*?)\n---\n", text, re.S)
    if m:
        body = text[m.end():]
        for line in m.group(1).splitlines():
            k, _, v = line.partition(":")
            meta[k.strip()] = v.strip()
    product = meta["title"]
    body = admonitions(body)
    body = re.sub(r"\]\(img/([^)]+)\)", r"](images/\1)", body)

    chapters = []  # (title, markdown)
    for part in re.split(r"(?m)^# ", body)[1:]:
        title, _, rest = part.partition("\n")
        chapters.append((title.strip(), rest.strip() + "\n"))
    first_title, first = chapters[0]
    rest = chapters[1:]

    for f in repo.glob("*.md"):
        f.unlink()
    shutil.rmtree(repo / "images", ignore_errors=True)
    (repo / "images").mkdir()
    for f in (root / "img").iterdir():
        shutil.copy(f, repo / "images" / f.name)

    pages = [(t, slug(t)) for t, _ in rest]
    toc = "\n".join(f"- [{t}]({s})" for t, s in pages)
    home = (f"# {product}\n\n*{meta.get('subtitle', '')}*\n\nVersion {meta.get('version', '')}\n\n"
            f"## {first_title}\n\n{first}\n## Chapters\n\n{toc}\n")
    (repo / "Home.md").write_text(home, encoding="utf-8")

    for i, (t, c) in enumerate(rest):
        prev = ("Home", "Home") if i == 0 else pages[i - 1]
        nxt = pages[i + 1] if i + 1 < len(pages) else None
        nav = f"[← {prev[0] if i else 'Start'}]({prev[1]})" + (f" · [{nxt[0]} →]({nxt[1]})" if nxt else "")
        (repo / f"{pages[i][1]}.md").write_text(f"# {t}\n\n{c}\n---\n{nav}\n", encoding="utf-8")

    side = [f"**[{product}](Home)**", ""]
    for (t, s), (_, c) in zip(pages, rest):
        side.append(f"- [{t}]({s})")
    (repo / "_Sidebar.md").write_text("\n".join(side) + "\n", encoding="utf-8")
    (repo / "_Footer.md").write_text(
        f"{product} {meta.get('version', '')} · generated from docs/manual/redwing.md; "
        f"do not edit here.\n", encoding="utf-8")
    return meta.get("version", "")


def git(*a):
    return subprocess.run(["git", "-C", str(repo), *a], capture_output=True, text=True)


if __name__ == "__main__":
    if not repo.exists():
        subprocess.run(["git", "clone", "-q", "git@github.com:igorbannicov/redwing.wiki.git", str(repo)], check=True)
    else:
        git("pull", "-q", "--rebase")
    ver = build()
    git("add", "-A")
    if not git("status", "--porcelain").stdout.strip():
        sys.exit(print("unchanged"))
    git("commit", "-qm", f"Update manual to {ver}")
    if "--no-push" in sys.argv:
        print("committed (not pushed)")
    else:
        r = git("push", "-q")
        print("pushed" if r.returncode == 0 else r.stderr)
