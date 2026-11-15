#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Publish a Music Box .bin/.wav pair without replacing existing memories."""
import datetime
import os
import pathlib
import secrets
import subprocess
import sys


def archive(source, directory):
    source = pathlib.Path(source)
    directory = pathlib.Path(directory)
    converter = pathlib.Path(__file__).with_name("bin-to-wave-converter.py")
    wav = source.with_suffix(".wav")
    subprocess.run([sys.executable, str(converter), str(source), str(wav)], check=True)
    for path in (source, wav):
        with path.open("rb") as file:
            os.fsync(file.fileno())
    words = ("cedar", "robin", "moon", "river", "moss", "sun", "fern", "star",
             "otter", "cloud", "maple", "pebble", "coral", "lark", "willow", "bloom")
    for _ in range(20):
        stem = datetime.datetime.now().strftime("%y%m%d-%H%M%S")
        stem += "-" + secrets.choice(words) + "-" + secrets.token_hex(4)
        binary_target = directory / (stem + ".bin")
        wav_target = directory / (stem + ".wav")
        try:
            os.link(source, binary_target)  # exclusive, same filesystem staging
        except FileExistsError:
            continue
        try:
            os.link(wav, wav_target)
        except FileExistsError:
            binary_target.unlink()
            continue
        except BaseException:
            binary_target.unlink()
            raise
        fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
        print(f"Archived {binary_target} and {wav_target}", flush=True)
        return
    raise RuntimeError("Could not allocate a unique archive name")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(f"Usage: {sys.argv[0]} INPUT.bin ARCHIVE_DIRECTORY")
    archive(sys.argv[1], sys.argv[2])
