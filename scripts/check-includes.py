#!/usr/bin/env python3
"""分层依赖检查（CI 闸门）。

规则（只允许向下依赖）：
  ui        可 include: ui, commands, domain, infra；禁止 QFile/QDir/QProcess 等直接 IO
  commands  可 include: commands, services, platform, domain, infra
  services  可 include: services, platform, domain, infra
  platform  可 include: platform, domain, infra
  domain    可 include: domain
  infra     可 include: infra, domain
  app       可 include: 全部（唯一组合根）
  main      只可 include app
用法：python3 scripts/check-includes.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
LAYERS = ("app", "commands", "domain", "infra", "platform", "services", "ui")
ALLOWED = {
    "main": {"app"},
    "app": set(LAYERS),
    "ui": {"ui", "commands", "domain", "infra"},
    "commands": {"commands", "services", "platform", "domain", "infra"},
    "services": {"services", "platform", "domain", "infra"},
    "platform": {"platform", "domain", "infra"},
    "domain": {"domain"},
    "infra": {"infra", "domain"},
}
FORBIDDEN_UI_HEADERS = {"QFile", "QDir", "QFileInfo", "QProcess", "QSaveFile", "QTemporaryFile"}
INCLUDE_LOCAL_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)
INCLUDE_SYSTEM_RE = re.compile(r"^\s*#\s*include\s*<([^>]+)>", re.MULTILINE)
SUFFIXES = (".h", ".hpp", ".cpp", ".cc")


def layer_of(rel):
    if rel.name == "main.cpp":
        return "main"
    first = rel.parts[0]
    return first if first in LAYERS else ""


def check_file(path, violations):
    rel = path.relative_to(SRC)
    layer = layer_of(rel)
    if not layer:
        return
    text = path.read_text(encoding="utf-8")
    allowed = ALLOWED[layer]

    for inc in INCLUDE_LOCAL_RE.findall(text):
        top = inc.split("/")[0]
        if top not in LAYERS:
            continue  # 生成头 / 同目录引用，不受分层约束
        if top not in allowed:
            violations.append('src/{}: [{}] 不得 include "{}"'.format(rel.as_posix(), layer, inc))

    if layer == "ui":
        for hdr in INCLUDE_SYSTEM_RE.findall(text):
            hdr = hdr.strip()
            if hdr in FORBIDDEN_UI_HEADERS:
                violations.append(
                    "src/{}: [ui] 禁止直接 IO 头文件 <{}>（改由服务层/命令承担）".format(
                        rel.as_posix(), hdr
                    )
                )


def main():
    if not SRC.is_dir():
        print("未找到源码目录: {}".format(SRC))
        return 1
    violations = []
    checked = 0
    for path in sorted(SRC.rglob("*")):
        if path.is_file() and path.suffix in SUFFIXES:
            check_file(path, violations)
            checked += 1
    if violations:
        print("分层依赖违规 {} 处：".format(len(violations)))
        for item in violations:
            print("  - " + item)
        return 1
    print("分层依赖检查通过：{} 个文件".format(checked))
    return 0


if __name__ == "__main__":
    sys.exit(main())
