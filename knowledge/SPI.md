

# SPI 是什么？



ESP32 的 **SPI（Serial Peripheral Interface）** 是一种高速、全双工、同步的串行通信接口，广泛用于连接 **显示屏、SD卡、传感器、Flash存储器** 等外设。

下面为你详细讲解 **SPI 的工作原理、ESP32 中的实现机制、工作模式、寄存器控制逻辑，并结合实际例子说明**。

---

## ✅ 一、SPI 是什么？

### 🔹 全称：


**Serial Peripheral Interface**
串行外设接口

### 🔹 特点：

| 特性               | 说明                                        |
| ------------------ | ------------------------------------------- |
| **同步通信** | 使用时钟信号（SCLK）同步数据传输            |
| **全双工**   | 可同时发送和接收数据                        |
| **主从结构** | 一个主设备（Master）控制多个从设备（Slave） |
| **高速**     | 速率可达 40MHz 以上（ESP32 支持高达 80MHz） |
| **四线制**   | 通常使用 4 根线通信                         |

---

## ✅ 二、SPI 的四根信号线（标准 4 线）

| 信号线            | 名称                       | 方向     | 说明                             |
| ----------------- | -------------------------- | -------- | -------------------------------- |
| **SCLK**    | Serial Clock               | 主 → 从 | 由主设备提供，同步数据采样       |
| **MOSI**    | Master Out Slave In        | 主 → 从 | 主设备发送，从设备接收           |
| **MISO**    | Master In Slave Out        | 从 → 主 | 从设备发送，主设备接收           |
| **CS / SS** | Chip Select / Slave Select | 主 → 从 | 选择哪个从设备通信（低电平有效） |

📌 图解连接方式：

```text
ESP32 (Master)          外设 (Slave，如 OLED 屏幕)
   SCLK   ------------------→ SCLK
   MOSI   ------------------→ DIN (Data In)
   MISO   ←------------------ DOUT (Data Out)
   CS     ------------------→ CS
   GND    ==================== GND
```

> ⚠️ 注意：MOSI 和 MISO 是相对于 **主设备** 定义的。

---

## ✅ 三、SPI 工作原理详解

### 1. 同步通信机制

- 主设备产生 **SCLK 时钟信号**
- 每个时钟周期传输 1 位数据
- 数据在 SCLK 的 **上升沿或下降沿** 被采样（取决于 SPI 模式）

### 2. 数据传输过程（以 8 位为例）

```text
SCLK:  ↑    ↓    ↑    ↓    ↑    ↓    ↑    ↓
MOSI:  D0        D1        D2        D3
MISO:      D0        D1        D2        D3
```

- 每个时钟脉冲传送一位
- 8 个脉冲完成一个字节传输
- 主设备发 D0 的同时，也能收到从设备发来的数据（全双工）

---

## ✅ 四、SPI 的四种工作模式（由 CPOL 和 CPHA 决定）

| 参数                            | 含义                 |
| ------------------------------- | -------------------- |
| **CPOL (Clock Polarity)** | 时钟空闲时的电平     |
| **CPHA (Clock Phase)**    | 数据在第几个边沿采样 |

### 四种模式：

| 模式   | CPOL | CPHA | 说明                                       |
| ------ | ---- | ---- | ------------------------------------------ |
| Mode 0 | 0    | 0    | 空闲低电平，**上升沿采样**（最常见） |
| Mode 1 | 0    | 1    | 空闲低电平，**下降沿采样**           |
| Mode 2 | 1    | 0    | 空闲高电平，**下降沿采样**           |
| Mode 3 | 1    | 1    | 空闲高电平，**上升沿采样**           |

📌 必须 **主从设备设置相同的模式**，否则通信失败！

> 常见设备默认模式：
>
> - OLED (SSD1306)：Mode 0
> - SD 卡：Mode 0 或 Mode 3
> - 多数传感器：Mode 0

---

## ✅ 五、ESP32 中的 SPI 控制器

ESP32 内置 **4 个 SPI 控制器**：

| SPI 编号              | 用途说明                          |
| --------------------- | --------------------------------- |
| **SPI1**        | 通常用于片外 Flash（用户不可用）  |
| **SPI2 (HSPI)** | 用户可用，常用于外设              |
| **SPI3 (VSPI)** | 用户可用，引脚映射方便            |
| **SPI4**        | ESP32-S2 及以后新增，部分型号支持 |

