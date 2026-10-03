# 私有版客户端自动更新说明

本文说明魔改版 Mumble 的 Windows 自动更新如何工作，以及发版时要改哪里。

## 对 Agent：说「发版」时

在 Cursor 里直接说 **发版** / **发布新版本**，会触发项目 skill：

[`.cursor/skills/mumble-release/SKILL.md`](../.cursor/skills/mumble-release/SKILL.md)

Agent 应按该 skill **实际执行**：上传安装包 → 改 `update.json` → curl 验证 → 汇报结果。  
你需要提供：本地安装包路径 + 新版本号。

## 结论（先看这个）

| 项目 | 说明 |
|------|------|
| 版本检查 | `http://122.51.50.121/v1/version-check` |
| 安装包下载 | `http://122.51.50.121/files/` |
| 部署机器 | `azrael-mumble`（`122.51.50.121`）。`web-prod` 只给 1.7.11 及更早的客户端过渡 |
| 为什么不用域名 | 根域 `azraelkaxi.top` 外网 HTTP 被 DNSPod 未备案拦截，所以下载用 IP，不用域名 |

1.7.12 起，`WebFetch` 的更新检查固定走 `http://122.51.50.121`。安装包链接也是这个 IP 的 HTTP。不用根域名，避免 DNSPod 未备案拦截。

## 为什么挂在 www，而不是 Mumble 服务器

- **Mumble 语音服务**在 `azraelkaxi.top` → `122.51.50.121`（SSH 别名：`azrael-mumble`）
- **网站 / HTTPS**在 `www.azraelkaxi.top` → `43.133.230.43`（SSH 别名：`web-prod`）

根域 `azraelkaxi.top` 在腾讯云/DNSPod 侧会被跳到拦截页（`dnspod.qcloud.com/static/webblock.html`），因此：

1. Let’s Encrypt HTTP-01 校验失败  
2. 客户端强制走 `https://` 时也无法从根域拉更新  

更新检查只是 HTTP(S) 下载，不必和语音服务同机，所以放在已有正常 HTTPS 的 `www` 上。

## 客户端行为（Windows）

1. 启动时（若开启检查更新）请求：  
   `https://www.azraelkaxi.top/v1/version-check?ver=<当前版本>&os=WinX64&...`
2. **无更新**：接口返回空正文 → 不弹窗  
3. **有更新**：返回类似  
   ```html
   <p><a href="/files/mumble-setup-1.7.1.exe">Mumble 1.7.1</a></p>
   ```
4. 客户端自动下载安装包到本地 `Snapshots/`，询问是否安装  
5. 用户确认后启动安装程序并退出旧客户端  

说明：

- 小圈子构建**不校验** Windows 代码签名（未签名安装包也可装）  
- Windows 仍可能弹出 SmartScreen「未知发布者」，选「仍要运行」即可  
- **带自动更新能力的第一版**仍需手动发给用户安装一次，之后才能自动升  

## 服务器目录与服务

在 `web-prod`（`43.133.230.43`）上：

```
/www/apps/mumble-update/
  update.json              # 最新版本号 + 安装包路径
  bin/version_check.py     # 版本比较接口
  files/                   # 安装包静态文件
```

- systemd 服务：`mumble-version-check.service`（监听 `127.0.0.1:18081`）  
- Nginx（`mainweb.conf`）把  
  - `/v1/version-check` 反代到上述服务  
  - `/files/` 映射到安装包目录  

## 发新版时怎么做

SSH 登录 www 机器：

```bash
ssh web-prod
```

### 1. 上传安装包

```bash
# 示例：把本地安装包拷上去
scp mumble-setup-1.7.1.exe web-prod:/www/apps/mumble-update/files/
```

### 2. 修改版本配置

编辑 `/www/apps/mumble-update/update.json`：

```json
{
  "latest": "1.7.1",
  "installer": "/files/mumble-setup-1.7.1.exe"
}
```

注意：

- `latest` 必须**高于**旧客户端的 `Version::getRelease()`（如 `1.7.0`）  
- `installer` 用站点相对路径，对应 `files/` 下的真实文件名  
- 改完 JSON **不用重启**服务，下次检查即生效  

### 3. 自测

```bash
# 应返回升级 HTML
curl -sS "https://www.azraelkaxi.top/v1/version-check?ver=1.6.0"

# 已是最新时应为空
curl -sS -w "\nLEN:%{size_download}\n" "https://www.azraelkaxi.top/v1/version-check?ver=1.7.1"

# 安装包应能下载
curl -sSI "https://www.azraelkaxi.top/files/mumble-setup-1.7.1.exe"
```

## 相关 SSH 别名（本机 `~/.ssh/config`）

| Host | 机器 | 用途 |
|------|------|------|
| `web-prod` | `43.133.230.43` | www / 更新服务 |
| `azrael-mumble` | `122.51.50.121` | Mumble 语音服务 |

## 若以后坚持要用根域 `azraelkaxi.top`

需要先解决未备案拦截（完成备案，或换不受该拦截影响的线路/域名），再在该机配置 HTTPS，并把 `WebFetch.cpp` 里的域名改回 `azraelkaxi.top`。在此之前请继续使用 `www.azraelkaxi.top`。
