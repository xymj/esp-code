# ESP-IDF Partition Table

# Name,   Type, SubType, Offset,  Size, Flags

nvsfactory, data,   nvs,        ,     200K,
nvs,        data,   nvs,        ,     840K,
otadata,    data,   ota,        ,     0x2000,
phy_init,   data,   phy,        ,     0x1000,
ota_0,      app,    ota_0,      0x200000,     4M,
ota_1,      app,    ota_1,      0x600000,     4M,
assets,     data,   spiffs,     0xA00000,     16M
此分区表的作用，强按照name、type进行详细阐述，并举例说明使用场景和示例代码




该分区表为 ESP32 在 ESP-IDF 框架下定义的 Flash 存储布局，各分区作用如下：

- **nvsfactory**（类型：data，子类型：nvs）：用于存储出厂默认 NVS（Non-Volatile Storage）键值对，例如设备序列号或校准数据。在用户 NVS 被擦除时可作为恢复源。
- **nvs**（类型：data，子类型：nvs）：主 NVS 分区，保存运行时配置、Wi-Fi 凭据等持久化数据 `<sub index="4" url="https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/partition-tables.html" title="Partition Tables - ESP32 - &mdash; ESP-IDF Programming Guide ..." snippet=""></sub>`。
- **otadata**（类型：data，子类型：ota）：记录当前激活的 OTA 应用分区（ota_0 或 ota_1），Bootloader 依据此信息决定从哪个应用分区启动 `<sub index="5" url="https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-guides/partition-tables.html" title="Partition Tables - ESP32 - &mdash; ESP-IDF Programming Guide ..." snippet=""></sub>`。
- **phy_init**（类型：data，子类型：phy）：存放射频校准和 PHY 初始化参数，确保 Wi-Fi/蓝牙射频性能稳定。
- **ota_0 / ota_1**（类型：app，子类型：ota_0 / ota_1）：两个互为备份的应用程序分区，支持 A/B 无缝 OTA 升级。新固件写入非当前运行的分区，避免升级失败变砖 `<sub index="4" url="https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/partition-tables.html" title="Partition Tables - ESP32 - &mdash; ESP-IDF Programming Guide ..." snippet=""></sub>`。
- **assets**（类型：data，子类型：spiffs）：挂载为 SPIFFS 文件系统，用于存储网页资源、配置文件或音频等静态资产。

**使用场景示例**：
设备首次烧录包含 OTA 支持的固件后，通过 Wi-Fi 连接服务器检查更新。若发现新版本，则调用 `esp_https_ota()` 将固件写入空闲的 ota_x 分区，并更新 otadata。重启后 Bootloader 自动加载新固件。

**示例代码（ESP-IDF）**：

```c
const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &update_handle);
// ... 下载并写入固件数据到 update_handle
esp_ota_end(update_handle);
esp_ota_set_boot_partition(update_partition); // 标记下次从此分区启动
```

该分区表设计实现了安全可靠的 OTA 升级与资源管理。



ESP-IDF Partition Table中的SubType的phy代码什么含义，是什么英文的缩写


在 ESP-IDF 分区表中，SubType 为 `phy` 表示该分区用于存储 **PHY 初始化数据**，其中 **PHY 是 "Physical Layer"（物理层）的缩写** `<sub index="2" url="https://esp-idf-zh.readthedocs.io/zh_CN/latest/api-guides/partition-tables.html" title="分区表" snippet="当类型是 &ldquo;data&rdquo;时，子类型可以是 ota (0), phy (1), nvs (2)。* ota (0) 是 OTA 数据分区，用于存储当前所选择的 OTA 应用程序的信息。这个分区的大小固定为 0x2000 字节。更多细节请参考 OTA 文档。 * phy (1) 用于存储 PHY 初始化数据。这样可以为每个设备（而不是在固件中）配置 PHY。 "></sub>`。

该分区允许为每个设备单独配置射频（如 Wi-Fi 或蓝牙）的物理层参数，而不是将这些参数硬编码到固件中，从而支持设备级校准和优化 `<sub index="1" url="https://docs.espressif.com/projects/esp-idf/zh_CN/stable/esp32/api-guides/partition-tables.html" title="分区表- ESP32 - &mdash; ESP-IDF 编程指南v5.5.1 文档" snippet="(1) 分区用于存放 PHY 初始化数据，从而保证可以为每个设备单独配置 PHY，而非必须采用固件中的统一 PHY 初始化数据。默认配置下，phy 分区并不启用，而是直接将 phy 初始化数据编译至应用程序中，从而节省分区表空间（直接将此分区删掉）。"></sub>`。默认情况下，ESP-IDF 不启用独立的 `phy` 分区，而是将 PHY 初始化数据直接编译进应用程序以节省 Flash 空间 `<sub index="1" url="https://docs.espressif.com/projects/esp-idf/zh_CN/stable/esp32/api-guides/partition-tables.html" title="分区表- ESP32 - &mdash; ESP-IDF 编程指南v5.5.1 文档" snippet="(1) 分区用于存放 PHY 初始化数据，从而保证可以为每个设备单独配置 PHY，而非必须采用固件中的统一 PHY 初始化数据。默认配置下，phy 分区并不启用，而是直接将 phy 初始化数据编译至应用程序中，从而节省分区表空间（直接将此分区删掉）。"></sub>`。