> 我们开发中常用的是 **SPI2 或 SPI3**

---

## ✅ 六、ESP32 SPI 工作流程（软件控制）

使用 ESP-IDF 开发时，典型流程如下：

### 步骤 1：配置总线引脚

```c
spi_bus_config_t buscfg = {
    .mosi_io_num = 23,
    .miso_io_num = 19,
    .sclk_io_num = 18,
    .quadwp_io_num = -1,
    .quadhd_io_num = -1,
};
```

### 步骤 2：初始化 SPI 总线

```c
spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
```

### 步骤 3：配置设备参数

```c
spi_device_interface_config_t devcfg = {
    .clock_speed_hz = 10 * 1000 * 1000,     // 10MHz
    .mode = 0,                              // SPI 模式 0
    .spics_io_num = 5,                      // CS 引脚
    .queue_size = 7,                        // 传输队列大小
};
```

### 步骤 4：添加设备并获取句柄

```c
spi_device_handle_t spi;
spi_bus_add_device(SPI2_HOST, &devcfg, &spi);
```

### 步骤 5：进行数据传输

```c
spi_transaction_t t = {
    .tx_buffer = "Hello",
    .rx_buffer = rx_data,
    .length = 40,  // 位数（nbits）
};

spi_device_transmit(spi, &t);
```

---

## ✅ 七、实际应用举例：驱动 OLED 显示屏（SSD1306）

### 场景：

使用 ESP32 通过 SPI 驱动 0.96 英寸 OLED 屏幕（SSD1306）

### 硬件连接：

| ESP32  | OLED 屏幕           |
| ------ | ------------------- |
| GPIO18 | SCLK                |
| GPIO23 | MOSI                |
| GPIO5  | CS（片选）          |
| GPIO4  | DC（数据/命令控制） |
| GPIO15 | RST（复位）         |
| 3.3V   | VCC                 |
| GND    | GND                 |

> ⚠️ 注意：OLED 的 DC 引脚不是标准 SPI 信号，但必须由 MCU 控制

---

### 软件代码片段（简化版）：

```c
// 发送命令函数
void oled_send_cmd(spi_device_handle_t spi, uint8_t cmd) {
    gpio_set_level(OLED_DC, 0);  // DC=0 表示命令
    spi_transaction_t t = {
        .tx_buffer = &cmd,
        .length = 8,
    };
    spi_device_transmit(spi, &t);
}

// 发送数据函数
void oled_send_data(spi_device_handle_t spi, uint8_t *data, size_t len) {
    gpio_set_level(OLED_DC, 1);  // DC=1 表示数据
    spi_transaction_t t = {
        .tx_buffer = data,
        .length = len * 8,
    };
    spi_device_transmit(spi, &t);
}

// 初始化 OLED
void oled_init(spi_device_handle_t spi) {
    oled_send_cmd(spi, 0xAE); // 关显示
    oled_send_cmd(spi, 0x20); // 设置寻址模式
    oled_send_cmd(spi, 0x10);
    // ... 其他初始化命令
}
```

📌 关键点：

- 使用 SPI 传输数据
- 通过 GPIO 控制 `DC` 引脚区分“命令”和“数据”
- CS 引脚由 SPI 驱动自动管理（也可手动）

---

## ✅ 八、SPI 的优缺点对比

| 优点                       | 缺点                          |
| -------------------------- | ----------------------------- |
| ✅ 速度快（可达 40~80MHz） | ❌ 引脚多（至少 4 根）        |
| ✅ 全双工通信              | ❌ 距离短（一般 < 1m）        |
| ✅ 支持多从机（CS 多路）   | ❌ 没有地址寻址（靠 CS 选择） |
| ✅ 协议简单，硬件实现容易  | ❌ 不支持热插拔               |

---

## ✅ 九、SPI vs I²C 对比

| 项目       | SPI                 | I²C                   |
| ---------- | ------------------- | ---------------------- |
| 速度       | ⬆️ 快（MHz级）    | ⬇️ 慢（kHz~MHz）     |
| 引脚数     | 多（4+）            | 少（2根）              |
| 从设备数量 | 多（每个需独立 CS） | 多（7位地址）          |
| 双工       | 全双工              | 半双工                 |
| 复杂度     | 简单                | 较复杂（有 ACK、仲裁） |
| 典型应用   | 显示屏、SD卡        | 传感器、EEPROM         |

