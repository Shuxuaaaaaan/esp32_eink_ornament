# ESP32 2.9 寸墨水屏桌面摆件

本项目由Gemini 4 Hydrogen全程完成，耗时半小时，我只负责拍板子的照片和在烧录的时候用镊子捅引脚。AI真是好用的有点可怕了。。。

> 一款对成品「ESP32 可编程墨水屏驱动板」进行全盘硬件逆向、备份原厂固件并从零重构的多功能桌面墨水屏摆件固件。支持 **7 个高频桌面功能页**、**网页实时预览与图片抖动推图**、**Captive Portal 多 Wi-Fi 自动切换**、**双模式无线 OTA 升级** 与 **180° 屏幕倒置自适应**。

<p align="center">
  <img src="docs/images/ui_all_pages.png" alt="7 页实机运行渲染总览" width="92%" />
</p>
<p align="center">
  <em>实机帧缓冲直出：天气时钟 · 极简看板 · 番茄专注 · 待办清单 · 自定义 Logo/BMP 相框 · 电子木鱼闹钟 · 系统诊断</em>
</p>

---

## 核心特性

- **7 大实用桌面页面**（三向拨轮快速切换）：
  1. **天气时钟**：42px 粗体数字时钟、日期星期、待办/番茄数提示，右侧集成 Open-Meteo / 中国气象局实时温度、高低气温、天气图标与 `AHT20` 室内温湿度及舒适度评价。
  2. **极简看板**：自定义顶部角标 + 大号时钟 + 室内外微信息 + 极简外框桌面格言牌，适合办公桌长期常亮。
  3. **番茄专注**：可视化倒计时进度条、专注/休息自动流转与今日完成统计（支持网页与拨轮启停/暂停）。
  4. **待办清单**：最多 8 条桌面待办，支持拨轮上下滚动选中、短按勾选完成、网页端实时增删清理。
  5. **图文相框**：Web 控制台直接上传任意图片并由浏览器完成 **296×128 Floyd-Steinberg 误差扩散抖动**推送至 `LittleFS`；也支持插 TF 卡读取根目录 1-bit BMP 图片并按键轮播。
  6. **木鱼 · 闹钟**：实体按键敲击积攒“功德 +1”波纹计数；集成 3 组独立闹钟与整点报时管理。
  7. **系统诊断**：实时监测 `AHT20` 温湿度、锂电池电压/百分比、USB 供电与充电状态、拨轮实时电平、TF 卡容量、Wi-Fi RSSI/IP 及堆内存。
- **内置响应式 Web 控制台**（`http://<设备IP>` 或 `http://eink.local`）：
  - 实时像素级预览墨水屏画布，远程切页、黑白主题反色、**180° 旋转**、全刷去残影、蜂鸣器测试与在线重启。
  - 无可用 Wi-Fi 时自动拉起 **`EinkOrnament-Setup`**（密码 `12345678`）Captive Portal 配网热点（`192.168.4.1`），支持扫描保存最多 8 组 Wi-Fi 并按信号强度择优连接。
- **双模式无线 OTA + 串口调试**：
  - 支持网页直接上传 `.bin`（`/api/ota`）及 `ArduinoOTA` 无线升级，**仅首次刷机需短接 `IO0`**。
  - USB 串口（`115200`）内置 `STATUS`、`WIFI <ssid>|<pass>`、`PAGE <n>`、`KEY UP|DOWN|OK|LONG`、`REBOOT` 指令。
- **安静不扰民的声效与护屏刷新策略**：
  - 默认静默关闭蜂鸣器，即使开启也采用 **~2.7% 低占空比 PWM** 柔和发声，并提供夜间免打扰时段；切页/关菜单全刷清残影，平时局刷省电快速。

<p align="center">
  <img src="docs/images/ui_dashboard.png" width="47%" alt="天气时钟页面" />
  &nbsp;
  <img src="docs/images/ui_minimal.png" width="47%" alt="极简看板页面" />
</p>

---

## 系统架构与交互流程

