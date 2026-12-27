# CH32V307 USB HID 复合键鼠（键盘 + 鼠标）

基于 **CH32V307VCT6** 的 USBFS 复合 HID 设备：一块板子同时被电脑识别为 **HID 键盘** 和 **HID 鼠标**，用 4 个接在 **PA0~PA3** 的按键直接演示「打一串字、鼠标右移、左键单击、右键单击」，Windows 10/11 免驱即插即用。

> 工程使用 MounRiver Studio 3 的 CH32V307VCT 模板创建，USBFS 设备协议栈来自 WCH 官方 CH32V307 EVT 的 `USBFS/DEVICE/CompositeKM` 例程；按键消抖、键盘字符串状态机、鼠标动作状态机、端点 idle 标志均为本项目按方案重写。

![系统框图](docs/fig_system.png)

## 1. 演示功能

| 按键 | 引脚 | 另一端 | 按下后的现象 |
| --- | --- | --- | --- |
| **KEY1** | PA0 | GND | 像键盘一样自动打出 `Hello CH32V307 HID!` 并回车（大写字母和 `!` 自动带 Shift） |
| **KEY2** | PA1 | GND | 鼠标向右移动 30 px，随后发一份全 0 报告回零 |
| **KEY3** | PA2 | GND | 鼠标左键单击（按下保持 60 ms 后释放） |
| **KEY4** | PA3 | GND | 鼠标右键单击（按下保持 60 ms 后释放） |

- PA0~PA3 均为内部上拉输入，按下为低电平；TIM2 每 10 ms 采样一次，连续 2 次一致（20 ms）才确认状态变化，只在「释放 → 按下」时触发一次，长按不连发。
- 上电后等待 USB 枚举完成（`USBFS_DevEnumStatus == 1`）才响应按键；动作执行期间不重复响应，来不及处理的按键事件直接丢弃（演示项目足够）。

## 2. 硬件与接线

- 开发板：**CH32V307-R1-1v0**（CH32V307VCT6，96 MHz，256 KB Flash）
- 调试器：WCH-Link（只用于下载/调试，**不负责 USB 数据传输**）
- USB 线：插开发板的 **Type-C（USBFS，PA11 / PA12）** 接口到电脑；不要插 WCH-Link 的 USB 口
- 按键：4 个轻触按键（或杜邦线短接到 GND），按下面方式接线，不需要外部上拉电阻：

| 按键 | 开发板排针 | 按键另一端 |
| --- | --- | --- |
| KEY1 | PA0 | GND |
| KEY2 | PA1 | GND |
| KEY3 | PA2 | GND |
| KEY4 | PA3 | GND |

## 3. 仓库结构

```
CH32V307_USB_HID_KM/
├── README.md
├── CH32V307_USB_HID/              # 可直接用 MounRiver Studio 3 打开的完整工程
│   ├── .project / .cproject / .template / .launch / .wvproj
│   ├── Core/  Debug/  Ld/  Startup/  Peripheral/   # MRS 3 CH32V307VCT 模板自带
│   └── User/
│       ├── main.c                   # 初始化 + 主循环（每约 1 ms 调 KM_App_Task）
│       ├── usbd_km_app.c            # TIM2 10 ms 按键采样、键盘/鼠标状态机、报告发送
│       ├── usbd_composite_km.h      # 引脚、事件位、idle 标志、接口声明
│       ├── usbd_desc.c / .h         # 复合设备描述符与 HID 报告描述符（产品名已改）
│       ├── ch32v30x_usbfs_device.c/.h  # WCH 官方 USBFS 设备驱动，仅加了两处 idle 标志
│       ├── ch32v30x_it.c            # 增加了 TIM2_IRQHandler
│       ├── system_ch32v30x.c        # 系统时钟 96 MHz
│       └── ch32v30x_it.h、ch32v30x_conf.h
├── firmware/
│   ├── CH32V307_USB_HID.hex         # 编译生成的 Intel HEX，可直接烧录
│   ├── CH32V307_USB_HID.elf         # 带调试符号的 ELF
│   └── build_log.txt                # 编译日志、符号表、描述符自检结果
└── docs/                            # 框图、任务分工图、报告格式图（README 引用）
```

## 4. 在 MounRiver Studio 3 中编译与下载

1. 打开 MounRiver Studio 3 → `File → Open Project`（或导入已有工程），选择 `CH32V307_USB_HID` 目录。
2. 工程已包含 `obj/makefile` 等 MRS 生成的构建脚本，直接点击工具栏 **Build** 即可，生成 `CH32V307_USB_HID.elf` / `.hex`。
3. 用 WCH-Link 连接开发板 SWD 口，点击 **Download** 把 `firmware/CH32V307_USB_HID.hex`（或刚编译出的 hex）烧录到芯片。
4. 拔掉 WCH-Link 的 USB（或只保留供电），用数据线把开发板 **Type-C（USBFS）** 接到电脑。

