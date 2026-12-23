# Kodiex

基于 **Kodi 19.5 (Matrix)** 的 Android TV 定制版，专注解决中文音乐库与 CUE 分轨播放的痛点。可与官方 Kodi / KodiNerds 并存安装。

**当前版本：v1.0**（2026-12-23）

## 下载安装

- 前往 [Releases](https://github.com/ttbb1211/kodiex/releases) 下载 `kodiex_v1.0_arm64-v8a.apk`
- 适用：Android TV / arm64-v8a（NVIDIA Shield TV 2017 · Android TV 11 实测通过）
- 包名 `org.xbmc.kodiex`，应用名 **Kodiex**，首页顶栏 logo 显示 **KODIEX**，与 Kodi / KodiNerds 同装互不影响

## v1.0 修复内容

1. **CUE 中文曲名乱码**
   原版 Kodi 解析 CUE 时逐行判断编码，GBK 行若碰巧构成合法 UTF-8 就会原样保留，导致「小薇」→ `Сޱ`、「倩影」→ `ٻӰ`、「未知」→ `δ֪` 这类乱码。
   现改为整文件读入后统一判定编码（UTF-8 BOM / UTF-16 BOM / NUL 探测 UTF-16 / 整文件严格 UTF-8 / 否则按 GUI 字符集转换），再交给解析器。

2. **首页「最近加入」排序**
   原版按 `dateAdded` 排序（实测等于音频文件 mtime，即抓轨时间），现改为按 `dateNew`（入库扫描时间）降序，`idAlbum` 兜底。

3. **生僻字显示方框**
   内置 `arial.ttf` 替换为「原 DejaVu + 26 个缺字字形合并」版本（覆盖「櫈」等生僻/异体字），行高与上伸部度量保持不变，不会顶坏 OSD 版式；默认字体设为 Arial。

4. **改 CUE 后重扫旧条目残留**
   - 目录 hash 纳入 CUE 文件内容：即使文件大小 / mtime 没变也能检测到改动
   - 重扫时解析目录内 CUE 并清理旧条目：包括跨目录存储、以及被删除 / 改名 CUE 留下的旧记录
   - 含 CUE 的目录重扫后强制清理空专辑

5. **CUE 轨道 offset 防护**
   播放时起始偏移超过音频总时长的坏轨道记警告并跳过，不再 seek 越界反复跳曲；结束偏移越界自动夹到音频总时长。

6. **独立身份**
   包名、应用名、首页 logo 全部独立，方便与 KodiNerds 对比测试。

## 已知限制

- 仅提供 arm64-v8a debug 签名包（个人自用）
- 音乐库更新仍需手动执行「更新资料库」
- 文件名 / 目录名中的 PUA 私有区乱码（老抓取工具遗留）无字体可救，未处理
- 基于 Kodi 19.5，不含新版 Kodi 功能

## 从源码构建

- 基线：`xbmc/xbmc` Matrix 19.5（`f8fdeb6`），本仓库分支 `kodiex`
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
- `xbmc/music/infoscanner/MusicInfoScanner.cpp`：最近加入按入库时间、目录 hash 含 CUE 内容、CUE 重扫清理
- `xbmc/music/MusicDatabase.{h,cpp}`：`GetRecentlyAddedAlbums` / `GetRecentlyAddedAlbumSongs`、`RemoveCueSongs`
- `xbmc/cores/paplayer/PAPlayer.cpp`：CUE 轨道 offset 越界防护
- `media/Fonts/arial.ttf`、`system/settings/settings.xml`：内置字形合并字体与默认字体
- `media/vendor_logo.png`、`addons/skin.estuary/xml/Home.xml`：KODIEX logo
- `version.txt`、`tools/android/packaging/`：包名 / 应用名独立、mavenCentral 替换 jcenter
- `tools/depends/native/m4/`：Debian 12 / glibc 2.34+ 编译补丁

## 许可

基于 [Kodi](https://github.com/xbmc/xbmc)，遵循 GPL-2.0-or-later；原版权归 Kodi 团队及贡献者所有。本仓库为个人定制分支。

## 更新记录

- **v1.0**（2026-12-23）：首个版本。CUE 整文件编码识别、最近加入按入库时间、内置生僻字字体、KODIEX logo 与独立包名、CUE 重扫自愈与 offset 防护。
