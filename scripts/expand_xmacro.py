#!/usr/bin/env python3
"""Print a C++ source file with its macros expanded, keeping only that file's own lines.

The file is run through the real preprocessor, so tables defined in included
headers expand too; the expansions of the included headers themselves are
dropped. Include paths and definitions come from the compile_commands.json in
the build directory (`-p`, default `build`): the file's own entry, or for a
header the first entry. Flags after `--` are added. The result is formatted
with clang-format when it is on PATH.

    scripts/expand_xmacro.py bindings/python/src/zpp_pickle.cpp --lines 300:340 -p ../symusic-build
"""

import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

LINE_MARKER = re.compile(r'^# (\d+) "(.*)"')


def build_flags(path, build_dir):
    """Return the -I, -isystem, -D and -std flags the build uses for `path`."""
    database = Path(build_dir) / "compile_commands.json"
    if not database.exists():
        return []
    entries = json.loads(database.read_text())
    if not entries:
        return []
    target = Path(path).resolve()
    entry = next(
        (e for e in entries if (Path(e["directory"]) / e["file"]).resolve() == target),
        entries[0],
    )
    directory = Path(entry["directory"])
    args = entry.get("arguments") or shlex.split(entry["command"])
    flags, i = [], 0
    while i < len(args):
        arg = args[i]
        if arg in ("-I", "-isystem", "-D", "-include"):
            value = args[i + 1]
            if arg in ("-I", "-isystem"):
                value = str(directory / value)
            flags += [arg, value]
            i += 2
            continue
        if arg.startswith("-I"):
            flags.append(f"-I{directory / arg[2:]}")
        elif arg.startswith(("-D", "-std=")):
            flags.append(arg)
        i += 1
    return flags


def preprocess(path, compiler, flags):
    cmd = [compiler, "-std=c++20", "-E", "-x", "c++", *flags, path]
    # A later -std from the build database overrides the default.
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(result.stderr)
    return result.stdout


def own_lines(output, path):
    """Yield (source line, text) for the output lines that come from `path`."""
    target = Path(path).resolve()
    current, line = None, 0
    for text in output.splitlines():
        marker = LINE_MARKER.match(text)
        if marker:
            line = int(marker.group(1))
            source = Path(marker.group(2))
            current = source.resolve() if source.exists() else None
            continue
        if current == target:
            yield line, text
        line += 1


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("file")
    parser.add_argument("--lines", help="only source lines A:B of the file")
    parser.add_argument(
        "-p",
        dest="build_dir",
        default="build",
        help="directory holding compile_commands.json",
    )
    parser.add_argument("--compiler", default=os.environ.get("CXX", "c++"))
    parser.add_argument("flags", nargs="*", help="extra preprocessor flags, after --")
    args = parser.parse_args()

    first, last = 1, sys.maxsize
    if args.lines:
        first, last = (int(n) for n in args.lines.split(":"))
    flags = ["-Iinclude", *build_flags(args.file, args.build_dir), *args.flags]

    lines = own_lines(preprocess(args.file, args.compiler, flags), args.file)
    text = "\n".join(t for n, t in lines if first <= n <= last and t.strip()) + "\n"

    clang_format = shutil.which("clang-format")
    if clang_format:
        text = subprocess.run(
            [clang_format, f"--assume-filename={args.file}"],
            input=text,
            capture_output=True,
            text=True,
        ).stdout
    sys.stdout.write(text)


if __name__ == "__main__":
    main()
