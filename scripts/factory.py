# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
"""Target "factory": one image with everything for a new device (PlatformIO post script)."""
import os
import struct

from SCons.Script import COMMAND_LINE_TARGETS, AlwaysBuild

Import("env")


def filesystem_offset(partitions):
    """Offset of the "spiffs" data partition, also used for LittleFS."""
    with open(partitions, "rb") as file:
        table = file.read()
    for start in range(0, len(table), 32):
        magic, kind, subtype, offset = struct.unpack_from("<HBBI", table, start)
        if magic != 0x50AA:
            break
        if kind == 1 and subtype == 0x82:
            return offset
    raise ValueError("No file system in the partition table")


def merge(source, target, env):
    build = env.subst("$BUILD_DIR")
    # Made by the platform: bootloader, partition table and firmware, from address 0
    with open(os.path.join(build, env.subst("${PROGNAME}.factory.bin")), "rb") as file:
        image = file.read()
    with open(os.path.join(build, "littlefs.bin"), "rb") as file:
        files = file.read()
    offset = filesystem_offset(os.path.join(build, "partitions.bin"))
    if len(image) > offset:
        raise ValueError("Firmware over the file system")
    output = os.path.join(build, "ham-esp32-rpt-factory.bin")
    with open(output, "wb") as file:
        file.write(image.ljust(offset, b"\xff") + files)
    print("Factory image: " + output)


dependencies = ["$BUILD_DIR/${PROGNAME}.bin"]
if "factory" in COMMAND_LINE_TARGETS:
    # The platform only declares it for its own file system targets
    files_image = env.DataToBin("$BUILD_DIR/littlefs", "$PROJECT_DATA_DIR")
    env.NoCache(files_image)
    AlwaysBuild(files_image)
    dependencies.append(files_image)

env.AddCustomTarget(
    name="factory",
    dependencies=dependencies,
    actions=merge,
    title="Build Factory Image",
    description="Firmware and web files in one image, for a new device",
)
