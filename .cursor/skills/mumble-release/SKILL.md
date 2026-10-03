---
name: mumble-release
description: >-
  发布私有版 Mumble Windows 客户端到自动更新服务器（上传安装包、更新 version JSON、验证接口）。
  Use when the user says 发版、发布新版本、发布更新、release client、upload installer,
  or asks to push a new Mumble build to www.azraelkaxi.top.
---

# Mumble 私有版发版

用户说「发版」或要求发布新客户端时，**立即按本流程执行**（不要只口述步骤）。

背景说明见仓库 [`docs/PrivateUpdateServer.md`](../../../docs/PrivateUpdateServer.md)。

## 固定信息

| 项 | 值 |
|----|-----|
| SSH Host | `azrael-mumble`（`122.51.50.121`） |
| 版本检查 | `http://122.51.50.121/v1/version-check` |
| 安装包 | `http://122.51.50.121/files/` |
| 国内目录 | `/www/wwwroot/azraelkaxi.top/`（`update.json`、`bin/version_check.py`、`files/`） |
| 客户端更新地址 | `src/mumble/WebFetch.cpp` 里 `update` 服务 → `http://122.51.50.121` |
| 旧客户端过渡 | `web-prod` 仍保留同一份 `update.json` 和安装包。1.7.11 及更早的客户端还会连首尔检查一次 |

## 发版前必须拿到的信息

若用户未提供，先问清楚再继续：

1. **本地安装包路径**（`.exe` / `.msi`）
2. **新版本号**（如 `1.7.1`，必须高于当前线上 `latest`）

可选：远程文件名（默认用本地文件名）。

先读线上当前版本：

```bash
ssh -o BatchMode=yes azrael-mumble "cat /www/wwwroot/azraelkaxi.top/update.json"
```

确认新版本号 `>` 线上 `latest`。

## 执行步骤（按顺序）

### 1. 上传安装包

PowerShell（Windows 本机）：

```powershell
scp -o BatchMode=yes "LOCAL_INSTALLER_PATH" web-prod:/www/apps/mumble-update/files/REMOTE_FILENAME
scp -o BatchMode=yes "LOCAL_INSTALLER_PATH" azrael-mumble:/www/wwwroot/azraelkaxi.top/files/REMOTE_FILENAME
```

上传后设权限：

```bash
ssh -o BatchMode=yes web-prod "chown www:www /www/apps/mumble-update/files/REMOTE_FILENAME && ls -lh /www/apps/mumble-update/files/REMOTE_FILENAME"
ssh -o BatchMode=yes azrael-mumble "chown www:www /www/wwwroot/azraelkaxi.top/files/REMOTE_FILENAME && ls -lh /www/wwwroot/azraelkaxi.top/files/REMOTE_FILENAME"
```

1.7.12 起，检查和下载都用 `http://122.51.50.121`。`update.json` 写到国内 `/www/wwwroot/azraelkaxi.top/update.json`，并同步一份到 `web-prod`，这样更早的客户端还能发现这一版。安装包链接保持 `http://122.51.50.121/files/REMOTE_FILENAME`。改国内 `version_check.py` 后要 `systemctl restart mumble-version-check.service`。

### 2. 更新 `update.json`

用远程命令写入（避免手工 nano）。`latest` 与 `installer` 换成本次值：

```bash
ssh -o BatchMode=yes web-prod 'python3 -c "import json; from pathlib import Path; p=Path(\"/www/apps/mumble-update/update.json\"); p.write_text(json.dumps({\"latest\":\"NEW_VERSION\",\"installer\":\"/files/REMOTE_FILENAME\"}, indent=2)+\"\\n\", encoding=\"utf-8\")"'
```

或先把 JSON 写到临时文件再 `scp`。改完**不必**重启 `mumble-version-check.service`。

### 3. 验证（必须做）

```bash
# 国内检查：旧版本应返回含 http://122.51.50.121/files/ 的 HTML
curl.exe -sS "http://122.51.50.121/v1/version-check?ver=OLD_VERSION"

# 新版本应为空正文
curl.exe -sS -w "\nLEN:%{size_download}\n" "http://122.51.50.121/v1/version-check?ver=NEW_VERSION"

# 安装包可下载
curl.exe -sSI "http://122.51.50.121/files/REMOTE_FILENAME"
```

`OLD_VERSION` 可用更新前的 `latest`，或任意更低版本（如 `1.0.0`）。

任一项失败则排查后重试，不要对用户报「已发版成功」。

### 4. 向用户汇报

简洁说明：

- 新版本号
- 安装包 URL：`http://122.51.50.121/files/REMOTE_FILENAME`（备用 `https://www.azraelkaxi.top/files/REMOTE_FILENAME`）
- 验证结果（有更新 / 已最新 / 下载头）
- 用户侧：重启客户端或 Help → Check for Updates；确认后自动下包装并退出旧客户端

## 注意

- 只发 Windows 安装包。版本检查在 `www`；安装包同时放到 `azrael-mumble` 的 `/www/wwwroot/azraelkaxi.top/files/`，用 IP 的 HTTP 下载
- 根域 `azraelkaxi.top` 有 DNSPod 未备案拦截，下载地址用 `http://122.51.50.121`，不要改回根域
- 安装包未代码签名时，用户可能遇到 SmartScreen，属预期
- 若用户只要「说明怎么发」而不要代操作：指向 `docs/PrivateUpdateServer.md`，仍可读本 skill 核对步骤
