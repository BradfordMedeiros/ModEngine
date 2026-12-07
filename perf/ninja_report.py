#!/usr/bin/env python3
"""Generate an HTML flame graph from a Ninja .ninja_log file."""

import html
import json
import sys
from pathlib import Path


WIDTH = 1600
ROW_HEIGHT = 24
TOP = 42
LEFT = 4


def read_log(path):
    entries = {}
    for line in path.read_text(errors="replace").splitlines():
        if not line or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) < 5:
            continue
        try:
            start = int(fields[0])
            end = int(fields[1])
        except ValueError:
            continue
        output = fields[3]
        if end >= start and output:
            entries[output] = {
                "output": output,
                "durationMs": end - start,
            }
    return sorted(entries.values(), key=lambda entry: entry["durationMs"], reverse=True)


def make_tree(entries):
    root = {"name": "build", "value": 0, "children": {}}
    for entry in entries:
        node = root
        node["value"] += entry["durationMs"]
        parts = [part for part in entry["output"].replace("\\", "/").split("/") if part]
        for part in parts:
            node = node["children"].setdefault(
                part, {"name": part, "value": 0, "children": {}}
            )
            node["value"] += entry["durationMs"]
    return root


def write_rows(node, parent_id, depth, next_id, path):
    rows = []
    for child in sorted(
        node["children"].values(),
        key=lambda child: (-child["value"], child["name"]),
    ):
        row_id = next_id[0]
        next_id[0] += 1
        child_path = f"{path}/{child['name']}" if path else child["name"]
        is_folder = bool(child["children"])
        toggle = (
            f'<button class="toggle" onclick="toggleRow({row_id}, this)">+</button>'
            if is_folder
            else '<span class="file-marker">-</span>'
        )
        rows.append(
            f'<tr data-id="{row_id}" data-parent="{parent_id}" '
            f'data-folder="{"true" if is_folder else "false"}">'
            f'<td style="padding-left:{depth * 1.25 + 0.5}rem">{toggle}'
            f'{html.escape(child["name"])}</td>'
            f'<td class="number">{child["value"] / 1000:.3f}s</td>'
            f'<td>{html.escape(child_path)}</td></tr>'
        )
        if is_folder:
            rows.extend(write_rows(child, row_id, depth + 1, next_id, child_path))
    return rows


def write_report(entries, output):
    tree = make_tree(entries)
    total = tree["value"]
    raw_entries = json.dumps(entries, separators=(",", ":"))
    rows = write_rows(tree, 0, 0, [1], "")

    report = f"""<!doctype html>
<html>
<head>
<meta charset="utf-8">
<title>Ninja build timing report</title>
<style>
body{{font-family:system-ui,sans-serif;margin:2rem;color:#222}}
button,input{{font:inherit;padding:.35rem .5rem}}
.summary{{margin:.5rem 0 1rem;color:#555}}
table{{border-collapse:collapse;width:100%;margin-top:1rem}}
th,td{{padding:.35rem .5rem;border-bottom:1px solid #ddd;text-align:left}}
th{{background:#f3f3f3}}.number{{text-align:right;white-space:nowrap}}
button.toggle{{width:1.5rem;margin-right:.35rem}}
.file-marker{{display:inline-block;width:1.85rem;text-align:center;color:#999}}
tr[data-folder=true]{{font-weight:600}}
tr[data-id]:hover{{background:#e8f0f8}}
</style>
</head>
<body>
<h1>Ninja build timing report</h1>
<p class="summary"><strong>{len(entries)}</strong> completed commands,
<strong>{total / 1000:.3f}s</strong> summed command time.
Folders show aggregate time; expand them to inspect their children.</p>
<p><input id="search" type="search" placeholder="Search output path">
<button onclick="clearSearch()">Clear search</button>
<button onclick="downloadRaw()">Download raw JSON</button></p>
<table><tr><th>Output</th><th class="number">Time</th><th>Total path</th></tr>
{"".join(rows)}
</table>
<script>
const entries = {raw_entries};
const rows = [...document.querySelectorAll('tr[data-id]')];
const search = document.querySelector('#search');
const expanded = new Set();
function refreshRows() {{
  rows.forEach(row => row.style.display = 'none');
  function showChildren(parentId) {{
    rows.filter(row => row.dataset.parent === String(parentId)).forEach(row => {{
      row.style.display = 'table-row';
      if (expanded.has(Number(row.dataset.id))) showChildren(row.dataset.id);
    }});
  }}
  showChildren(0);
}}
function toggleRow(id, button) {{
  if (expanded.has(id)) {{
    expanded.delete(id);
    button.textContent = '+';
  }} else {{
    expanded.add(id);
    button.textContent = '-';
  }}
  refreshRows();
}}
function updateSearch() {{
  const query = search.value.toLowerCase();
  rows.forEach(row => {{
    const match = !query || row.textContent.toLowerCase().includes(query);
    row.style.background = match ? '' : '#f8dddd';
  }});
}}
function clearSearch() {{
  search.value = '';
  updateSearch();
}}
function downloadRaw() {{
  const blob = new Blob([JSON.stringify(entries, null, 2)], {{type: 'application/json'}});
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = 'ninja-build-timings.json';
  link.click();
  URL.revokeObjectURL(url);
}}
search.addEventListener('input', updateSearch);
refreshRows();
</script>
</body>
</html>
"""
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(report)


def main():
    if len(sys.argv) != 3:
        raise SystemExit(f"usage: {sys.argv[0]} NINJA_LOG OUTPUT_HTML")
    entries = read_log(Path(sys.argv[1]))
    if not entries:
        raise SystemExit("no completed Ninja commands found")
    write_report(entries, Path(sys.argv[2]))


if __name__ == "__main__":
    main()
