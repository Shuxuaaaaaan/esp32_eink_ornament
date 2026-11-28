# 硬件串口与下载模式探测记录

记录时间：2026-11-28

## 1. 串口与USB桥接芯片

- 端口：`COM3`
- 设备名：`USB-SERIAL CH340 (COM3)`
- 硬件ID：`USB\VID_1A86&PID_7523\8&13231EEE&0&1`（厂商`wch.cn`，驱动`CH341SER_A64`）
- 干扰端口区分：`COM9`（`USB\VID_0483&PID_5740\LCD001`，`LCD USB Serial`）为另一台已连接设备，与本墨水屏无关。

## 2. 串口启动日志（115200波特率）

通过`RTS`复位后，`COM3`可稳定读取到约584字节启动日志：

```text
ets Jul 29 2019 12:21:46

rst:0x1 (POWERON_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)
configsip: 0, SPIWP:0xee
clk_drv:0x00,q_drv:0x00,d_drv:0x00,cs0_drv:0x00,hd_drv:0x00,wp_drv:0x00
mode:DIO, clock div:1
load:0x3fff0030,len:360
load:0x40078000,len:14800
load:0x40080400,len:3604
entry 0x400805e8
当前LittleFS分区大小1044480
期望LittleFS分区大小1044480
无法打开天气文件，或天气不存在
当前CPU频率(MHz): 80
正在更新按键事件
[外设] 外设加载：0x0 -> 0x0，当前安装：0x3
Clear Screen
Value: 255
Initial Refresh: 1
Full Mode
0
```

注：`ets Jul 29 2019 12:21:46`与经典ESP32系列ROM特征相符，具体芯片型号、eFuse信息、MAC及Flash容量需进入下载模式后实测确认。

## 3. 下载模式测试结果

- 测试工具：`C:\Users\Shuxuan\.platformio\packages\tool-esptool\esptool.exe`（v5.4.0）
- 结果：执行`flash_id`时工具可触发芯片复位，但芯片始终以正常模式`boot:0x13`启动，报错：
  `Wrong boot mode detected (0x13)! The chip needs to be in download mode.`
- 补充测试：使用Python `pyserial`测试了多组`DTR`/`RTS`慢速复位时序以及Windows `SetCommState`同步翻转DTR/RTS，同样均复位进入`boot:0x13`。
- 结论：推测该主板CH340串口电路未接通自动拉低`GPIO0`的下载回路。

## 4. 本机现有开发工具状态

- `C:\Users\Shuxuan\.platformio`已缓存：`platforms\espressif32`、`framework-arduinoespressif32`、`framework-arduinoespressif32-esp32s3-libs`、`tool-esptool`、`toolchain-xtensa-esp-elf`、`toolchain-riscv32-esp`、`tool-mklittlefs`、`tool-mkspiffs`、`tool-mkfatfs`。
- 当前未在PATH及常见路径下检测到可执行的`pio.exe`、`arduino-cli`或`idf.py`。
- Python 3.12已安装`pyserial`。

## 5. 下一步操作提示

1. 确认左侧边缘白色侧按微动开关在正常运行时按压是否触发复位（与二进制中未读取第4个按键IO相互印证，大概率为 `RST/EN`）。
2. 为新建固件配置构建工具（建议补齐 `PlatformIO CLI` 并补齐 `framework-arduinoespressif32-esp32-libs`），编写最小硬件自检固件并首次烧录，实测点亮墨水屏与各外设后，再开始正式摆件功能开发。

## 6. 拆壳后PCB背面实拍与丝印确认

根据实拍PCB背面照与高清丝印图确认以下硬件信息：

- **板载丝印名称**：`ESP32可编程墨水屏驱动板`
- **主控模组**：`ESP32-WROOM-32`（`WiFi+BT SoC Inside`，`FCC ID: 2BCLP-ESP-32S`，`Certificate Number: HMT-2308001012C`）
- **墨水屏 24-pin FPC 引脚丝印**：
  - `BUSY -> IO19`
  - `RST -> IO18`
  - `DC -> IO5`
  - `CS -> IO17`
  - `CLK -> IO16`
  - `DIN -> IO4`
- **TF / MicroSD 卡槽引脚丝印**：
  - `SD CS -> IO14`
  - `SD MOSI -> IO12`
  - `SD SCLK -> IO13`
  - `SD MISO -> IO15`
- **拨轮与按键**：
  - 左上角三向拨轮丝印：`K1 -> IO39`、`K2 -> IO35`、`K3 -> IO34`
  - 左侧边缘（USB-C 上方）有 1 颗白色侧按微动开关（从背面走线去向模组 `EN` 附近，待按压实测最终确认）。
  - PCB背面未丝印独立的`BOOT`/`IO0`/`FLASH`焊盘或按键。
- **传感器与外设焊接情况**：
  - **已焊接**：`AHT20` 温湿度传感器、`MLT-8530` 贴片蜂鸣器（含`N1YDB`驱动管及`01D`电阻）、2-pin `BAT` 锂电池座（旁有一颗6脚芯片）、Type-C 接口及 16 脚 SOP 串口桥接芯片（无外部晶振，结合设备管理器信息应为`CH340C`）与 2 颗 SOT-23 三极管及`01C`(10kΩ)电阻。
  - **未焊接（空焊盘）**：`DS3231MZ`（RTC 时钟）、`BMP280`（气压/温度传感器）。