本次生成环境使用的工具链（MRS 3 自带）：

- `riscv-none-embed-gcc (xPack GNU RISC-V Embedded GCC) 8.2.0`
- `GNU Make 4.2.1`
- 编译选项：`-march=rv32imacxw -mabi=ilp32 -Os -g -std=gnu99`
- 全量重编译结果：`text = 6352 B，data = 32 B，bss = 2308 B`，**0 warning / 0 error**

## 5. 上板验证步骤

1. 电脑设备管理器 → “人体学输入设备”下应出现 **“键盘”** 和 **“鼠标”** 两个 HID 设备；或“通用串行总线设备”里出现 `CH32V307 HID KM`（VID `1A86` / PID `FE00`）。
2. 打开 **记事本**，点击编辑区让光标闪烁：
   - 按一下 **KEY1** → 自动输入 `Hello CH32V307 HID!` 并换行；再按一次再打一行。
3. 把鼠标指针停在桌面空白处：
   - 按一下 **KEY2** → 指针向右跳 30 px 后停住。
4. 打开画图或浏览器窗口：
   - 按一下 **KEY3** → 当前指针位置触发一次左键单击。
   - 按一下 **KEY4** → 当前指针位置弹出右键菜单（如桌面右键菜单）。

> 说明：本仓库的固件由 MounRiver Studio 3 自带工具链编译生成，并做了 ELF 符号、反汇编和描述符自检，**尚未在实体开发板上烧录实测**（生成环境无法访问实体板卡）。如烧录后现象与上表不同，请按第 7 节排查。

## 6. 实现要点

![任务分工](docs/fig_flow.png)

### 6.1 USB 复合设备（`usbd_desc.c`）

- 配置描述符声明 1 个 Configuration、**2 个 Interface**（`bNumInterfaces = 2`），`wTotalLength = 59`：
  - Interface 0：HID 键盘（Boot 键盘），**EP1 IN（0x81）** 中断端点，8 字节输入报告 + 1 字节 LED 输出报告，报告描述符 62 字节（`KeyRepDesc`），`bInterval = 10 ms`
  - Interface 1：HID 鼠标，**EP2 IN（0x82）** 中断端点，4 字节输入报告，报告描述符 52 字节（`MouseRepDesc`），`bInterval = 1 ms`
- 两个接口各自有独立的 HID 报告描述符，**不使用 Report ID**：键盘报告就是固定 8 字节，鼠标报告就是固定 4 字节，前面都不多 1 字节 ID。
- 设备描述符：`VID = 0x1A86`、`PID = 0xFE00`、`bcdUSB = 2.00`，产品字符串为 `CH32V307 HID KM`。
- `ch32v30x_usbfs_device.c/.h` 来自 WCH 官方 `EVT/EXAM/USB/USBFS/DEVICE/CompositeKM`，只加了两处 `KM_EP1_Idle / KM_EP2_Idle` 置位，协议栈本身未改。

![HID 报告格式](docs/fig_report.png)

### 6.2 按键扫描：TIM2 10 ms 中断只置标志（`ch32v30x_it.c` → `KM_KeyPoll_10ms`）

- `KM_App_Init()` 把 PA0~PA3 配成上拉输入，TIM2 配置为 10 ms 更新中断（96 MHz / 9600 = 10 kHz，再 / 100）。
- `TIM2_IRQHandler` 清中断标志后调用 `KM_KeyPoll_10ms()`：读 `GPIOA->INDR` 低 4 位并取反得到“按下位”；每个按键独立计数，**连续 2 次（20 ms）电平一致**才翻转稳定状态；只在“释放 → 按下”时把事件位置 1（`KEY1_EVENT=0x01` … `KEY4_EVENT=0x08`，存放在 `KM_KeyEvents`）。
- 中断里**不调用任何 USB 函数**，也不做循环等待；整个中断只有几十条指令。
- 固有代价：如果按下时间短于 10 ms 可能被漏掉（演示场景正常按键远大于 10 ms）。

### 6.3 主循环状态机：键盘字符串（`KM_App_Task` → `KB_Task`）

- 主循环每轮调用 `KM_App_Task()` 一次（`Delay_Ms(1)`），**不阻塞、不死等**。
- 读走 `KM_KeyEvents` 后清零；KEY1 触发时进入发送字符串状态机：

