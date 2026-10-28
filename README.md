# PocketCamera V2.10.0-rc1


**V2.10 候选版：**相册分段解码与缩略图缓存、跨页批量删除、成片成功后清理临时原图；Home 与相册之间切换不再取消 FX。主机验证和实机验收分别记录，详见[新版操作与验证说明](docs/queue-gallery-v2.10.md)。
**简体中文** | [English](README.en.md)

面向 **M5Stack Cardputer ADV + Unit CamS3-5MP（U174-B / PY260）** 的 Wi-Fi 相机与多媒体固件。照片、音乐和视频存储在 ADV 的 FAT32 microSD 卡，相机不需要插卡。可选 Unit Scroll，支持 PaHub 的 3 号通道。

## 当前状态

两端已构建并安装校验。V2.9.0 的原图保存、后台滤镜和恢复取景已获实机反馈；V2.9.1 的持续稳定性与性能仍在验证。

2026-10-22 后续修改：浏览器图库和完整照片下载已获用户实机确认，热点密码首次生成后固定保存。另新增四种街拍预设的候选源码与应用固件（两端已烧录并校验，新增效果待实拍确认）：`F-Sup400`、`F-Acros`、`G-Pos2`、`G-Neg2`；前两种来自公开胶片库，后两种为本项目自定义 GR 取向模拟，不增加参数。来源与验证见 [街拍预设说明](docs/plans/2026-10-22-street-presets.md)。

**已知问题：** 最近一次相机软件重启后，初始化成功但预览返回 HTTP 500，串口提示 `Resolution warm-up failed`。完全断开相机所有供电约 5 秒后重新接入，用户确认预览恢复。根因尚未确认，不能视作已修复；软件复位并不保证恢复。新缓冲方案仍需反复拍照、后台处理、返回取景测试。

## 功能

- 5MP 原图；标准／高／省空间三档照片质量，预览质量独立。
- 先保存原图、恢复取景；主菜单或相册空闲时逐张处理 SD 中的滤镜队列，最多 32 项。返回取景会取消本次处理并保留任务。
- 柯达参考 LUT、其他胶片近似风格、四色 Game Boy。Game Boy 基础构图为 128×112，保留两侧裁切。
- 变焦、白平衡、曝光补偿、画幅裁切、九宫格、自拍倒计时、全屏取景和快门提示音。
- Q 整屏模式卡片；波轮选择和确认。图库每页 8 张、波轮翻整页，删除时确认并清理同组原图、成片和任务。
- 音乐播放、录音、录像、Wi-Fi 设置；浏览器相册下载、USB 串口只读文件访问。

曝光补偿是传感器档位，不代表可靠的快门秒数或光圈档。滤镜与实时预览不保证同时后台运行。相册已改为分段解码，实机响应时间仍需验收。

详见 [V2.9.1 操作与限制](docs/mode-gallery-v2.9.1.md) 和 [后台处理设计](docs/background-v2.9.0.md)。后者的摄像头释放／重新初始化方案已被 V2.9.1 帧缓冲借用方案替代。

## 操作

| 场景 | 操作 |
| --- | --- |
| Camera | Enter 拍照；V 切换取景布局；F 切风格；`-` / `=` 变焦 |
| 模式卡片 | Q 打开；波轮或方向键选择；Enter / 波轮按下进入调整、确认 |
| 参数与构图 | S 打开参数；G 九宫格；M 画幅；T 2 秒／10 秒自拍 |
| Gallery | 波轮翻页；键盘逐张选择；Enter 查看；D / Backspace 删除确认 |
| 删除确认 | Enter 确认；Q 或反引号取消；会删除同组原图、成片、参数和任务 |
| Files | Enter 开关下载热点；关闭热点时提供 USB 只读文件服务 |
| 返回 | 左上角反引号键 |

## 文件传输

进入 Files 并开启热点，手机或电脑连接屏幕上的 `PocketCamera` Wi-Fi，浏览器打开 `http://192.168.4.1`。网页无需再次输入用户名和密码，热点密码仍需输入。热点服务开启期间暂停拍摄和后台滤镜。

USB 读取：ADV 保持 Files 页面，关闭热点，安装 Python 与 `pyserial`，以实际串口替换 `COMx`：

```powershell
python tools/usb_files.py --port COMx list /DCIM
python tools/usb_files.py --port COMx get /DCIM/PHOTO_FX.jpg ./PHOTO_FX.jpg
```

USB 模式不会在资源管理器中挂载磁盘，也不能写卡或删除文件。

相机与 ADV 的默认连接参数在 `shared/wifi_config.h` 中，两端必须一致。相机 AP 默认密码 `PocketCam-2026` 和 API key 是公开的固件默认值，不是每台设备独立生成的秘密；照片下载热点密码首次生成后保存，后续开关热点和重启均复用，密码显示在 Files 页面。

## 构建（Windows / PowerShell）

安装 Git、Python 后，在项目根目录运行：

```powershell
.\build.ps1 -InstallTools -Target all
```

PlatformIO、平台及依赖版本在脚本和 `platformio.ini` 中指定。下载的工具存放在 `.tools`、`.platformio` 和 `.pio`，不纳入 Git。源码及第三方 LUT 原始资源已纳入仓库。

产物：

| 文件 | 用途 |
| --- | --- |
| `dist/PocketCamera-V2.9.1-ADV-app.bin` | ADV 应用，供 Launcher 安装或核实分区后升级 |
| `dist/cams3-5mp-v2.9.1-app.bin` | 相机应用，须先核对设备分区表 |
| `dist/cardputer-adv-v2.9.1.bin` / `dist/cams3-5mp-v2.9.1.bin` | 含启动与分区信息的整包，用于适配的首次安装 |

日常升级使用应用文件。不要把整包写到已有 Launcher 的 ADV，也不要用整包覆盖相机 NVS。ADV 应用地址随 Launcher 分区变化，不能照抄其他设备的地址；本项目相机分区配置的应用起点为 `0x10000`。先备份并核实目标分区、容量，再安装。

## 测试与打包

完成构建后，可安装主机测试依赖并执行现有测试：

```powershell
python -m pip install --target .tools ziglang==0.16.0 Pillow pyserial
$env:PYTHONPATH="$PWD/.tools"
$env:PYTHONUTF8='1'
New-Item -ItemType Directory -Force .cache | Out-Null
.\tests\run_tests.ps1
Get-ChildItem tests/*test.py | ForEach-Object {
    python $_.FullName
    if ($LASTEXITCODE -ne 0) { throw "Test failed: $($_.Name)" }
}
python tools/package_release.py
```

主机测试覆盖协议、文件提交、队列、图库交互、滤镜、内存边界等；不能替代相机实拍或 FPS 测量。最近修改后的 38 个 Python 测试均分别通过，两端构建成功；尚未完成 30 张连续实拍与五次同条件性能对照。

Git 跟踪源码、测试、文档和必要资源；`dist/` 产物适合单独作为 GitHub Release 附件。本机工具、设备备份、日志及绑定开发设备的烧录脚本均排除。

## 许可证

应用与共享代码使用 GPL-3.0-or-later；厂商驱动和 LUT 保留各自许可证与署名。参见 [LICENSE](LICENSE)、[THIRD_PARTY.md](THIRD_PARTY.md) 和 [LUT 来源](third_party/film_luts/ATTRIBUTION.md)。胶片名称用于描述参考风格，不代表原厂算法或品牌授权。

**Music 更新：**磁带随身听界面、顺序／单曲／列表循环／随机播放、独立列表选曲与快进退，见[音乐操作说明](docs/music-v2.10.md)。