- **追加串口复位线测试（Windows `SetCommState` 直接保持测试）**：
  - `DTR=0, RTS=1` 可持续按住复位（无启动输出）；从 `(0,1)` 同步切到 `(1,0)` 并保持 0.6s 仍打印 `rst:0x1 (POWERON_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)`，证实需手动拉低 `IO0`（ESP32-WROOM-32 模组第 25 脚）进入下载模式。

## 7. 下载模式实测、整片Flash备份与原厂固件逆向确认

### 7.1 芯片、Flash与备份信息
通过短接 `ESP32-WROOM-32` 第 25 脚（`IO0`）至 `GND` 并使用 `esptool v5.4.0` 复位进入下载模式后实测确认：
- **芯片型号**：`ESP32-D0WD-V3 (revision v3.0)`（40MHz 晶振，双核 + Wi-Fi + BT）
- **MAC 地址**：`cc:db:a7:96:94:88`
- **SPI Flash**：Manufacturer `68` / Device `4016`，容量 **`4MB`**（`3.3V`）
- **原厂整片备份**：已导出至 `backup/stock_flash_4MB.bin`（`4,194,304` 字节）
  - `MD5`: `a77753d3aa5401ab78e9af72c1ba3b98`
  - `SHA256`: `cf06aee1d71cf0f2b7d80bc4111ac9cb61846d642dfad67d82986bb6fc064f9b`
  - 校验结果：分区表 MD5 匹配（`True`）、Bootloader `@0x1000` 与 App `@0x10000` 镜像校验和均为 `True`。

### 7.2 原厂分区表（`0x8000`）与框架信息
- 编译构建信息（`esp_app_desc_t` @ `0x10020`）：`Jan 27 2024 11:17:50`，ESP-IDF `v4.4.6-dirty`（Arduino-ESP32）
- 分区表布局：
  - `nvs`（`data/nvs`）：`0x009000`，大小 `0x005000`（20,480 字节）
  - `otadata`（`data/ota`）：`0x00e000`，大小 `0x002000`（8,192 字节）
  - `factory`（`app/factory`）：`0x010000`，大小 `0x2f0000`（3,080,192 字节）
  - `spiffs`（`data/spiffs`，实际挂载为 LittleFS）：`0x300000`，大小 `0x0ff000`（1,044,480 字节，与启动日志 `1044480` 一致）

### 7.3 从原厂二进制反汇编确认的完整硬件引脚映射
使用 `xtensa-esp32-elf-objdump.exe` 对原厂固件核心初始化函数与驱动代码进行反汇编核对，确认全板引脚如下：

| 模块/功能 | 引脚定义 | 原厂固件实现细节 / 备注 |
| :--- | :--- | :--- |
| **2.9寸墨水屏 (FPC)** | `BUSY=IO19`, `RST=IO18`, `DC=IO5`, `CS=IO17`, `CLK(SCK)=IO16`, `DIN(MOSI)=IO4`, `MISO=-1` | 原厂使用 `GxEPD2_290`（`128x296`，`0x0C: D7 D6 9D`、`0x2C: A8`、`0x3A: 1A`、`0x3B: 08`、`0x3C: 05`、`0x32` 30字节LUT、全刷 `0x22:0xC4`、局刷 `0x22:0x04`，对应 `GDEH029A1`/`SSD1608`/`IL3820` 家族；待新固件实际亮屏最终确认） |
| **三向拨轮按键** | `K1=IO39` (侧拨A), `K3=IO34` (中键下压), `K2=IO35` (侧拨B) | 均为 `INPUT`（仅输入脚）；板上丝印顺位为 `K1  K3  K2`，实机与原厂反汇编（`OneButton` `0x3ffc3dc8` 构造函数）联合证实 `IO34(K3)` 为物理中键确认，`IO39`/`IO35` 为左右拨动 |
| **I2C 传感器总线** | `SDA=IO23`, `SCL=IO22` | `Wire.begin(23, 22, 0)`；检测 `0x38`(`AHT20`, bit1)、`0x77`(`BMP280`, bit2)、`0x58`(`SGP30`, bit3)、`0x68`(`DS3231`, bit4)；实测仅焊接 `AHT20` |
| **蜂鸣器 (`MLT-8530`)** | `IO21` | `OUTPUT` 默认拉低；LEDC 通道 `0`，`ledcSetup(0, 48000, 10)` + `ledcAttachPin(21, 0)` |
| **TF / MicroSD 卡槽** | `CS=IO14`, `MOSI=IO12`, `SCLK=IO13`, `MISO=IO15` | `SPIClass::begin(13, 15, 12, -1)` + `SD.begin(14, spi, 4000000, "/sd", 5)` |
| **TF 卡电源控制 / 卡检测** | 供电使能 `IO27`；检测脚 `IO2` | `IO27` 为 `OUTPUT`，默认拉高 `1` 断电，挂载前拉低 `0` 供电；`IO2` 为 `INPUT_PULLUP`（低电平触发挂载，实板背面模组 `IO2` 未见走线，需实测插卡确认） |
| **电池 ADC 与 USB 检测** | `IO33` (`ADC1_CH5`) | `mV = (analogRead(33) * 7230) >> 12`；当电压换算超过约 `4401 mV` 时判定 `USB` 已插入 |
| **充电状态检测** | `IO26` | `INPUT`，低电平 `0` 表示正在充电，高电平 `1` 表示未充电 |
