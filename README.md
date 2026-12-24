# Kodiex

基于 **Kodi 19.5 (Matrix)** 的安卓定制版，专注解决中文音乐库与 CUE 分轨播放的痛点。可与官方 Kodi / KodiNerds 并存安装。

**当前版本：v1.0.1**（2026-12-24）

## 下载安装

- 前往 [Releases](https://github.com/ttbb1211/kodiex/releases) 下载 `kodiex_v1.0.1_arm64-v8a.apk`
- **安卓手机与 TV 盒子通用**：同一安装包包含手机桌面与电视桌面入口，支持触屏，最低 Android 5.0，仅支持 `arm64-v8a` 64 位机型（在 NVIDIA Shield TV 2017 · Android TV 11 实测）
- 包名 `org.xbmc.kodiex`，应用名 **Kodiex**，首页顶栏 logo 显示 **KODIEX**，与 Kodi / KodiNerds 同装互不影响
- **保留数据升级**：以后新版本直接覆盖安装（包括拷入 U 盘插到 Shield 上点击安装、或从 Releases 下载安装）即可保留曲库、播放记录与设置，无需先卸载

## 定制功能

1. **CUE 中文曲名编码识别**
   CUE 文件整文件统一判定编码（UTF-8 BOM / UTF-16 BOM / NUL 探测 UTF-16 / 整文件严格 UTF-8 / 否则按 GUI 字符集转换）后再解析，避免逐行误判导致 GBK 中文曲名变成西里尔/阿拉伯字符乱码。

2. **首页「最近加入的专辑」按入库时间排序**
   按 `dateNew`（实际入库时间）降序、`idAlbum` 降序排列，不再受音频文件 mtime（抓轨时间）影响。

3. **内置生僻字字形**
   内置 `arial.ttf` 为 DejaVu 合并生僻/异体字字形版本（如「櫈」等），默认字体设为 Arial。

4. **改 CUE 后重扫自动更新**
   - 目录 hash 纳入 CUE 文件内容，修改 CUE 文本即可被手动重扫识别
   - 重扫时清理旧 CUE 派生曲目（含跨目录存储、被删除或改名的 CUE 留下的记录），`cue_media` 按目录路径存储映射
   - 删除 `path` 行时同步清理 Kodi 的 `m_pathCache`，避免旧路径 id 复用导致曲目丢失或串目录

5. **移除专辑文件夹后扫库自动清理**
   - 整张专辑文件夹移走或删除后，手动扫描它所在的母目录或整库「更新媒体库」，该专辑会自动从曲库消失，无需再单独执行「清理音乐库」
   - 全程后台处理，无弹窗、无确认询问、无提示气泡
   - 安全边界：只清理本次扫描覆盖范围内、硬盘上确实已不存在的目录；扫描其它目录不误清；扫描根目录本身不存在（如硬盘未连接）时不做任何清理

6. **CUE 轨道 offset 越界防护**
   播放时起始偏移超过音频总时长的轨道记警告并跳过；结束偏移越界自动夹到音频总时长。

7. **禁用官方版本升级提醒**
   不启动内置 `service.xbmc.versioncheck` 服务，不会弹出官方新版升级提示，避免误触覆盖为官方原版。

8. **独立身份**
   独立包名 `org.xbmc.kodiex`、应用名 Kodiex、KODIEX 首页 logo。

## 已知限制

- 仅提供 arm64-v8a debug 签名包，不提供 macOS / iOS / Windows 预编译包
- 音乐库变动依赖手动扫描（改 CUE 或移走专辑文件夹后，手动扫描对应目录即可生效）
- 文件名 / 目录名中的 PUA 私有区乱码（老抓取工具遗留）无字体可救，未处理
- 应用内关于页版本号显示为 `19.5`（保持 Kodi 内核版本号不变）

## 从源码构建

- 基线：`xbmc/xbmc` Matrix 19.5（`f8fdeb6`），本仓库默认分支 `kodiex`
- 环境：Linux x86_64、JDK 8（Temurin）、Android SDK cmdline-tools 6200805、platforms `android-28` / `android-29`、build-tools `28.0.3` / `29.0.3`、NDK r20b

```bash
cd tools/depends
./bootstrap
./configure --with-tarballs="$TARBALLS" --host=aarch64-linux-android \
  --with-sdk-path="$SDK" --with-ndk-path="$NDK" --prefix="$DEPS"
make -j"$(nproc)"

cd ../..
make -C tools/depends/target/cmakebuildsys
cd build
make -j"$(nproc)"
make apk
```

产物：`kodiexapp-arm64-v8a-debug.apk`

### 主要改动文件

- `xbmc/CueDocument.cpp`：CUE 整文件编码识别
- `xbmc/music/MusicDatabase.{h,cpp}`：`GetRecentlyAddedAlbums` / `GetRecentlyAddedAlbumSongs` 按 `dateNew` 排序、`RemoveCueSongs`（`cue_media` 按目录路径存储）、`RemoveSongsFromPath` 清理 `m_pathCache`
- `xbmc/music/infoscanner/MusicInfoScanner.cpp`：目录 hash 纳入 CUE 内容、CUE 重扫清理、扫描收尾自动清理已不存在的目录
- `xbmc/cores/paplayer/PAPlayer.cpp`：CUE 轨道 offset 越界防护
- `xbmc/addons/Service.cpp`：禁用 `service.xbmc.versioncheck` 服务启动
- `media/Fonts/arial.ttf`、`system/settings/settings.xml`：内置字形合并字体与默认字体
- `media/vendor_logo.png`、`addons/skin.estuary/xml/Home.xml`：KODIEX logo
- `version.txt`、`tools/android/packaging/`：包名 / 应用名独立、mavenCentral 替换 jcenter
- `tools/depends/native/m4/`：Debian 12 / glibc 2.34+ 编译补丁

## 许可

基于 [Kodi](https://github.com/xbmc/xbmc)，遵循 GPL-2.0-or-later；原版权归 Kodi 团队及贡献者所有。本仓库为个人定制分支。
