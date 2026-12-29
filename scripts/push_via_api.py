#!/usr/bin/env python3
"""git push via GitHub Git Database API —— 本机代理墙下的推送通道。

背景（2026-10-23 实锤）：
  本机 WorkBuddy 代理放行 api.github.com、拦截 github.com
  （CONNECT tunnel 502 / schannel 断开），git push / git fetch 均不可用。
  改用 Git Database API（blob / tree / commit / ref）完成推送，
  全程走 api.github.com。

用法：
  GH_TOKEN=<classic PAT，repo scope> python scripts/push_via_api.py [branch]
  默认 branch=main。要求本地 branch 是远端 branch 的严格快进。

配套规范（实测 GitHub 对象规范化后确定，违反即 sha 分叉）：
  本地 commit 必须用：git commit --cleanup=verbatim -F <无尾部换行的消息文件>
  （git 默认规范 message 以 \n 结尾，GitHub 会 strip 掉，差一个字节；
   date 用本机时区即可，GitHub 对象层保留传入时区）。
  在此基础上，API 推送产生的远端 commit 与本地 commit 字节一致，
  sha 精确相等，历史零分叉。

已实现的自动化：
  - blob/tree 不存在时按本地 git 对象递归补齐（新文件/新目录无需手工预处理）；
  - 推送后校验远端 commit sha 与本地是否一致；不一致时枚举
    tz × 尾部换行把远端 commit 对象在本地重建并对齐 ref（兜底）。
"""
import base64
import http.client
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime


class ApiError(Exception):
    pass


def git(*args, input_bytes=None, check=True):
    r = subprocess.run(["git", *args], capture_output=True, input=input_bytes)
    if check and r.returncode != 0:
        sys.exit(f"git {' '.join(args)} 失败: {r.stderr.decode()[:300]}")
    return r.stdout


def ensure_tree_remote(call, local_tree: str) -> str:
    """确保远端存在该 tree（含全部子 blob / subtree），返回远端 tree sha。

    本地 tree 条目顺序即 git 对象内顺序（ls-tree 已按规范排序），
    GitHub 原样构造时 sha 与本地一致（实测：scripts/ 目录树即如此）。
    """
    try:
        call("GET", f"/git/trees/{local_tree}")
        return local_tree
    except ApiError as e:
        if "404" not in str(e):
            raise
    entries = []
    # -z：记录以 NUL 分隔、路径零转义（quotepath 会把中文输出成
    # "docs/\"M2-\346\..." 字面量，原样推给 API 就会在远端树里
    # 存下带引号的坏文件名 —— 0.1.0→0.1.1 期间实锤，勿删 -z）。
    for record in git("ls-tree", "-z", local_tree).split(b"\0"):
        if not record:
            continue
        meta, path = record.split(b"\t", 1)
        mode, otype, osha = (x.decode() for x in meta.split())
        if otype == "tree":
            osha = ensure_tree_remote(call, osha)
        elif otype == "blob":
            try:
                # probe=True：只确认远端有这个 blob，不读正文。
                # 仓库里带着 release/ 的安装包，单个 blob 好几 MB，
                # 经代理读完经常 IncompleteRead（2026-11-08 实锤），
                # 而这里只需要「存在 / 404」这一个信息。
                call("GET", f"/git/blobs/{osha}", probe=True)
            except ApiError as e:
                if "404" not in str(e):
                    raise
                content = git("cat-file", "blob", osha)
                nb = call("POST", "/git/blobs", {
                    "content": base64.b64encode(content).decode(),
                    "encoding": "base64",
                })
                osha = nb["sha"]
        else:
            raise ApiError(f"不支持的 tree 条目类型: {otype}")
        entries.append({"path": path.decode("utf-8"), "mode": mode, "type": otype, "sha": osha})
    nt = call("POST", "/git/trees", {"tree": entries})
    same = "一致" if nt["sha"] == local_tree else "不等价（GitHub 规范化）"
    print(f"  tree {local_tree[:7]} -> {nt['sha'][:7]}（{same}）")
    return nt["sha"]