---

## ✅ 十、总结

### 🔧 SPI 核心原理：

> 主设备通过 **SCLK 提供时钟**，在每个时钟周期通过 **MOSI 发送一位、MISO 接收一位**，完成全双工数据交换。通过 **CS 选择从设备**，通过 **CPOL/CPHA 设置通信模式**。

### 📌 ESP32 使用要点：

1. 使用 `spi_bus_config_t` 配置引脚
2. 调用 `spi_bus_initialize()` 初始化总线
3. 使用 `spi_device_interface_config_t` 添加设备
4. 构造 `spi_transaction_t` 进行数据收发
5. 注意 **DMA 缓冲区对齐** 和 **中断上下文限制**

### 💡 应用建议：

- 对速度要求高 → 选 SPI
- 引脚紧张 → 考虑 I²C
- 驱动 OLED、TFT、SD 卡 → SPI 是首选

---

🎯 **一句话记住**：

> **SPI 就像两个人面对面传球：一人打拍子（SCLK），一人左手发球（MOSI）、右手接球（MISO），谁接谁发由拍子节奏决定。**

掌握 SPI，你就掌握了高速外设通信的大门！



# **SPI 总线中 CS（Chip Select，片选）信号是如何选择从设备**


这是一个非常关键的问题！我们来深入讲解 **SPI 总线中 CS（Chip Select，片选）信号是如何选择从设备的**，以及：

> ✅ 多个从设备如何连接？
> ✅ 能否同时与多个设备通信？
> ✅ 实际开发中怎么管理？

---

## ✅ 一、CS（Chip Select）的作用

### 🔹 别名：

- **SS**（Slave Select）
- **nCS / /CS**（低电平有效）

### 🔹 核心功能：

> **用来“唤醒”或“选中”某个 SPI 从设备，只有被选中的设备才会响应主设备的 SCLK 和数据信号。**

📌 工作逻辑：

- **CS = 低电平（0）** → 从设备 **使能**，参与通信
- **CS = 高电平（1）** → 从设备 **禁用**，忽略总线信号

> 类比：老师点名提问 → 只有被点到名字的学生回答，其他人保持沉默

---

## ✅ 二、多个从设备的连接方式

### 方式 1：独立 CS（每个从设备一个 CS 引脚）✅【推荐】

```text
ESP32 (Master)
   SCLK ───────────────┬───────────────┬───────────────┐
   MOSI ───────────────┼───────────────┼───────────────┤
   MISO ◄──────────────┼───────────────┼───────────────┤
                        │               │               │
                   +----▼----+     +----▼----+     +----▼----+
                   | Device1 |     | Device2 |     | Device3 |
                   | CS: GPIO5 |   | CS: GPIO6 |   | CS: GPIO7 |
                   +---------+     +---------+     +---------+

```

#### 特点：

- 每个从设备有自己的 CS 引脚
- 主设备通过控制不同 GPIO 来选择目标设备
- 支持全双工通信（MISO 可共用，需注意冲突）

✅ **优点**：

- 简单可靠
- 可灵活切换设备
- 适合大多数应用场景

❌ **缺点**：

- 占用较多 GPIO（N 个设备需要 N 个 CS 引脚）

---

### 方式 2：使用译码器（如 3-8 译码器）➡️ 扩展 CS

```text
主设备用 3 根地址线 → 连接到 74HC138 译码器
译码器输出 8 路 CS → 控制 8 个从设备
```

📌 优点：节省主控 GPIO
📌 缺点：增加硬件复杂度

---

### 方式 3：菊花链（Daisy Chain）➡️ 仅用于特定设备（如移位寄存器）

```text
Master → Dev1 → Dev2 → Dev3 → ... → MISO 回主
```

- 所有设备共享一个 CS
- 数据依次传递（串行级联）
- 常用于 **74HC595、LED 驱动芯片**
- ❌ 不适用于普通传感器/OLED/SD卡等

---

## ✅ 三、能否同时与多个 SPI 设备通信？

### ❌ **不能同时进行通信！**

SPI 是 **半双工同步总线**，所有设备共享同一组：

- SCLK
- MOSI
- （通常也共享 MISO）

👉 如果两个设备同时被选中（CS 都为低），就会造成：

