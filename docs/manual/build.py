"""Builds docs/Redwing-Manual.pdf from redwing.md: python3 docs/manual/build.py (needs python3-markdown and google-chrome).
redwing.md starts with a header block: title / subtitle / version / accent / cover.
Admonitions:  !!! tip "Title"  (note, tip, warning). Images:  ![caption](img/file.png)  become figures."""
import html, re, subprocess, sys
from pathlib import Path
import markdown

root = Path(__file__).resolve().parent
lang = sys.argv[1] if len(sys.argv) > 1 else ""   # "ru" builds redwing.ru.md -> Redwing-Manual.ru.pdf
suf = f".{lang}" if lang else ""
text = (root / f"redwing{suf}.md").read_text(encoding="utf-8")
head = re.match(r"---\n(.*?)\n---\n", text, re.S)
meta = dict((k.strip(), v.strip()) for k, _, v in (line.partition(":") for line in head.group(1).splitlines()))

md = markdown.Markdown(extensions=["tables", "fenced_code", "toc", "attr_list", "admonition", "sane_lists"],
                       extension_configs={"toc": {"toc_depth": "1-2"}})
content = md.convert(text[head.end():])
content = re.sub(r'<p><img alt="([^"]*)" src="([^"]*)" ?/?></p>',
                 lambda m: f'<figure><img src="{m.group(2)}"><figcaption>{m.group(1)}</figcaption></figure>', content)
toc = []
for t in md.toc_tokens:
    toc.append(f'<li class="chap"><a href="#{t["id"]}">{t["name"]}</a></li>')
    toc += [f'<li class="sub"><a href="#{c["id"]}">{c["name"]}</a></li>' for c in t["children"]]

title = html.escape(meta["title"])
page = f"""<!doctype html><html lang="{lang or "en"}"><head><meta charset="utf-8"><title>{title}</title>
<style>{(root / "style.css").read_text(encoding="utf-8")}</style><style>:root {{ --accent: {meta["accent"]}; }}</style></head><body>
<div class="running">{title} {meta.get("manual", "manual")}</div>
<section class="cover"><div class="band"></div><div class="band2"></div>
<div class="inner"><div class="kind">{meta.get("kind", "User manual")}</div><img class="logo" src="img/logo.png" alt="{title}"><div class="sub">{html.escape(meta["subtitle"])}</div></div>
<img class="shot" src="{meta["cover"]}"><div class="ver">{meta.get("version_label", "Version")} {meta["version"]}</div></section>
<section class="toc"><h2>{meta.get("contents", "Contents")}</h2><ol>{"".join(toc)}</ol></section>
{content}
</body></html>"""
src = root / f"redwing{suf}.html"   # next to img/ so the pictures resolve
src.write_text(page, encoding="utf-8")
pdf = root.parent / f"Redwing-Manual{suf}.pdf"
try:
    subprocess.run(["google-chrome", "--headless", "--disable-gpu", "--no-pdf-header-footer", f"--print-to-pdf={pdf}", src.as_uri()],
                   check=True, timeout=180)
finally:
    src.unlink()
print(pdf, pdf.stat().st_size // 1024, "KB")