```mermaid
flowchart LR
  subgraph HW["硬件层 (ESP32-WROOM-32 / 4MB Flash)"]
    EPD["2.9寸墨水屏 296×128<br/>GxEPD2_290 (VSPI)"]
    DIAL["三向拨轮开关<br/>K1=IO39 / K3=IO34 / K2=IO35"]
    AHT["AHT20 温湿度<br/>I2C 0x38 (IO23/22)"]
    BUZ["MLT-8530 蜂鸣器<br/>LEDC PWM (IO21)"]
    SD["MicroSD 卡槽<br/>HSPI + IO27 电源控制"]
    PWR["电源监测<br/>ADC IO33 + 充电 IO26"]
  end

  subgraph FW["固件架构 (Arduino-ESP32 3.3.12 / PlatformIO)"]
    HAL["HalBoard HAL<br/>离屏画布 / 局刷与全刷 / 拨轮消抖 / 音序器"]
    UI["UiRenderer<br/>U8g2 GB2312 中文字库 / 7 页 + 快捷菜单"]
    NET["NetWeatherService<br/>多WiFi择优 / Captive AP / NTP / 气象后台任务"]
    WEB["WebConsole + Dual OTA<br/>REST API / 抖动推图 / /api/ota / ArduinoOTA"]
  end

  EPD <--> HAL
  DIAL --> HAL
  AHT --> HAL
  BUZ <-- HAL
  SD <--> HAL
  PWR --> HAL
  HAL --> UI
  NET --> UI
  WEB <--> HAL
  WEB <--> NET
```

### 物理三向拨轮操作说明

> 反向排查实测发现：PCB 拨轮下方丝印顺位为 `K1 — K3 — K2`，其中 **`K3 (IO34)` 才是物理中键下压**，`K1 (IO39)` 与 `K2 (IO35)` 为两侧拨动，且开启“屏幕旋转 180°”时固件会自动反转左右翻页与上下光标方向。

| 按键动作 | 默认页内（时钟 / 极简 / 木鱼 / 诊断） | 番茄专注页 | 待办清单 / 相框 | 快捷菜单模式（长按中键呼出） |
| :--- | :--- | :--- | :--- | :--- |
| **左拨 / 上拨** | 上一页 | 上一页 | 移动光标/切图，到首项切上一页 | 光标上移 |
| **右拨 / 下拨** | 下一页 | 下一页 | 移动光标/切图，到末项切下一页 | 光标下移 |
| **短按中键** | 页内动作（刷新传感器与天气 / 12·24h 切换 / 敲木鱼 / 全刷自检） | 开始 / 暂停 / 恢复 | 勾选完成待办 / 切换下一张 SD 图 | 确认执行选中项（含一键旋转 180°） |
| **长按中键** | 呼出快捷菜单 | 呼出快捷菜单 | 呼出快捷菜单 | 关闭快捷菜单并全刷 |

---

## 硬件逆向拆解与引脚定义

拆壳实拍主板丝印为 `ESP32可编程墨水屏驱动板`，主控为 `ESP32-WROOM-32`（`ESP32-D0WD-V3 rev v3.0`，4MB Flash，CH340C USB-C 串口桥），已焊接 `AHT20`、`MLT-8530` 蜂鸣器、TF 卡槽与电池充放电回路；`DS3231MZ` 与 `BMP280` 焊盘为空焊。完整探测日志与原厂反汇编笔记见 [docs/hardware_probe.md](docs/hardware_probe.md)。

<p align="center">
  <img src="docs/images/pcb_overview.jpg" width="32%" alt="PCB 背面总览" />
  <img src="docs/images/pcb_silkscreen.jpg" width="32%" alt="ESP32-WROOM-32 与传感器近照" />
  <img src="docs/images/pcb_boot_guide.png" width="32%" alt="IO0 下载模式短接示意图" />
</p>

| 模块 | 引脚分配 | 备注 |
| :--- | :--- | :--- |
| **2.9" 墨水屏 (`GxEPD2_290`)** | `BUSY=19`, `RST=18`, `DC=5`, `CS=17`, `CLK=16`, `MOSI=4` | `VSPI`，`128×296` 单色面板（`GDEH029A1` / SSD1608） |
| **三向拨轮开关** | `K1=39`(侧拨), `K3=34`(中键), `K2=35`(侧拨) | 仅输入引脚，板载下拉电阻（高电平有效） |
| **温湿度传感器 (`AHT20`)** | `SDA=23`, `SCL=22` | I2C 地址 `0x38` |
| **蜂鸣器 (`MLT-8530`)** | `IO21` | LEDC 硬件 PWM 驱动 |
| **TF 卡槽 (`HSPI`)** | `CS=14`, `MOSI=12`, `SCLK=13`, `MISO=15`, `PWR=27` | `IO27=LOW` 上电挂载 |
| **电池电压 / 充电检测** | `BAT_ADC=33`, `CHG_STAT=26` | `(raw * 7230) >> 12` mV，`IO26=LOW` 表示充电中 |

