# GitHub Actions 在线编译固件

仓库的 `CI and firmware build` 工作流会在 GitHub 提供的 Ubuntu Runner 上使用 PlatformIO 编译 ESP32-C3 固件。编译结果以 Artifact 形式保存，无需在本地安装 Arduino IDE 或 PlatformIO。

## 从网页手动编译

1. 将本仓库推送到自己的 GitHub 仓库，或在 GitHub 上 fork 本仓库。
2. 打开仓库的 **Actions** 页面，选择左侧的 **CI and firmware build**。
3. 点击 **Run workflow**，选择要编译的分支。
4. 可选填写 `firmware_version`。它必须是语义化版本，例如 `2.0.1`；该值会写入 `manifest.json`，供设备 OTA 比较版本。
5. 点击 **Run workflow**，等待 `firmware` 任务完成。
6. 打开该次运行，在页面底部 **Artifacts** 下载 `vibeye-esp32-c3-supermini` 压缩包并解压。

提交或合并会改动 `hardware/`、Python 服务、测试、构建脚本或此工作流的分支/拉取请求，也会自动运行该工作流。

## 构建产物

下载的 Artifact 包含以下文件：

| 文件 | 用途 |
|---|---|
| `firmware.bin` | 应用固件；用于 OTA，或配合其他镜像进行串口烧录。 |
| `bootloader.bin` | ESP32 启动加载程序，完整串口烧录时需要。 |
| `partitions.bin` | 分区表，完整串口烧录时需要。 |
| `manifest.json` | OTA 描述文件，含版本、目标板、大小和 `firmware.bin` 的 SHA-256。 |

Artifact 默认保留 30 天。GitHub Actions 只负责生成文件，不会自动发布固件或把文件部署到可供设备访问的 URL。

## 串口烧录

最简单的方式仍是在本地检出仓库后连接开发板，并在 `hardware/` 目录执行：

```bash
pio run -t upload
```

若只下载了在线构建产物，则使用 `esptool` 时必须按你的 ESP32-C3 板卡和 Flash 大小确认地址、端口与波特率。对于当前 PlatformIO 配置，常见布局为：

```bash
esptool.py --chip esp32c3 --port /dev/ttyACM0 --baud 460800 write_flash -z \
  0x0 bootloader.bin \
  0x8000 partitions.bin \
  0x10000 firmware.bin
```

Windows 的串口通常是 `COMx`；macOS 常见为 `/dev/cu.usbmodem*` 或 `/dev/cu.usbserial-*`。烧录前请确认实际端口。更多接线、配网和本地构建信息见 [硬件说明](../hardware/README.md)。

## OTA 使用

将 `firmware.bin` 和 `manifest.json` 上传到设备能通过 HTTPS 访问的稳定地址，并编辑 `manifest.json` 的 `url` 字段为 `firmware.bin` 的完整 HTTPS URL。随后在设备 captive portal 中配置该 manifest URL。

工作流仅生成 `url` 为 `firmware.bin` 的模板 manifest，因为仓库并不知道你的实际发布域名。设备只接受比当前固件更高的语义化版本，且会验证目标板、文件大小和 SHA-256；每次 OTA 发布应递增 `firmware_version`。
