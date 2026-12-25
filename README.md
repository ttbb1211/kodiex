# Kodiex

基于 **Kodi 19.5 (Matrix)** 的安卓定制版，专注解决中文音乐库与 CUE 分轨播放的痛点。可与官方 Kodi / KodiNerds 并存安装。

**当前版本：v1.0.6**（2026-12-25）

## 下载安装

- 前往 [Releases](https://github.com/ttbb1211/kodiex/releases) 下载 `kodiex_v1.0.6_arm64-v8a.apk`
- **安卓手机与 TV 盒子通用**：同一安装包包含手机桌面与电视桌面入口，支持触屏，最低 Android 5.0，仅支持 `arm64-v8a` 64 位机型（在 NVIDIA Shield TV 2017 · Android TV 11 实测）
- 包名 `org.xbmc.kodiex`，应用名 **Kodiex**，首页顶栏 logo 显示 **KODIEX**，与 Kodi / KodiNerds 同装互不影响
- **保留数据升级**：以后新版本直接覆盖安装（包括拷入 U 盘插到 Shield 上点击安装、或从 Releases 下载安装）即可保留曲库、播放记录与设置，无需先卸载
- **SACD GBK 插件补丁**（可选）：部分内嵌字符集编号 5（GBK 字节）的华语 SACD ISO 需要解码插件补丁 `libaudiodecoder.sacd.so`（把编号 5 按 GBK 解码），已随 Releases 提供 `kodiex_v1.0.6_sacd_gbk_plugin_arm64.zip`。覆盖安装 APK 不会覆盖已放好的插件；全新安装 / 换机 / 卸载重装 / 清除 App 数据后，先停止 Kodiex，再把解压出的 `libaudiodecoder.sacd.so` 放到：
  `/sdcard/Android/data/org.xbmc.kodiex/files/.kodiex/addons/audiodecoder.sacd/`

## 定制功能

1. **CUE 中文曲名编码识别**
   CUE 文件整文件统一判定编码（UTF-8 BOM / UTF-16 BOM / NUL 探测 UTF-16 / 整文件严格 UTF-8 / 否则按 GUI 字符集转换）后再解析，避免逐行误判导致 GBK 中文曲名变成西里尔/阿拉伯字符乱码。

2. **首页「最近加入的专辑」按专辑文件夹时间排序**
   按专辑所在文件夹的修改时间（目录 mtime，即拷贝/新建文件夹的时间）降序排列，同一秒按 `idAlbum` 降序兜底；全库重扫不会把顺序刷乱。扫描收尾（以及升级后首次打开音乐库）时把各专辑文件夹 mtime 记入 `album_dir_mtime` 表，硬盘未接/目录不可访问时保留上次记录。

3. **内置生僻字字形**
   内置 `arial.ttf` 为 DejaVu 合并生僻/异体字字形版本（如「櫈」等），默认字体设为 Arial。

4. **改 CUE 后重扫自动更新**
   - 目录 hash 纳入 CUE 文件内容，修改 CUE 文本即可被手动重扫识别
   - 重扫时清理旧 CUE 派生曲目（含跨目录存储、被删除或改名的 CUE 留下的记录），`cue_media` 按目录路径存储映射
   - 删除 `path` 行时同步清理 Kodi 的 `m_pathCache`，避免旧路径 id 复用导致曲目丢失或串目录

5. **移除专辑文件夹后扫库自动清理**
   - 整张专辑文件夹移走或删除后，手动扫描它所在的母目录或整库「更新媒体库」，该专辑会自动从曲库消失，无需再单独执行「清理音乐库」
   - 删除整个目录树时一并清理其下所有子目录在 `cue_media` 中的映射记录，不留残留行
   - 全程后台处理，无弹窗、无确认询问、无提示气泡
   - 安全边界：只清理本次扫描覆盖范围内、硬盘上确实已不存在的目录；扫描其它目录不误清；扫描根目录本身不存在（如硬盘未连接）时不做任何清理

6. **CUE 轨道 offset 越界防护**
   播放时起始偏移超过音频总时长的轨道记警告并跳过；结束偏移越界自动夹到音频总时长。

7. **SACD ISO 未入库浏览与播放封面**
   未入库 `.iso` 的曲目列表与正在播放均显示 ISO 所在文件夹的封面（`cover.jpg` / `folder.jpg` 等）；`Disc 1` 等多碟目录会自动向外层专辑目录找封面。

8. **SACD ISO 免 PC 预处理读中文标签（同名 `.xml` 自动回退）**
   - ISO 内嵌曲名为拼音/罗马音或空白时，只要同目录有**同名 `.xml`**（SACD metabase），自动显示其中的中文曲名、歌手、专辑，不用跑 PC 注入工具、不改动 ISO 本体
   - 同名 `.xml` 支持 UTF-8（含 BOM）、UTF-16（LE/BE）与 GBK 等旧式单字节编码，自动统一转 UTF-8 后解析，Windows 工具生成的 ANSI XML 不再乱码
   - 自动处理 XML 常见问题：字段名大小写混用、`<track>` 节点乱序（按 `TRACKNUMBER` 匹配）、专辑名脏值（如 `蔡琴老歌 (SACD)` 回退用文件名清洗并补 ` (SACD)`）、歌手/曲名尾随空格
   - 曲名只在 ISO 内嵌曲名为拼音/罗马音或空白时替换，内嵌已是中文/日文的曲名保留原样；但专辑名脏值清洗、缺失的歌手/专辑歌手/流派会独立从 XML 补齐，不受曲名是否替换影响
   - 回退流派采用 SACD 标准流派名白名单（与解码插件流派表一致，支持常见中英文别名归一化），`▲(SACD)女歌` 这类脏值直接忽略；ISO 内没有流派信息（无 `SACD_IGL`）的盘流派保持为空

9. **禁用官方版本升级提醒**
   不启动内置 `service.xbmc.versioncheck` 服务，不会弹出官方新版升级提示，避免误触覆盖为官方原版。

10. **独立身份**
    独立包名 `org.xbmc.kodiex`、应用名 Kodiex、KODIEX 首页 logo。

11. **退出不触发驱动崩溃**
    退出时以 `_exit(0)` 结束进程、跳过 C++ 静态析构，避开 Shield（Tegra）上 EGL 驱动析构 `NvEglSystem_Deinit` 的 SIGSEGV，以及退出阶段后台线程（电视主页频道同步）访问已销毁单例的崩溃；退出后再打开第一次即可正常进入，不再需要二次启动。

12. **音乐库自愈（`[Missing Tag]` 歌手行）**
    打开音乐库时检查 `artist` 表的 `idArtist=1`（`[Missing Tag]`，Kodi 给无歌手标签的歌曲/专辑固定使用的行），缺失则自动补回；避免该行丢失后所有无歌手 CUE 整轨专辑在专辑视图打开后无曲目（`songartistview` 内连接 `artist` 丢行）。

## 已知限制

- 仅提供 arm64-v8a debug 签名包，不提供 macOS / iOS / Windows 预编译包
- 音乐库变动依赖手动扫描（改 CUE 或移走专辑文件夹后，手动扫描对应目录即可生效）
- 文件名 / 目录名中的 PUA 私有区乱码（老抓取工具遗留）无字体可救，未处理
- 应用内关于页版本号显示为 `19.5`（保持 Kodi 内核版本号不变）；APK 的 `versionCode` 按版本递增（v1.0.6 为 `1905006`），位于 `cmake/scripts/android/Install.cmake` 的 aarch64 块
- XML 回退仅在 ISO 内嵌曲名非中文/日文且同目录存在同名 `.xml` 时生效（曲名替换条件）；专辑名/歌手/流派修补只要同目录存在同名 `.xml` 即可生效；既无 `.xml` 又无内嵌文本的裸盘无法显示曲名
- 内嵌编号 5 的 GBK 文本依赖解码插件补丁 `libaudiodecoder.sacd.so`（不在 APK 内，见「下载安装」）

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

- 在 `build/` 内重跑 `cmake .` 会把 `build/tools/depends/Makefile.include` 覆盖成占位文件，导致 `make apk` 打包步骤失败；重跑后先执行 `cp -f ../tools/depends/Makefile.include tools/depends/Makefile.include` 再 `make` / `make apk`

产物：`kodiexapp-arm64-v8a-debug.apk`

### 主要改动文件

- `xbmc/CueDocument.cpp`：CUE 整文件编码识别
- `xbmc/music/MusicDatabase.{h,cpp}`：`Open()` 自愈补回缺失的 `[Missing Tag]` 歌手行、`RefreshAlbumDirTimes`（`album_dir_mtime` 记录专辑文件夹 mtime）、`GetRecentlyAddedAlbums` / `GetRecentlyAddedAlbumSongs` 按文件夹 mtime 排序、`RemoveCueSongs`（`cue_media` 按目录路径存储，删目录树时连带清子目录行）、`RemoveSongsFromPath` 清理 `m_pathCache`
- `xbmc/music/infoscanner/MusicInfoScanner.cpp`：目录 hash 纳入 CUE 内容（16MB 上限）、CUE 重扫清理、扫描收尾自动清理已不存在的目录、扫描收尾刷新专辑文件夹时间
- `xbmc/cores/paplayer/PAPlayer.cpp`：CUE 轨道 offset 越界防护
- `xbmc/addons/Service.cpp`：禁用 `service.xbmc.versioncheck` 服务启动
- `xbmc/filesystem/MusicFileDirectory.cpp`、`xbmc/music/MusicThumbLoader.cpp`：SACD ISO 未入库曲目与播放封面（含多碟目录向外层找封面）
- `xbmc/addons/AudioDecoder.cpp`：SACD ISO 同名 `.xml` 标签自动回退（XML 编码识别 UTF-8/UTF-16/GBK、曲名与专辑/歌手/流派修补解耦）、脏专辑名清洗、流派白名单归一化
- `xbmc/platform/android/activity/android_main.cpp`：退出改 `_exit(0)` 跳过静态析构（避开 Shield EGL 驱动退出崩溃）
- `cmake/scripts/android/Install.cmake`：aarch64 `versionCode` 定制
- `media/Fonts/arial.ttf`、`system/settings/settings.xml`：内置字形合并字体与默认字体
- `media/vendor_logo.png`、`addons/skin.estuary/xml/Home.xml`：KODIEX logo
- `version.txt`、`tools/android/packaging/`：包名 / 应用名独立、mavenCentral 替换 jcenter
- `tools/depends/native/m4/`：Debian 12 / glibc 2.34+ 编译补丁

## 许可

基于 [Kodi](https://github.com/xbmc/xbmc)，遵循 GPL-2.0-or-later；原版权归 Kodi 团队及贡献者所有。本仓库为个人定制分支。
