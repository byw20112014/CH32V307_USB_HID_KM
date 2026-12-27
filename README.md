# CH32V307 USB HID 复合键鼠（键盘 + 鼠标）

基于 **CH32V307VCT6** 的 USBFS 复合 HID 设备：一块板子同时被电脑识别为 **HID 键盘** 和 **HID 鼠标**，用 4 个板载排针按键（KEY1~KEY4）直接演示打字、鼠标移动、左键单击、右键单击，Windows 10/11 免驱即插即用。

> 工程使用 MounRiver Studio 3 自带的 CH32V307VCT 模板创建，USB 协议栈移植自 WCH 官方 CH32V307 EVT 的 `USBFS/DEVICE/CompositeKM` 示例，按键处理与报告发送逻辑为本项目重写。

![系统框图](docs/fig_system.png)

## 1. 演示功能

| 按键 | 引脚 | 另一端 | 按下后的现象 |
| --- | --- | --- | --- |
| **KEY1** | PB12 | GND | 像键盘一样自动打出 `Hello CH32V307 HID!` 并回车（大写字母和 `!` 自动带 Shift） |
| **KEY2** | PB13 | GND | 鼠标指针向右→下→左→上各移动 100 px（画一个正方形并回到起点），约 0.75 s |
| **KEY3** | PB14 | GND | 鼠标左键单击（按下保持 80 ms 后释放） |
| **KEY4** | PB15 | GND | 鼠标右键单击（按下保持 80 ms 后释放） |

- 四个按键均使用 GPIOB 内部上拉，按下为低电平；软件 20 ms 消抖，只在“释放 → 按下”的瞬间触发一次，长按不会连发。
- 上电后等待 USB 枚举完成（`USBFS_DevEnumStatus == 1`）再响应按键；动作执行期间不重复响应。
- 每次按下只做一件事，方便在记事本、桌面、画图板里直观演示。

## 2. 硬件与接线

- 开发板：**CH32V307-R1-1v0**（CH32V307VCT6，96 MHz，256 KB Flash）
- 调试器：WCH-Link（仅用于下载/调试，**不负责 USB 数据传输**）
- USB 线：插开发板的 **Type-C（USBFS，PA11 / PA12）** 接口到电脑；不要插 WCH-Link 的 USB 口
- 按键：4 个轻触按键（或用杜邦线把排针短接到 GND），按下面方式接线：

| 按键 | 开发板排针 | 按键另一端 |
| --- | --- | --- |
| KEY1 | PB12 | GND |
| KEY2 | PB13 | GND |
| KEY3 | PB14 | GND |
| KEY4 | PB15 | GND |

> 小提示：如果板上的 USR 按键带跳线帽选择 IO，可把 USR 键跳到 PB12 当 KEY1；其余三个按键用外接轻触按键或杜邦线短接对应排针到 GND 即可。所有按键都不需要外部上拉电阻。

## 3. 仓库结构

```
CH32V307_USB_HID_KM/
├── README.md
├── CH32V307_USB_HID/              # 可直接用 MounRiver Studio 3 打开的完整工程
│   ├── .project / .cproject / .template / .launch / .wvproj
│   ├── Core/  Debug/  Ld/  Startup/  Peripheral/   # MRS 3 CH32V307VCT 模板自带
│   └── User/
│       ├── main.c                   # 初始化 + 主循环（扫描按键、分发动作）
│       ├── usbd_km_app.c            # 按键消抖、ASCII→HID、键盘/鼠标报告发送
│       ├── usbd_composite_km.h      # 引脚、事件位、接口声明
│       ├── usbd_desc.c / .h         # 复合设备描述符与 HID 报告描述符（已改产品名）
│       ├── ch32v30x_usbfs_device.c/.h  # WCH 官方 USBFS 设备驱动（未改动）
│       ├── system_ch32v30x.c        # 系统时钟 96 MHz
│       └── ch32v30x_it.c / .h、ch32v30x_conf.h
├── firmware/
│   ├── CH32V307_USB_HID.hex         # 编译生成的 Intel HEX，可直接烧录
│   ├── CH32V307_USB_HID.elf         # 带调试符号的 ELF
│   └── build_log.txt                # 本次全量重编译日志
└── docs/                            # 框图、流程图、报告格式图（README 引用）
```

## 4. 在 MounRiver Studio 3 中编译与下载

1. 打开 MounRiver Studio 3 → `File → Open Project`（或导入已有工程），选择 `CH32V307_USB_HID` 目录。
2. 工程已包含 `obj/makefile` 等 MRS 生成的构建脚本；直接点击工具栏 **Build**（或按快捷键编译）即可，目标为 `CH32V307_USB_HID.elf` 并自动生成 `.hex`、`.lst`、`.siz`。
3. 用 WCH-Link 连接开发板 SWD 口，点击 **Download** 把 `firmware/CH32V307_USB_HID.hex`（或刚编译出的 hex）烧录到芯片。
4. 拔掉 WCH-Link 的 USB（或者保留供电也可以），用数据线把开发板 **Type-C（USBFS）** 接到电脑。

