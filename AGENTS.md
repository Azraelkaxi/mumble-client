# Agent 说明

## 私有版发版（自动更新）

用户说 **发版**、**发布新版本**、**发布更新** 时，必须先读取并遵循项目 skill：

- [`.cursor/skills/mumble-release/SKILL.md`](.cursor/skills/mumble-release/SKILL.md)

按该 skill **实际执行**上传安装包、更新 `update.json`、验证接口，不要只口述步骤。

背景与手动操作说明见 [`docs/PrivateUpdateServer.md`](docs/PrivateUpdateServer.md)。

---

## Windows 编译环境（本机已有，禁止乱装）

本机打包环境统一在 **`D:\develop\env`**。用户已用这套环境打过包。  
**不要**再下载/安装另一套 Qt、vcpkg、CMake、Ninja，也**不要**按上游文档去装 `x64-windows-static-md` 官方静态环境（本机不是那条路线）。

### 工具路径（固定）

| 用途 | 路径 |
|------|------|
| CMake | `D:\develop\env\cmake\bin\cmake.exe` |
| Ninja | `D:\develop\env\ninja\ninja.exe` |
| Qt 6.8.2 (MinGW) | `D:\develop\env\Qt\6.8.2\mingw_64` |
| MinGW g++ 13.1 | `D:\develop\env\Qt\Tools\mingw1310_64\bin` |
| vcpkg | `D:\develop\env\vcpkg` |
| VS BuildTools（备用） | `D:\develop\ide\VS\Microsoft Visual Studio\2022\BuildTools` |

### 正确技术栈

- **编译器**：MinGW（与 Qt `mingw_64` 配套）
- **vcpkg triplet**：**`x64-mingw-dynamic`**（主用）
- **构建目录**：`D:\develop\mumble\build-mingw`
- **不要**默认改用 MSVC + `x64-windows-static-md`，除非用户明确要求

### 依赖现状（vcpkg）

`x64-mingw-dynamic` 里已有（够客户端主体用）：

- openssl、protobuf、opus、zlib、libsndfile、boost（多模块）、expat、pcre2 等
- Qt 不走 vcpkg，用上面的 `Qt\6.8.2\mingw_64`

**Poco 用法（已踩坑）：**

- `poco[xml,zip]` 已装在 `x64-mingw-static`
- `poco:x64-mingw-dynamic` **编不过**（Zip 链接错误），不要反复装
- 配置时把 static 的 Poco 指进去即可：

```text
-DCMAKE_PREFIX_PATH=D:/develop/env/Qt/6.8.2/mingw_64;D:/develop/env/vcpkg/installed/x64-mingw-static
-DPoco_DIR=D:/develop/env/vcpkg/installed/x64-mingw-static/share/poco
```

本机未装 Bonjour/mdnsresponder 时加 `-Dzeroconf=OFF`（局域网自动发现关掉，直连服务器不受影响）。

### 编译前子模块

至少初始化这些（未 init 会缺 `CompilerFlags` 等）：

```powershell
cd D:\develop\mumble
git submodule update --init --recursive `
  3rdparty/cmake-compiler-flags `
  3rdparty/speexdsp `
  3rdparty/rnnoise-src `
  3rdparty/nlohmann_json `
  3rdparty/utfcpp `
  3rdparty/CLI11 `
  3rdparty/spdlog `
  3rdparty/SPSCQueue `
  3rdparty/minhook `
  3rdparty/tracy `
  3rdparty/flag-icons
```

### 推荐 CMake 配置（客户端）

在 **Developer / 普通 PowerShell** 均可，先设 PATH：

```powershell
$env:PATH = "D:\develop\env\Qt\Tools\mingw1310_64\bin;D:\develop\env\Qt\6.8.2\mingw_64\bin;D:\develop\env\cmake\bin;D:\develop\env\ninja;" + $env:PATH
cd D:\develop\mumble
if (-not (Test-Path build-mingw)) { mkdir build-mingw }
cd build-mingw

cmake -G Ninja `
  "-DCMAKE_BUILD_TYPE=Release" `
  "-DCMAKE_INSTALL_PREFIX=D:/develop/mumble/dist" `
  "-DCMAKE_C_COMPILER=D:/develop/env/Qt/Tools/mingw1310_64/bin/gcc.exe" `
  "-DCMAKE_CXX_COMPILER=D:/develop/env/Qt/Tools/mingw1310_64/bin/g++.exe" `
  "-DVCPKG_TARGET_TRIPLET=x64-mingw-dynamic" `
  "-DCMAKE_TOOLCHAIN_FILE=D:/develop/env/vcpkg/scripts/buildsystems/vcpkg.cmake" `
  "-DCMAKE_PREFIX_PATH=D:/develop/env/Qt/6.8.2/mingw_64;D:/develop/env/vcpkg/installed/x64-mingw-static" `
  "-DPoco_DIR=D:/develop/env/vcpkg/installed/x64-mingw-static/share/poco" `
  "-Dstatic=OFF" `
  "-Dserver=OFF" `
  "-Dice=OFF" `
  "-Doverlay=OFF" `
  "-Dplugins=OFF" `
  "-Dg15=OFF" `
  "-Dcrash-report=OFF" `
  "-Dtranslations=ON" `
  "-Dbundle-qt-translations=ON" `
  "-Dzeroconf=OFF" `
  "-Dwarnings-as-errors=OFF" `
  "-Djackaudio=OFF" `
  "-Dbundled-speex=ON" `
  "-Dbundled-rnnoise=ON" `
  "-Dtests=OFF" `
  "-Dpackaging=OFF" `
  "-DBUILD_NUMBER=<递增数字>" `
  ..

cmake --build . --target mumble
```

产物：`build-mingw\mumble.exe`。先收集依赖到无空格目录，再打成单个安装包 exe（自动更新用 `ShellExecute` 启动该 exe，不能发 zip）：

```powershell
$out = "D:\develop\mumble\dist\mumble-fxss-kaxi-1.7.1"
mkdir $out -Force
copy build-mingw\mumble.exe $out
copy build-mingw\*.dll $out
& D:\develop\env\Qt\6.8.2\mingw_64\bin\windeployqt.exe --release --no-translations --no-compiler-runtime "$out\mumble.exe"
copy D:\develop\env\vcpkg\installed\x64-mingw-dynamic\bin\libboost*.dll $out
copy D:\develop\env\Qt\Tools\mingw1310_64\bin\libgcc_s_seh-1.dll $out
copy D:\develop\env\Qt\Tools\mingw1310_64\bin\libstdc++-6.dll $out
copy D:\develop\env\Qt\Tools\mingw1310_64\bin\libwinpthread-1.dll $out
powershell -NoProfile -ExecutionPolicy Bypass -File D:\develop\mumble\scripts\pack-setup.ps1 `
  -SourceDir $out `
  -OutExe "D:\develop\mumble\dist\mumble-fxss-kaxi-1.7.1.exe"
```

安装包默认装到 `%LOCALAPPDATA%\Mumble`，并创建开始菜单和桌面快捷方式。发版上传这个 `.exe`。

### Agent 行为约束

1. 编译/打包时**优先使用** `D:\develop\env`，先检查路径是否存在再动手  
2. 缺依赖时**只装缺的 vcpkg 包**（当前预期只有 `poco:x64-mingw-dynamic`），不要“重装环境”  
3. 不要擅自改成官方 static MSVC 流程  
4. 版本号用 `-DBUILD_NUMBER=N`；发版时与服务器 `update.json` 的 `latest`（`1.7.N`）对齐  
