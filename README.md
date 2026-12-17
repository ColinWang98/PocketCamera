# PocketCamera V2.10.0-rc2

**简体中文** | [English](README.en.md)

把 **M5Stack Cardputer ADV** 变成一台带键盘和波轮的随身相机。通过 Wi-Fi 连接 **Unit CamS3-5MP（U174-B / PY260）**，用 ADV 取景、拍照、挑片，也可以录音、录像和听歌。

![磁带播放器](docs/previews/music-tape.png) ![播放列表](docs/previews/music-list.png)

*播放器界面预览由主机渲染，设备字体略有不同。*

**固件搭配**　ADV 使用 `V2.10.0-rc2`，CamS3 沿用 `V2.10.0-rc1`。rc2 只更新了 ADV 的音乐功能。ADV 启动画面仍显示 rc1，可在 Music 中按 L 确认是否有新版播放列表。

## 从拍摄到成片

1. 在 ADV 插入 FAT32 格式的 microSD 卡，给相机供电。相机无需插卡。可选的 Unit Scroll 支持直连或通过 PaHub 3 号口连接。
2. 进入 **Camera** 等待取景。按 **Q** 打开模式卡片，选择滤镜、画质、曝光补偿、白平衡或画幅，按 **Enter** 确认。回到取景后按 **Enter** 拍摄。
3. 拍摄数据存到卡上后即可继续取景。回到 **Home** 或 **Gallery**，设备会按拍摄时的设置逐张处理，最多排队 32 张。浏览相册不会打断处理，重新进入 Camera 会保留任务供下次重试。
4. 新任务在成片通过长度和 CRC 校验、保存文件和完成记录后自动删除临时原图。处理失败会保留原图。无需滤镜、裁切或变焦的照片直接保存原 JPEG。

**拍摄选项**　5MP 拍摄支持标准、高、省空间三档画质，预览画质独立。支持全屏取景、九宫格、自拍倒计时和快门声。曝光补偿按传感器档位调节，不能指定快门秒数或光圈。

**风格**　可选柯达参考 LUT、富士风格 `F-Sup400` 和 `F-Acros`、理光 GR 风格 `G-Pos2` 和 `G-Neg2`。Game Boy 多色风格保留 128×112 构图，左右两侧会裁切，再放大输出。[查看预设来源](third_party/film_luts/ATTRIBUTION.md)

## 常用操作

| 页面 | 按键与波轮 |
| --- | --- |
| Camera | F 切换风格，V 切换取景布局，`-` / `=` 变焦，S 打开参数 |
| 构图 | G 九宫格，M 画幅，T 切换 2 秒／10 秒自拍 |
| Gallery | 每页 8 张，最多载入 200 项。波轮翻页，方向键逐张选择，Enter 查看 |
| 跨页多选 | B 进入或退出，空格 / Enter / 按下波轮勾选，A 全选或取消本页 |
| 删除 | D / Backspace 查看待删数量，Enter 确认，Q 取消。执行中 Q 暂停剩余操作，R 继续 |
| 清理旧原图 | C 预检可清理数量和空间，Enter 确认。只清理完成记录可靠且成片校验通过的原图 |
| Music | L 切换磁带和列表，M 切换顺序、单曲循环、列表循环、随机 |
| 播放控制 | Enter / 空格 / 按下波轮播放或暂停，转动调音量，N / P 下一首或上一首，`[` / `]` 快退或快进约 5%，X 停止 |
| 返回 | 左上角反引号键。退出 Music 会停止播放 |

**删除前请核对数量。** 删除一次拍摄会连同原图、成片、参数和任务一起移除，已删文件无法恢复。重启会继续执行已确认的删除清单。相册会分段解码并缓存缩略图。[相册与后台队列指南](docs/queue-gallery-v2.10.md)

把 MP3 或 PCM WAV 放入卡上的 `/Music`，最多载入 200 首。浏览列表时按 Enter 才切歌。中文文件名可能显示不全，MP3 定位为近似值。[音乐操作指南](docs/music-v2.10.md)

