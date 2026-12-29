"""Check local links in the player docs, release notes and prototype pages."""
from pathlib import Path
import re
from urllib.parse import unquote, urlsplit
from html.parser import HTMLParser

class LocalLinks(HTMLParser):
    def handle_starttag(self, tag, attrs):
        for key, value in attrs:
            if key in ('href','src') and value:
                links.append(value)

root = Path(__file__).resolve().parents[1]
files = set()
for pattern in ['*.md','docs/*.md','prototype/*.html','prototype/*.md']:
    files.update(root.glob(pattern))
count = 0
missing = []
for file in sorted(files):
    links = []
    text = file.read_text()
    if file.suffix == '.md':
        links.extend(re.findall(r'\]\(([^ )\n]+)',text))
    else:
        LocalLinks().feed(text)
    for link in links:
        if urlsplit(link).scheme or link.startswith(('#','//')):
            continue
        target = file.parent / unquote(urlsplit(link).path)
        count += 1
        if not target.exists():
            missing.append((str(file.relative_to(root)),link))
for item in missing:
    print(*item)
print(f'{len(files)} files, {count} local references, {len(missing)} missing')
raise SystemExit(bool(missing))