def align_local(api_get, branch: str, remote_head: str) -> bool:
    """把远端 commit 对象在本地重建，并将本地 branch ref 指向它。

    GitHub 的对象规范化（2026-10-23 暴力枚举实锤）：
      - message strip 尾部换行（本地 git 规范以 \n 结尾，差一个字节）；
      - author/committer date 的时区在对象层保留传入值（如 +0800），
        API 展示层才转成 UTC Z —— 即 API 不回原始 tz。
    因此这里对 tz × 尾部换行做小规模枚举，命中即入库并对齐 ref。
    """
    c = api_get(f"/git/commits/{remote_head}")
    tree_s = c["tree"]["sha"]
    parent_s = c["parents"][0]["sha"]
    an, ae = c["author"]["name"], c["author"]["email"]
    cn, ce = c["committer"]["name"], c["committer"]["email"]
    a_ts = int(datetime.fromisoformat(c["author"]["date"].replace("Z", "+00:00")).timestamp())
    c_ts = int(datetime.fromisoformat(c["committer"]["date"].replace("Z", "+00:00")).timestamp())
    msg = c["message"]
    tzs = [f"{s}{h:02d}00" for s in ("+", "-") for h in range(0, 15)]
    for tz in tzs:
        for tail in ("", "\n"):
            raw = (
                f"tree {tree_s}\nparent {parent_s}\n"
                f"author {an} <{ae}> {a_ts} {tz}\n"
                f"committer {cn} <{ce}> {c_ts} {tz}\n\n{msg}{tail}"
            ).encode()
            sha = git("hash-object", "-t", "commit", "--stdin", input_bytes=raw).decode().strip()
            if sha == remote_head:
                git("hash-object", "-t", "commit", "-w", "--stdin", input_bytes=raw)
                git("update-ref", f"refs/heads/{branch}", sha)
                return True
    print(f"⚠️ 枚举未命中（{len(tzs) * 2} 组合），本地 ref 未动")
    return False


def _squash_push(call, branch, remote_sha):
    """本地对象链损坏时的兜底：把当前工作树压成单个 commit 叠到远端 head 上。

    不做 ancestry 校验（本地根本遍历不了），只保证内容正确、远端历史线性前进。
    """
    tree_s, an, ae, ad, cn, ce, cd = git(
        "show", "-s", "--format=%T%n%an%n%ae%n%aI%n%cn%n%ce%n%cI", "HEAD"
    ).decode().rstrip("\n").split("\n")
    msg = git("show", "-s", "--format=%B", "HEAD").decode().rstrip("\n")
    tree_s = ensure_tree_remote(call, tree_s)
    nc = call("POST", "/git/commits", {
        "message": msg,
        "tree": tree_s,
        "parents": [remote_sha],
        "author": {"name": an, "email": ae, "date": ad},
        "committer": {"name": cn, "email": ce, "date": cd},
    })
    call("PATCH", f"/git/refs/heads/{branch}", {"sha": nc["sha"], "force": False})
    # 本地缺该 commit 对象时 update-ref 会失败，属预期（远端已更新）
    subprocess.run(["git", "update-ref", f"refs/heads/{branch}", nc["sha"]], check=False)
    print(f"远端 {branch} -> {nc['sha'][:7]}（压平推送，{msg.splitlines()[0]}）")
    subprocess.run(
        [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                      "import_from_remote.py"), branch],
        check=False,
    )
    print("✅ 完成（本地 ref 已指向远端提交；如 git log 仍报缺失对象，属本地历史损坏，不影响代码）")


