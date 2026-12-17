# PocketCamera 烧录指南

[English](flashing.en.md) · [返回首页](../README.md) · [下载 v2.10.0-rc2 固件](https://github.com/ColinWang98/PocketCamera/releases/tag/v2.10.0-rc2)

拍照需要两台设备各运行一份固件。建议先刷相机，再刷 ADV。每次只接一台到电脑，避免选错端口。已运行配套 rc1 的相机无需重刷。

## 1. 在 Release 的 Assets 中选文件

| 设备与用途 | 文件 |
| --- | --- |
| Cardputer ADV，独占安装 | `cardputer-adv-v2.10.0-rc2.bin` |
| Cardputer ADV，保留 Launcher | `PocketCamera-V2.10.0-rc2-ADV-app.bin` |
| Unit CamS3 5MP（U174-B / PY260），首次安装 | `cams3-5mp-v2.10.0-rc1.bin` |
| 相机已有本项目分区，仅升级应用 | `cams3-5mp-v2.10.0-rc1-app.bin` |

**先备份。** 整包从 `0x0` 写入，覆盖启动程序、分区表和配置区。ADV 使用整包会失去原有 Launcher 和多应用布局。需要保留 Launcher、EMBER 等应用时，ADV 只走第 4 节的 SD 路线。相机整包也会替换原厂固件。仅支持表中型号，2MP 版不适用。

每台设备只选一个文件。下载同页的 `SHA256SUMS.txt`，用 PowerShell 的 `Get-FileHash .\文件名.bin -Algorithm SHA256` 与同名条目比对。GitHub 自动生成的 Source code 压缩包用于构建，不能直接烧录。

## 2. 相机如何进入下载模式

1. 确认是 **Unit CamS3 5MP**。如果相机当前固件能通过 USB 自动进入下载模式，可先用随附的 Grove2USB-C 转接头和 USB 数据线尝试连接。
2. 首刷或无法自动连接时，断开所有供电。按[官方接线图](https://docs.m5stack.com/en/unit/Unit_CamS3-5MP)，在板上独立排针用跳线连接 **G0 与 GND**。唯一的四针 Grove 口留给 Grove2USB-C。看不清标记时先停止，不要在四针口短接。
3. 保持跳线接好，经转接头接电脑上电，查看新出现的串口。关闭占用该端口的串口监视器。按第 3 节写入相机文件。
4. 写入成功后断电、移除跳线，再正常上电。串口监视器设为 115200，可查看 `AP ready` 和 `PY260 ready`。

## 3. 写入整包，两种方式任选其一

**M5Burner**　仅当平台上有对应的 PocketCamera 条目时使用。核对硬件和版本，点击 Download → Burn，选择当前设备的 USB 端口并点击 Start。等待成功提示，再断电重启。若找不到匹配条目，使用下面的本地文件方式。GitHub 发布与 M5Burner 上架是分开的。

**本地 BIN**　在下载目录打开 PowerShell，安装与项目一致的 esptool。用实际串口替换示例中的 COM8 或 COM5。先用 `flash_id` 核对芯片为 ESP32-S3，相机为 16 MB、ADV 为 8 MB。端口会随设备和模式变化。需要整片备份时，在写入前执行 `python -m esptool --chip esp32s3 --port COM8 read_flash 0 all camera-backup.bin`，为 ADV 更换端口和文件名。备份可能包含私人配置，请妥善保管。

```powershell
python -m pip install esptool==4.9.0
python -m esptool --chip esp32s3 --port COM8 flash_id
```

相机首次安装时运行下方命令。若已核实设备分区表与 [camera_partitions.csv](../camera_partitions.csv) 一致且活动应用从 `0x10000` 开始，可将最后的地址与文件一起换为 `0x10000 cams3-5mp-v2.10.0-rc1-app.bin`。不确定分区时请勿猜测地址。

```powershell
python -m esptool --chip esp32s3 --port COM8 write_flash 0x0 cams3-5mp-v2.10.0-rc1.bin
```

**仅限愿意替换 ADV 原系统的用户。** 断开相机，ADV 开关拨到 OFF，按住 G0 接入 USB 数据线，上电后松开 G0。[官方进入下载模式说明](https://docs.m5stack.com/en/guide/cardputer_adv/restore_factory)。核对端口和容量后再执行写入，等待校验成功，拔线后拨到 ON。

```powershell
python -m esptool --chip esp32s3 --port COM5 flash_id
python -m esptool --chip esp32s3 --port COM5 write_flash 0x0 cardputer-adv-v2.10.0-rc2.bin
```

## 4. ADV 已有 Launcher，保留多应用

1. 把 `PocketCamera-V2.10.0-rc2-ADV-app.bin` 复制到 FAT32 microSD 卡，安全弹出并插入 ADV。
2. 进入 [Launcher](https://github.com/bmorcelli/Launcher/wiki) 的 SD 菜单，选择这个文件。确认目标为原 PocketCamera 槽或足够大的空闲应用槽。该文件为 1,242,016 字节。
3. 如果提示 Repartition、空间不足、格式化、文件无效或目标不明确，取消操作。不同 Launcher 版本对应用镜像支持不同。切勿用整包覆盖设备来绕过提示。
4. 安装成功后启动 PocketCamera。不要把应用版写到 `0x0`，也不要照搬别人的 ADV 偏移地址。

## 5. 验收与排错

- 卡插在 ADV，相机只需供电。进入 Camera，等待自动连接 `PocketCam-xxxxxx`，无需电脑切换 Wi-Fi。Files 的 `PocketCamera` 是另一个下载热点。
- 按 Enter 拍一张，回到 Home 或 Gallery 等待滤镜完成。音乐页按 L 可切换列表，ADV 的 rc2 启动画面仍显示 rc1。
- 无串口时检查数据线、转接头和下载模式。烧录后无预览时确认跳线已移除。若报 HTTP 500，尝试将相机完全断电 5 秒再上电，仍失败时查看串口日志。
- 两端应用已在开发设备上验证。整包做过静态校验，尚未在空白设备或通过 M5Burner 完成首次烧录验证。回退旧版前先完成待办或备份卡，旧版不识别新队列格式。