本次生成环境使用的工具链（MRS 3 自带）：

- `riscv-none-embed-gcc (xPack GNU RISC-V Embedded GCC) 8.2.0`
- `GNU Make 4.2.1`
- 编译选项：`-march=rv32imacxw -mabi=ilp32 -Os -g -std=gnu99`
- 全量重编译结果：`text = 5736 B，data = 24 B，bss = 2292 B`，**0 warning / 0 error**

## 5. 上板验证步骤

1. 电脑设备管理器 → “人体学输入设备”下应出现 **“键盘”** 和 **“鼠标”** 两个 HID 设备；或“通用串行总线设备”里出现 `CH32V307 HID KM`（VID `1A86` / PID `FE00`）。
2. 打开 **记事本**，点击编辑区让光标闪烁：
   - 按一下 **KEY1** → 自动输入 `Hello CH32V307 HID!` 并换行；再按一次再打一行。
3. 把鼠标指针停在桌面空白处，记下位置：
   - 按一下 **KEY2** → 指针画出 100 px 正方形（右→下→左→上）回到原点。
4. 打开画图或浏览器窗口：
   - 按一下 **KEY3** → 当前指针位置触发一次左键单击。
   - 按一下 **KEY4** → 当前指针位置弹出右键菜单（如桌面右键菜单）。
5. 观察 LED/万用表不是必须的；整个演示只需要电脑自带的 HID 驱动。

> 说明：本仓库的固件由 MounRiver Studio 3 自带工具链编译生成并通过 ELF 符号/描述符核对，**尚未在实体开发板上烧录实测**（生成环境无法访问实体板卡）。如烧录后现象与上表不同，请按第 7 节排查。

## 6. 实现要点

![主程序流程图](docs/fig_flow.png)

### 6.1 USB 复合设备

- `usbd_desc.c` 中配置描述符声明了 1 个 Configuration、2 个 Interface：
  - Interface 0：HID 键盘（Boot 键盘，EP1 IN 中断端点，8 字节输入报告 + 1 字节 LED 输出报告），报告描述符 62 字节（`KeyRepDesc`）
  - Interface 1：HID 鼠标（EP2 IN 中断端点，4 字节输入报告），报告描述符 52 字节（`MouseRepDesc`）
- 设备描述符：`VID = 0x1A86`、`PID = 0xFE00`、`bcdUSB = 2.00`、产品字符串已改为 **`CH32V307 HID KM`**（`usbd_desc.c` 的 `MyProdInfo`，长度 `0x20`）。
- `ch32v30x_usbfs_device.c/.h` 直接来自 WCH 官方 `EVT/EXAM/USB/USBFS/DEVICE/CompositeKM`，未修改；`usbd_desc.c` 只改了产品字符串，其余描述符保持不变。

![HID 报告格式](docs/fig_report.png)

### 6.2 按键扫描（`usbd_km_app.c` → `KM_KeyScan`）

- 主循环每 1 ms 调用一次；一次读取 `GPIOB->INDR` 的 bit12~bit15，取反得到“按下位”。
- 每个按键独立维护 20 ms 计数：原始电平与稳定状态不同且连续 20 次（20 ms）一致才翻转稳定状态；翻转方向为“释放 → 按下”时输出事件位 `bit0~bit3`。
- 事件位定义：`KEY1_EVENT=0x01`、`KEY2_EVENT=0x02`、`KEY3_EVENT=0x04`、`KEY4_EVENT=0x08`。

### 6.3 键盘发送（`USBD_KB_SendString` / `USBD_KB_SendKey`）

- 内部维护 ASCII → HID Usage 映射：`a~z → 0x04~0x1D`、`1~9 → 0x1E~0x26`、`0 → 0x27`、空格 `0x2C`、回车 `0x28`；大写字母与 `! @ # $ % ^ & * ( ) _ + { } | : " ~ < > ?` 自动在 Byte0 置 `0x02`（Left Shift）。
- 每个字符通过 EP1 IN 发两次 8 字节报告：按下报告 `{modifier, 0x00, keycode, 0, 0, 0, 0, 0}` → 15 ms → 全 0 释放报告 → 12 ms；发送前轮询 `USBFS_Endp_DataUp(...) == READY`，最多等 200 ms，避免端点忙时丢报告或死等。
- `KEY1_DEMO_TEXT` 定义为 `"Hello CH32V307 HID!\n"`，`\r`、`\n` 都映射为回车键码 `0x28`。