def run(call, branch):
    local_sha = git("rev-parse", "HEAD").decode().strip()
    remote_sha = call("GET", f"/git/ref/heads/{branch}")["object"]["sha"]

    if os.environ.get("PUSH_SQUASH") == "1":
        return _squash_push(call, branch, remote_sha)

    # 严格快进校验：远端必须是本地的祖先，否则拒绝推送
    if subprocess.run(["git", "merge-base", "--is-ancestor", remote_sha, local_sha]).returncode != 0:
        sys.exit(f"本地与远端已分叉（{remote_sha[:7]} 不是 {local_sha[:7]} 的祖先），请先人工对齐")

    ahead = git("rev-list", f"{remote_sha}..{local_sha}").decode().split()
    if not ahead:
        print(f"无需推送：本地 {local_sha[:7]} 与远端 {branch} 一致")
        return

    print(f"本地领先 {len(ahead)} 个 commit，逐个经 Git Database API 推送…")
    prev = remote_sha
    for c in reversed(ahead):  # 老的先推
        tree_s, an, ae, ad, cn, ce, cd = git(
            "show", "-s", "--format=%T%n%an%n%ae%n%aI%n%cn%n%ce%n%cI", c
        ).decode().rstrip("\n").split("\n")
        # %B 输出会补一个尾部换行（git format 自身行为，非对象内容），
        # 必须剥掉：否则传给 API 的 message 比本地 commit 对象多一个 \n，
        # 远端 commit sha 与本地失配（2026-10-23 实测踩坑）。
        msg = git("show", "-s", "--format=%B", c).decode().rstrip("\n")
        n_parents = len(git("show", "-s", "--format=%P", c).decode().split())
        if n_parents != 1:
            sys.exit(f"{c[:7]} 是 merge commit（{n_parents} 个 parent），本脚本不支持")
        tree_s = ensure_tree_remote(call, tree_s)
        nc = call("POST", "/git/commits", {
            "message": msg,
            "tree": tree_s,
            "parents": [prev],
            "author": {"name": an, "email": ae, "date": ad},
            "committer": {"name": cn, "email": ce, "date": cd},
        })
        print(f"  {c[:7]} -> {nc['sha'][:7]}  {msg.splitlines()[0]}")
        prev = nc["sha"]
    call("PATCH", f"/git/refs/heads/{branch}", {"sha": prev, "force": False})
    print(f"远端 {branch} -> {prev[:7]}")

    local_last = ahead[0]  # rev-list 输出为倒序，第一个即最新
    if prev == local_last:
        print(f"✅ sha 精确匹配：本地 {local_last[:7]} == 远端，历史零分叉")
        return
    if align_local(lambda path: call("GET", path), branch, prev):
        print(f"✅ 完成：本地 {branch} 已对齐远端 {prev[:7]}")
        # 🔴 align_local 只重建了 commit 对象并移 ref，tree/blob 仍在远端 ——
        # 不导回来，下次 git commit/status 就会 "bad tree object HEAD"
        # （2026-10-23 出 0.1.1 修复包时实锤，勿删此调用）。
        subprocess.run(
            [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                          "import_from_remote.py"), branch],
            check=True,
        )
    else:
        print("⚠️ 推送成功，但本地对齐未完成（内容等价，sha 分叉）")


def main():
    branch = sys.argv[1] if len(sys.argv) > 1 else "main"
    token = os.environ.get("GH_TOKEN")
    if not token:
        sys.exit("GH_TOKEN 未设置（export GH_TOKEN=<PAT>）")

    # 🔴 必须先把工作目录钉在仓库根。`git ls-tree <tree>` 默认只列**当前目录**
    # 下的条目，脚本要是从 scripts/ 里被调用（cd scripts && python _push_once.py），
    # 整棵项目树会被压成 scripts 的内容推上去 —— 2026-11-27 实测把远端 main
    # 的 src-tauri、src 全部弄丢，只剩一排 .py。别删这两行。
    os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

    url = git("remote", "get-url", "origin").decode().strip()
    slug = url.split("github.com/")[1].rstrip("/")
    if slug.endswith(".git"):
        slug = slug[:-4]
    api_base = f"https://api.github.com/repos/{slug}"

    def call(method, path, data=None, probe=False):
        body = json.dumps(data).encode() if data is not None else None
        last = None
        for attempt in range(5):
            req = urllib.request.Request(api_base + path, data=body, method=method)
            req.add_header("Authorization", "Bearer " + token)
            req.add_header("Accept", "application/vnd.github+json")
            try:
                with urllib.request.urlopen(req, timeout=90) as r:
                    if probe:
                        return {"probe": True}  # 只关心状态码，不读 body
                    raw = r.read()
                    return json.loads(raw) if raw else {}
            except urllib.error.HTTPError as e:
                detail = e.read().decode()[:300]
                if e.code >= 500 and attempt < 4:
                    last = f"{e.code}: {detail}"
                    time.sleep(1.5 * (attempt + 1))
                    continue
                raise ApiError(f"API {method} {path} -> {e.code}: {detail}")
            except (urllib.error.URLError, http.client.IncompleteRead, ConnectionError) as e:
                # 代理偶发截断 / 掐连接，退避重试即可
                last = str(e)
                if attempt < 4:
                    time.sleep(1.5 * (attempt + 1))
                    continue
                raise ApiError(f"API {method} {path} 网络失败: {last}")
        raise ApiError(f"API {method} {path} 失败: {last}")

    try:
        run(call, branch)
    except ApiError as e:
        sys.exit(str(e))


if __name__ == "__main__":
    main()