---

## 快速上手与编译烧录

### 1. 配置本地 Wi-Fi（可选）

若想烧录后直接联网，可复制模板创建本地配置文件（已被 `.gitignore` 忽略，不会上传仓库）：

```bash
cp firmware/include/secrets.example.h firmware/include/secrets.h
```

也可以留空不配置，首次开机会自动开启热点 `EinkOrnament-Setup`（密码 `12345678`），手机连接后访问 `http://192.168.4.1` 网页配网。

### 2. 编译与首次 USB 烧录

使用 [PlatformIO](https://platformio.org/) 在 `firmware/` 目录编译：

```bash
pio run -d firmware
```

由于该板 CH340C 仅连接了自动复位而未接入 `GPIO0` 自动拉低电路，**仅首次烧录**需参照上方右图用镊子将 `ESP32-WROOM-32` 右下角最底部 **`IO0`（#25 脚）与 `GND`（#15 脚或 Type-C 金属外壳）** 短接，再执行上传：

```bash
pio run -d firmware -t upload --upload-port COM3
```

### 3. 后续无线 OTA 升级

首次刷入本固件并联网后，**以后无需再拆壳或短接 `IO0`**：
- **网页 OTA**：打开 `http://<设备IP>` 底部“固件无线升级 (OTA)”，选择 `.pio/build/esp32_eink_ornament/firmware.bin` 上传即可。
- **命令行推送**：
  ```bash
  curl -F "firmware=@firmware/.pio/build/esp32_eink_ornament/firmware.bin" http://<设备IP>/api/ota
  ```

---

## 目录结构

```text
esp32_eink_ornament/
├── README.md
├── .gitignore
├── backup/                  # 原厂 4MB Flash 备份存放目录（.bin 已 gitignore）
├── docs/
│   ├── hardware_probe.md    # 拆壳探测、引脚验证与原厂二进制反汇编笔记
│   └── images/              # 实机画面、PCB 实拍与 IO0 烧录指引图
└── firmware/                # PlatformIO 固件工程（含双槽 OTA + LittleFS 分区表）
    ├── platformio.ini
    ├── partitions.csv
    ├── include/
    │   ├── app_types.h      # 全局状态、页面枚举与配置结构
    │   ├── board_pins.h     # 实测校验后的全板 GPIO 引脚定义
    │   ├── hal_board.h      # 硬件抽象接口
    │   ├── icons.h          # 28×28 / 12×12 / 36×32 位图图标资源
    │   ├── secrets.example.h
    │   ├── ui_renderer.h    # 7 页视图与快捷菜单渲染接口
    │   ├── weather_net.h    # 多 Wi-Fi / NTP / 气象后台任务接口
    │   ├── web_console.h    # WebServer 控制台接口
    │   └── web_ui_html.h    # 内嵌单页 Web 控制台与抖动推图前端
    └── src/
        ├── main.cpp         # 主状态机、拨轮事件、番茄/闹钟调度、串口 CLI
        ├── hal_board.cpp    # 墨水屏刷新、AHT20、拨轮防抖、低噪音 PWM 蜂鸣器
        ├── ui_renderer.cpp  # 7 页墨水屏界面渲染实现
        ├── weather_net.cpp  # 多 Wi-Fi 自动连接与双天气源解析
        └── web_console.cpp  # REST API、帧缓冲下载、Web OTA 实现
```

## 项目进度

1. [x] 确认串口手动进下载模式方案（短接 `IO0` ↔ `GND`）
2. [x] `esptool` 实测读取芯片信息（`ESP32-D0WD-V3 rev v3.0`, 4MB Flash）并完整备份原厂 4MB 固件
3. [x] PCB 丝印实拍 + 原厂固件反汇编核对全板引脚（含修正 `K1-K3-K2` 拨轮与中键定义）
4. [x] 搭建 PlatformIO 工程（双 OTA + LittleFS 分区）并实现全套墨水屏 UI、Web 控制台与双模式 OTA
5. [x] 完成实机 USB 烧录、无线 OTA 迭代、多页面截图与拨轮方向实测验证