| 状态 | 做什么 |
| --- | --- |
| `KB_IDLE` | 等待 KEY1 事件 |
| `KB_SEND_PRESS` | 先看 `KM_EP1_Idle`，空闲才装填 8 字节按下报告 `{modifier, 0, keycode, 0…}` 并启动发送 |
| `KB_WAIT_PRESS_DONE` | 等 `KM_EP1_Idle` 重新变 1（主机已把这一包取走） |
| `KB_SEND_RELEASE` | 装填全 0 释放报告；还有字符就回 `KB_SEND_PRESS` 处理下一个，否则回 `KB_IDLE` |

- 每个等待状态带 200 ms 超时保护（主机不轮询时不会永远卡在等待里）。
- `ASCII → HID` 映射：`a~z → 0x04~0x1D`、`1~9 → 0x1E~0x26`、`0 → 0x27`、空格 `0x2C`、回车 `0x28`；大写字母与 `! @ # $ …` 自动在 Byte0 置 `0x02`（Left Shift）。
- 字符串为 `"Hello CH32V307 HID!\n"`，共 21 个字符，每字符两包报告（按下 + 释放）。

### 6.4 主循环状态机：鼠标（`MS_Task`）

- 4 字节报告 `{buttons, x, y, wheel}` 经 EP2 IN 发送，`x/y` 为 `int8_t` 相对位移（-127~127）。
- KEY2：EP2 空闲时发 `{00, 1E, 00, 00}`（X = +30），等主机取走后发 `{00, 00, 00, 00}` 回零。
- KEY3 / KEY4：发 `{01 或 02, 00, 00, 00}` → 保持 60 ms → 空闲后发 `{00, 00, 00, 00}` 释放。

### 6.5 端点 idle 标志（`KM_EP1_Idle` / `KM_EP2_Idle`）

- 两个变量在 `usbd_km_app.c` 定义并初始化为 1；`USBFS_Device_Endp_Init()`（上电及总线复位时调用）里也置 1。
- 在 `USBFS_IRQHandler` 已有的两处 IN 完成分支中加一行：
  - `case USBFS_UIS_TOKEN_IN | DEF_UEP1:` → `KM_EP1_Idle = 1;`
  - `case USBFS_UIS_TOKEN_IN | DEF_UEP2:` → `KM_EP2_Idle = 1;`
- 发送函数 `KB_SendReport()` / `MS_SendReport()` 先检查 idle：不为 1 立刻返回 0（忙就等下一拍 / 丢弃），为 1 才清 0 并调 `USBFS_Endp_DataUp(..., DEF_UEP_CPY_LOAD)`；若库函数返回 `NoREADY` 再把标志恢复为 1。
- 应用层**不直接读 `UEP1_CTRL` 的 IF 位**，也不在中断里清寄存器；跟着官方栈“IN 传输完成、`USBFS_Endp_Busy[]` 清零”的那一处走，不会和协议栈打架。

## 7. 常见问题排查

1. **电脑只认出一个设备 / 完全没反应**：确认 `MyCfgDescr` 的 `wTotalLength = 59`、`bNumInterfaces = 2`，两个 HID 描述符里的 `wDescriptorLength` 分别为 `0x3E` 和 `0x34`，端点地址是 `0x81`、`0x82`；这些在本工程里已自检通过。再确认 USB 线插的是开发板 Type-C（USBFS）而不是 WCH-Link 的口。
2. **按 KEY1 没反应**：用万用表/杜邦线确认按键按下时 PA0 对 GND 为 0 V；确认设备管理器里已出现键盘且 `USBFS_DevEnumStatus` 已置 1（可调试查看）。
3. **打出来的字缺字符或重复**：检查 `KM_EP1_Idle` 是否只在 IN 完成中断里置 1；不要把 `Delay_Ms` 当成“主机一定收走了”。
4. **鼠标只动一下或不动**：确认 EP2 中断间隔 `bInterval = 1 ms`、报告描述符里 X/Y/Wheel 是 `Input (Data, Variable, Relative)`（`0x81 0x06`），逻辑范围 `-127~127`（`15 81 25 7F`）。
5. **想改成 3 个按键或别的字符串**：改 `usbd_composite_km.h` 里的 `KEY1_DEMO_TEXT`、事件位和 `KM_App_Init()` 的引脚即可。

## 8. 后续可以扩展的方向

- 把固定位移换成 ADC 摇杆连续移动（PA4/PA5 等 ADC 引脚 + 死区 + 定时上报）。
- 按键事件改成环形队列，忙的时候不丢事件。
- 增加多媒体键（音量加/减）或滚轮演示。