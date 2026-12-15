#!/usr/bin/env bash
# 版本号递增（唯一版本源：仓库根 VERSION）
#
# 规则：主.次.修订 三位各 0-9；patch 位按本批修复/功能条数累加，满 10 向高位进 1。
# 用法：
#   bash scripts/bump-version.sh        # patch +1
#   bash scripts/bump-version.sh 7      # patch +7（一批 7 项修复）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION_FILE="$ROOT/VERSION"
STEP="${1:-1}"

case "$STEP" in
    ''|*[!0-9]*)
        echo "用法: $0 [patch增量(非负整数)]" >&2
        exit 2
        ;;
esac

VERSION_VALUE="$(tr -d '[:space:]' < "$VERSION_FILE")"
IFS=. read -r MAJOR MINOR PATCH <<< "$VERSION_VALUE"
OLD="${MAJOR}.${MINOR}.${PATCH}"

for ((i = 0; i < STEP; i++)); do
    PATCH=$((PATCH + 1))
    if ((PATCH >= 10)); then
        PATCH=0
        MINOR=$((MINOR + 1))
        if ((MINOR >= 10)); then
            MINOR=0
            MAJOR=$((MAJOR + 1))
        fi
    fi
done

NEW="${MAJOR}.${MINOR}.${PATCH}"
printf '%s\n' "$NEW" > "$VERSION_FILE"
echo "版本号: ${OLD} -> ${NEW}（patch +${STEP}）"