- 数据冲突（MISO 上多个设备同时输出）
- 通信失败或损坏数据

---

### ✅ 正确做法：**分时复用（Time Division Multiplexing）**

```c
// 示例：轮询两个设备
spi_device_transmit(dev1_spi, &t1);  // 先和 Device1 通信
spi_device_transmit(dev2_spi, &t2);  // 再和 Device2 通信
```

📌 流程：

1. 拉低 Device1 的 CS，拉高其他 CS
2. 发送/接收数据
3. 拉高 Device1 的 CS（释放）
4. 拉低 Device2 的 CS
5. 通信...
6. 如此循环

> ⚡ 速度很快（微秒级切换），看起来像是“同时”，其实是快速切换

---

## ✅ 四、MISO 可以共用吗？

### ✅ **可以共用，但必须确保任何时候只有一个设备输出**

#### 如何保证？

- 所有从设备的 MISO 在 **未被选中时必须处于高阻态（Hi-Z）**
- 这是 SPI 协议的要求，绝大多数标准 SPI 设备都支持

🔧 实际接法：

```text
ESP32 MISO ←───┬───── Device1 MISO
               ├───── Device2 MISO
               └───── Device3 MISO
```

只要每次只使能一个 CS，就不会冲突。

---

## ✅ 五、实际代码示例（ESP-IDF）

```c
spi_device_handle_t spi_dev1, spi_dev2;

// 初始化总线（SCLK, MOSI, MISO 共享）
spi_bus_config_t buscfg = {
    .sclk_io_num = 18,
    .mosi_io_num = 23,
    .miso_io_num = 19,
    .max_transfer_sz = 32,
};
spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);

// 配置设备1（CS = GPIO5）
spi_device_interface_config_t devcfg1 = {
    .clock_speed_hz = 10 * 1000 * 1000,
    .mode = 0,
    .spics_io_num = 5,        // CS1
    .queue_size = 3,
};
spi_bus_add_device(SPI2_HOST, &devcfg1, &spi_dev1);

// 配置设备2（CS = GPIO6）
spi_device_interface_config_t devcfg2 = {
    .clock_speed_hz = 10 * 1000 * 1000,
    .mode = 0,
    .spics_io_num = 6,        // CS2
    .queue_size = 3,
};
spi_bus_add_device(SPI2_HOST, &devcfg2, &spi_dev2);
```

### 使用时自动切换 CS：

```c
// 与设备1通信 → 自动拉低 GPIO5
spi_device_transmit(spi_dev1, &trans1);

// 与设备2通信 → 自动拉低 GPIO6，释放 GPIO5
spi_device_transmit(spi_dev2, &trans2);
```

> ESP-IDF 的 SPI 驱动会 **自动管理 CS 引脚**，无需手动操作！

---

## ✅ 六、常见问题与注意事项

| 问题             | 解决方案                                           |
| ---------------- | -------------------------------------------------- |
| 多个设备通信混乱 | 检查是否同时有两个 CS 被拉低                       |
| MISO 数据错乱    | 确保从设备支持三态输出（Hi-Z）                     |
| CS 引脚不够用    | 使用 GPIO 扩展芯片（如 MCP23017）或译码器          |
| 通信速率不同     | 可以为每个设备设置不同的 clock_speed_hz            |
| DMA 缓冲区未对齐 | 使用 `heap_caps_malloc(MALLOC_CAP_DMA)` 分配内存 |

---

## ✅ 七、总结

| 问题                           | 回答                                     |
| ------------------------------ | ---------------------------------------- |
| **CS 怎么选择从设备？**  | 拉低目标设备的 CS 引脚，其他保持高电平   |
| **多个从设备怎么连接？** | 推荐每个设备独立 CS，共享 SCLK/MOSI/MISO |
| **可以同时通信吗？**     | ❌ 不可以！必须分时轮流通信              |
| **MISO 能共用吗？**      | ✅ 可以，但任一时刻只能有一个设备输出    |
| **CS 引脚不够怎么办？**  | 使用译码器、GPIO 扩展、或减少设备数量    |

---

💡 **一句话记住**：

> **SPI 就像一个讲台，一次只能有一个人发言（CS 选中），其他人闭嘴（CS 高电平）。主设备是主持人，轮流请人上台说话。**

掌握 CS 的使用，你就能轻松管理多个 SPI 外设！
