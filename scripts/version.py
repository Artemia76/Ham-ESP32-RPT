# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
"""Define FW_VERSION from git for the project sources (PlatformIO post script)."""
import os
import subprocess

Import("env", "projenv")

version = os.environ.get("FW_VERSION")
if not version:
    try:
        version = subprocess.check_output(
            ["git", "describe", "--always", "--dirty", "--tags", "--exclude", "backup/*"],
            cwd=env["PROJECT_DIR"], text=True, stderr=subprocess.DEVNULL).strip()
    except (OSError, subprocess.CalledProcessError):
        version = "unknown"

projenv.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(version))])
