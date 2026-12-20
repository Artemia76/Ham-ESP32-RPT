#!/usr/bin/env python3
# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check that every source file has its copyright and license header: scripts/check_license.py"""
import subprocess
import sys
from pathlib import Path

EXTENSIONS = {".c", ".cpp", ".h", ".hpp", ".ino", ".py", ".sh", ".js", ".mjs", ".css", ".html",
              ".yaml", ".yml", ".ini", ".in"}
NAMES = {"Dockerfile", ".env.example", ".clangd"}
THIRD_PARTY = {"data/web/w3.css"}  # See THIRD_PARTY.md
HEAD = 1500  # The header must be at the beginning

root = Path(__file__).resolve().parent.parent
files = subprocess.check_output(["git", "ls-files", "-z"], cwd=root, text=True).split("\0")
checked = 0
missing = []
for name in filter(None, files):
    path = root / name
    if name in THIRD_PARTY or not path.is_file() or not (path.suffix in EXTENSIONS or path.name in NAMES):
        continue
    checked += 1
    head = path.read_text(encoding="utf-8")[:HEAD]
    if "Copyright (c) 20" not in head or "SPDX-License-Identifier: GPL-3.0-or-later" not in head:
        missing.append(name)

for name in missing:
    print("Missing header:", name)
print(f"{checked} files checked, {len(missing)} without header")
sys.exit(1 if missing else 0)