### 6.4 鼠标发送（`USBD_MS_Send` / `USBD_MS_DemoMove` / `USBD_MS_Click`）

- 4 字节报告 `{buttons, x, y, wheel}` 经 EP2 IN 发送，`x/y` 为 `int8_t` 相对位移（-127~127）。
- KEY2：右、下、左、上各 10 步 × 10 px，每步间隔 15 ms，共 40 次报告；最后补发一次全 0 报告。
- KEY3/KEY4：先发 `0x01`（左键）或 `0x02`（右键）→ 保持 80 ms → 发 `0x00` 释放；不按键时不占端点。

### 6.5 与官方 CompositeKM 示例的差异

| 项目 | 官方 CompositeKM | 本项目 |
| --- | --- | --- |
| 键盘按键 | PB12~PB15 分别模拟 W/A/S/D 单键 | 只在 KEY1 触发，自动打一串字符并回车 |
| 鼠标按键 | PA4~PA7 模拟上/下/左/右移动 | KEY2 自动画 100 px 正方形；KEY3/KEY4 左右键单击 |
| 串口调试/TIM3 定时 | 使用 USART2 打印、TIM3 计时 | 全部移除，改用 `Delay_Ms()` 阻塞延时，代码更短 |
| 低功耗 STOP | `MCU_Sleep_Wakeup_Operate` 进入 STOP | 保留空函数，不进 STOP；主机唤醒总线后控制器自动恢复 |
| LED 指示 | 有 | 无（板上 LED 引脚不占用，避免与 SWD/排针冲突） |

## 7. 常见问题排查

| 现象 | 可能原因与处理 |
| --- | --- |
| 设备管理器完全没反应 | ① 插错口：要插板上的 **Type-C（PA11/PA12，USBFS）**，不是 WCH-Link 的 USB；② 用了只能充电的 Type-C 线；③ 没烧录成功，重新用 WCH-Link 下载 `firmware/CH32V307_USB_HID.hex` 并复位。 |
| 只识别到键盘或只识别到鼠标 | 描述符被改坏。恢复 `usbd_desc.c` 与 `usbd_desc.h` 原版（本仓库版本已核对：配置描述符 2 个接口、报告描述符 62/52 字节）。 |
| 识别成“未知 USB 设备（设备描述符请求失败）” | USBFS 时钟未就绪或焊接/接线问题：确认工程为 CH32V307VCT6 模板（`CH32V30x_D8C`、HSE 8 MHz、系统时钟 96 MHz，USBFS 48 MHz）。 |
| KEY1 打出来是乱码/大小写不对 | 输入法切到英文、Caps Lock 关闭；本固件按美式键盘布局发送键码。中文输入法下会触发候选词，属正常现象。 |
| KEY1 没反应 | 按键应接在 PB12 与 GND 之间；先确认枚举完成（`USBFS_DevEnumStatus`）；用万用表确认按下时 PB12 对 GND 电压接近 0 V。 |
| KEY2 鼠标只动一下或不动 | 主机端鼠标设置速度/指针主题会影响视觉幅度；确认 KEY2 接 PB13；确认发送间隔未被其他中断长时间占用。 |
| KEY3/KEY4 点击无效 | 在管理员权限运行的窗口（任务管理器、UAC 界面）里普通 HID 鼠标无法点击，这是 Windows 安全限制；在桌面、记事本、画图里测试。 |
| 把按键一端误接 3.3V | 不要接 3.3V；按键另一端只接 GND。 |

## 8. 已知限制与可扩展方向

- 仅支持基础 ASCII 可见字符与回车/制表/退格；不支持中文、组合键（Ctrl/Alt/Win）与多媒体键。
- 键盘为 Boot 协议 6 键无冲（NKRO 未实现），鼠标为相对位移模式（无绝对坐标/触控板模式）。
- 低功耗 STOP 与远程唤醒未启用，主机休眠时设备保持挂起等待总线恢复。
- 可扩展：KEY2 改成圆圈/波浪轨迹、增加滚轮 `wheel`、增加 Caps Lock LED 指示（`KB_LED_Cur_Status` 已保存主机下发的 LED 状态）、用 PA4~PA7 增加第二组按键等。

## 9. 参考资料

- WCH 官方 CH32V307 EVT 仓库（`EVT/EXAM/USB/USBFS/DEVICE/CompositeKM`）：<https://github.com/openwch/ch32v307>
- 工程基于 MounRiver Studio 3 自带的 `CH32V307VCT` 模板（SDK `CH32V307VCT.zip`）。

## 10. 许可与致谢

USBFS 设备库与描述符来自南京沁恒微电子（WCH）官方示例，遵循其原始版权声明；应用层代码可自由用于学习与课程实验。