## 文件传输

进入 Files 按 Enter 开启热点，手机或电脑连接屏幕上的 `PocketCamera` Wi-Fi，浏览器打开 `http://192.168.4.1`。网页无需再次输入用户名和密码，热点密码仍需输入。热点服务开启期间暂停拍摄和后台滤镜。

通过 USB 读取时，请让 ADV 停留在 Files 页面并关闭热点。在电脑上安装 Python 和 `pyserial`，将下方的 `COMx` 替换为实际串口。

```powershell
python tools/usb_files.py --port COMx list /DCIM
python tools/usb_files.py --port COMx get /DCIM/PHOTO_FX.jpg ./PHOTO_FX.jpg
```

USB 模式不会在资源管理器中挂载磁盘，也不能写卡或删除文件。

相机与 ADV 的默认连接参数在 `shared/wifi_config.h` 中，两端必须一致。相机 AP 默认密码 `PocketCam-2026` 和 API key 是公开的固件默认值，不是每台设备独立生成的秘密。照片下载热点密码首次生成后保存，后续开关热点和重启均复用，密码显示在 Files 页面。

## 构建（Windows / PowerShell）

安装 Git 和 Python 后，在项目根目录运行以下命令。

```powershell
.\build.ps1 -InstallTools -Target all
```

PlatformIO、平台及依赖版本在脚本和 `platformio.ini` 中指定。下载的工具存放在 `.tools`、`.platformio` 和 `.pio`，不纳入 Git。源码及第三方 LUT 原始资源已纳入仓库。

| 文件 | 用途 |
| --- | --- |
| `dist/PocketCamera-V2.10.0-rc2-ADV-app.bin` | ADV 应用，供 Launcher 安装或核实分区后升级 |
| `dist/cams3-5mp-v2.10.0-rc1-app.bin` | 相机应用，须先核对设备分区表 |
| `dist/cardputer-adv-v2.10.0-rc2.bin` / `dist/cams3-5mp-v2.10.0-rc1.bin` | 含启动与分区信息的整包，用于适配的首次安装 |

日常升级使用应用文件。不要把整包写到已有 Launcher 的 ADV，也不要用整包覆盖相机 NVS。ADV 应用地址随 Launcher 分区变化，不能照抄其他设备的地址。本项目相机分区配置的应用起点为 `0x10000`。先备份并核实目标分区、容量，再安装。

## 验证与已知问题

两端应用均已安装并校验。实测一张 K-P400、3:2 照片，成片为 2592×1728，文件校验通过，临时原图已清理。ADV 音乐播放与操作已实机确认，播放时偶发咔嗒声的原因仍待排查。

SD 写入偶尔会造成界面停顿。如果相机软件重启后预览报 HTTP 500，日志出现 `Resolution warm-up failed`，可尝试将相机所有供电断开 5 秒再接回。该方法曾恢复预览，仍可能复发。30 张连续拍摄和五次同条件性能对照尚未完成。

构建两端固件后，在 Windows 项目根目录运行主机回归测试。

```powershell
python -m pip install --target .tools ziglang==0.16.0 Pillow pyserial imageio-ffmpeg
$env:PYTHONPATH="$PWD/.tools"
$env:PYTHONUTF8='1'
python tools/verify_queue_gallery.py
```

[相册验证记录](docs/validation-queue-gallery-2026-10-29.md) · [音乐验证记录](docs/validation-music-2026-10-29.md)

## 许可

应用与共享代码采用 **GPL-3.0-or-later**。十款柯达与富士参考 LUT 采用 **CC BY-SA 4.0**。厂商驱动保留各自许可。胶片名称用于描述独立模拟的风格，无原厂授权或背书。详见 [LICENSE](LICENSE)、[第三方声明](THIRD_PARTY.md) 和 [LUT 署名](third_party/film_luts/ATTRIBUTION.md)。
