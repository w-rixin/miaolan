#!/usr/bin/env bash
# =============================================================================
# 秒览 · 麒麟 aarch64 产物 ABI 硬闸（单 ELF，沿用 miaosou 的教训）
# =============================================================================
# 在 focal / 麒麟 V10（glibc 2.31）环境的 aarch64 机器或容器内运行：
#   bash scripts/check-kylin-abi.sh build/miaolan
#
# 三项硬闸（任一不过 exit 1）：
#   a) DT_NEEDED 不得出现 libssl.so.3 / libcrypto.so.3（麒麟 V10 只有 1.1.1）
#   b) 引用的最高 GLIBC 符号版本 <= GLIBC_2.31
#   c) ldd 不得有 "not found"
# 退出码 0 不代表产物能在麒麟上跑，必须通过本闸门。
# =============================================================================
set -uo pipefail

BIN="${1:-}"
if [[ -z "$BIN" || ! -f "$BIN" ]]; then
    echo "::error::[abi] 未找到可执行文件: ${BIN:-<空>}"
    exit 1
fi

echo "===== DT_NEEDED ====="
objdump -p "$BIN" | awk '$1=="NEEDED"{print "  "$2}'

if objdump -p "$BIN" | grep -qE 'NEEDED.*lib(ssl|crypto)\.so\.3'; then
    echo "::error::[abi] 链接了 OpenSSL 3.x；麒麟 V10 只有 1.1.1，启动会失败"
    exit 1
fi

MAXG="$(objdump -T "$BIN" 2>/dev/null | grep -o 'GLIBC_2\.[0-9]\+' | sort -V | tail -1)"
MAXG="${MAXG:-GLIBC_2.17}"
echo "===== 最高 GLIBC 符号版本: ${MAXG} ====="
if [[ "$(printf 'GLIBC_2.31\n%s\n' "$MAXG" | sort -V | tail -1)" != "GLIBC_2.31" ]]; then
    echo "::error::[abi] 二进制要求 ${MAXG}，超出麒麟 V10 的 GLIBC_2.31——编译基线不对"
    exit 1
fi

MISSING="$(ldd "$BIN" | grep 'not found' || true)"
if [[ -n "$MISSING" ]]; then
    echo "$MISSING"
    echo "::error::[abi] 存在无法解析的运行时库（见上），目标机同样会失败"
    exit 1
fi

echo "ABI 基线通过：glibc<=2.31、无 OpenSSL 3.x、ldd 全解析"
