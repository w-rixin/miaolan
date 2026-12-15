#!/usr/bin/env python3
"""源码行数上限检查（CI 闸门）。

阈值：main.cpp <= 40；ui/MainWindow.* <= 250；ui/** <= 300；其余 <= 400。
用法：python3 scripts/check-source-limits.py
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
SUFFIXES = {".h", ".hpp", ".cpp", ".cc"}


def threshold(rel):
    if rel.name == "main.cpp":
        return 40
    if "ui" in rel.parts and rel.name in ("MainWindow.h", "MainWindow.cpp"):
        return 250
    if "ui" in rel.parts:
        return 300
    return 400


def main():
    if not SRC.is_dir():
        print("未找到源码目录: {}".format(SRC))
        return 1

    violations = []
    checked = 0
    for path in sorted(SRC.rglob("*")):
        if not path.is_file() or path.suffix not in SUFFIXES:
            continue
        rel = path.relative_to(SRC)
        lines = len(path.read_text(encoding="utf-8").splitlines())
        limit = threshold(rel)
        status = "OK" if lines <= limit else "OVER"
        print("  {:4d}/{:<4d} {:<4s} src/{}".format(lines, limit, status, rel.as_posix()))
        checked += 1
        if lines > limit:
            violations.append((rel.as_posix(), lines, limit))

    if violations:
        print("\n行数超限 {} 个文件：".format(len(violations)))
        for name, lines, limit in violations:
            print("  - src/{}: {} 行 > 上限 {}（请拆分职责，勿堆进单文件）".format(name, lines, limit))
        return 1
    print("\n行数检查通过：{} 个文件".format(checked))
    return 0


if __name__ == "__main__":
    sys.exit(main())
