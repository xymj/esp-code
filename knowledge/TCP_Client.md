你提供的是一段 **ESP32 作为 TCP 客户端连接远程服务器** 的完整代码。我们来：

✅ **逐行详细注释**
✅ **深入讲解工作原理**
✅ **改进为支持多个并发客户端任务（模拟多连接）**

---

## ✅ 一、功能概述

这段代码实现了一个 **TCP 客户端**，其功能如下：

1. 初始化 Wi-Fi 并连接到路由器
2. 获取 IP 地址后，延迟 5 秒等待网络稳定
3. 创建 socket 并连接到指定 TCP 服务器（`192.168.137.1:8080`）
4. 发送 `"Hello World!"` 消息
5. 进入循环：接收数据 → 回传给服务端（Echo）
6. 出错或断开时退出任务

> 目前只创建了 **一个客户端任务**，我们将改进为可启动多个客户端并发连接。

---

## ✅ 二、带详细注释的代码解析

```c
#include <stdio.h>
#include <string.h>
// FreeRTOS 头文件
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"  // 新增：用于 vTaskDelay 等

// ESP-IDF 组件
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_mac.h"
#include "esp_netif.h"
// Socket 编程头文件
#include <sys/socket.h>

// ==================== 配置宏定义 ====================
#define ESP_WIFI_STA_SSID      "duruofu_win10"        // 要连接的 Wi-Fi 名称
#define ESP_WIFI_STA_PASSWD    "1234567890"           // Wi-Fi 密码
#define TCP_SERVER_ADDR        "192.168.137.1"        // TCP 服务器 IP 地址
#define TCP_SERVER_PORT        8080                   // TCP 服务器端口

static const char *TAG = "TCP_CLIENT";               // 日志标签

// ==================== Wi-Fi 事件回调函数 ====================
/**
 * @brief Wi-Fi 和 IP 事件处理回调函数
 * @param event_handler_arg 用户参数（未使用）
 * @param event_base 事件基（如 WIFI_EVENT）
 * @param event_id 具体事件 ID
 * @param event_data 事件携带的数据（如 IP 信息）
 */
void WIFI_CallBack(void *event_handler_arg, esp_event_base_t event_base,
                   int32_t event_id, void *event_data)
{
    static uint8_t connect_count = 0;  // 记录重连次数

    // 1. Wi-Fi 接口已启动（但尚未连接）
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI("WIFI_EVENT", "Wi-Fi station mode started");
        ESP_ERROR_CHECK(esp_wifi_connect());  // 主动发起连接
    }

    // 2. Wi-Fi 连接失败或断开
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI("WIFI_EVENT", "Wi-Fi disconnected, retrying...");
        connect_count++;
        if (connect_count < 6) {
            vTaskDelay(1000 / portTICK_PERIOD_MS);     // 延迟 1s 后重试
            ESP_ERROR_CHECK(esp_wifi_connect());       // 再次尝试连接
        } else {
            ESP_LOGE("WIFI_EVENT", "Failed to connect after 6 attempts");
        }
    }

    // 3. 成功获取 IP 地址（连接成功）
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI("WIFI_EVENT", "Wi-Fi connected and got IP!");
        ip_event_got_ip_t *info = (ip_event_got_ip_t *)event_data;
        ESP_LOGI("WIFI_EVENT", "Got IP: " IPSTR, IP2STR(&info->ip_info.ip));
        connect_count = 0;  // 重置重连计数器
    }
}

// ==================== TCP 客户端任务 ====================
/**
 * @brief TCP 客户端任务：连接服务器并进行双向通信
 * @param pvParameters 参数（本例中为空）
 */
static void tcp_client_task(void *pvParameters)
{
    ESP_LOGI(TAG, "TCP client task starting...");

    // ⚠️ 当前做法：延时等待 Wi-Fi 连接完成（不推荐！应使用事件同步）
    vTaskDelay(5000 / portTICK_PERIOD_MS);

    // --- 1. 创建 TCP socket ---
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        ESP_LOGE(TAG, "Socket create failed: errno %d", errno);
        vTaskDelete(NULL);  // 错误则删除任务
        return;
    }
    ESP_LOGI(TAG, "Socket created");

    // --- 2. 配置服务器地址结构 ---
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;                     // IPv4 协议
    server_addr.sin_port = htons(TCP_SERVER_PORT);        // 主机转网络字节序（大端）
    inet_pton(AF_INET, TCP_SERVER_ADDR, &server_addr.sin_addr.s_addr);  // 字符串转 IP

    // --- 3. 连接服务器 ---
    int err = connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr));
    if (err != 0) {
        ESP_LOGE(TAG, "Connect to server failed: errno %d", errno);
        close(sock);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "Connected to server at %s:%d", TCP_SERVER_ADDR, TCP_SERVER_PORT);

    // --- 4. 发送初始消息 ---
    const char *hello_msg = "Hello from ESP32!";
    int len = send(sock, hello_msg, strlen(hello_msg), 0);
    if (len < 0) {
        ESP_LOGE(TAG, "Send failed: errno %d", errno);
        goto cleanup;
    }
    ESP_LOGI(TAG, "Sent: %s", hello_msg);

    // --- 5. 循环接收并回传数据（Echo）---
    char rx_buffer[1024];
    while (1) {
        int recv_len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
        if (recv_len < 0) {
            ESP_LOGE(TAG, "Receive failed: errno %d", errno);
            break;  // 出错退出
        } else if (recv_len == 0) {
            ESP_LOGW(TAG, "Server closed the connection");
            break;  // 对端关闭连接
        } else {
            rx_buffer[recv_len] = '\0';  // 添加字符串结束符
            ESP_LOGI(TAG, "Received %d bytes: %.*s", recv_len, recv_len, rx_buffer);

            // 将收到的数据原样回传
            int sent = send(sock, rx_buffer, recv_len, 0);
            if (sent < 0) {
                ESP_LOGE(TAG, "Re-send failed: errno %d", errno);
                break;
            }
            ESP_LOGI(TAG, "Echoed %d bytes back", sent);
        }
    }

cleanup:
    shutdown(sock, 0);  // 关闭 socket
    close(sock);        // 释放资源
    ESP_LOGI(TAG, "Connection closed, task will now delete itself.");
    vTaskDelete(NULL);  // 自我删除任务
}
```

---

## ✅ 三、`wifi_sta_init()` 函数详解（已有，略作优化）

这部分初始化 Wi-Fi STA 模式，并注册事件回调，逻辑清晰，无需大改。

```c
static void wifi_sta_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 注册事件监听
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_START, WIFI_CallBack, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, WIFI_CallBack, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, WIFI_CallBack, NULL, NULL));

    // 创建默认 STA 网络接口
    esp_netif_create_default_wifi_sta();

    // 初始化 Wi-Fi 驱动
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // 设置为 STA 模式
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    // 配置 SSID 和密码
    wifi_config_t sta_config = {
        .sta = {
            .ssid = ESP_WIFI_STA_SSID,
            .password = ESP_WIFI_STA_PASSWD,
            .bssid_set = false,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));

    // 启动 Wi-Fi
    ESP_ERROR_CHECK(esp_wifi_start());

    // 关闭省电模式（提高传输性能）
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
}
```

---

## ✅ 四、改进：支持多个客户端并发连接

目前只有一个 `tcp_client_task`。我们可以让主函数启动 **多个客户端任务**，每个都独立连接服务器。

### 🔧 改进思路：

- 创建一个通用客户端任务函数
- 通过参数区分不同客户端（如 ID）
- 在 `app_main()` 中启动多个任务

---

### ✅ 改进后的 `app_main()` 和多客户端启动

```c
// 客户端任务参数结构
typedef struct {
    int client_id;           // 客户端编号
    const char *server_ip;   // 服务器 IP
    int server_port;         // 服务器端口
} client_task_param_t;

/**
 * @brief 可配置的 TCP 客户端任务（支持多实例）
 */
static void tcp_client_task_ex(void *pvParameters)
{
    client_task_param_t *param = (client_task_param_t *)pvParameters;
    int client_id = param->client_id;
    char tag[16];
    snprintf(tag, sizeof(tag), "CLIENT_%d", client_id);
  
    ESP_LOGI(tag, "Client %d starting...", client_id);

    vTaskDelay(2000 + client_id * 1000);  // 错峰启动，避免同时连接失败

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        ESP_LOGE(tag, "Socket create failed");
        goto cleanup;
    }

    struct sockaddr_in dest_addr;
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(param->server_port);
    inet_pton(AF_INET, param->server_ip, &dest_addr.sin_addr.s_addr);

    int err = connect(sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
    if (err != 0) {
        ESP_LOGE(tag, "Connect failed: errno %d", errno);
        close(sock);
        goto cleanup;
    }
    ESP_LOGI(tag, "Connected to %s:%d", param->server_ip, param->server_port);

    // 发送标识消息
    char init_msg[64];
    snprintf(init_msg, sizeof(init_msg), "Hello from Client-%d", client_id);
    send(sock, init_msg, strlen(init_msg), 0);

    char rx_buffer[128];
    while (1) {
        int len = recv(sock, rx_buffer, sizeof(rx_buffer)-1, 0);
        if (len <= 0) break;

        rx_buffer[len] = 0;
        ESP_LOGI(tag, "Recv: %s", rx_buffer);

        // 回传
        send(sock, rx_buffer, len, 0);
    }

cleanup:
    if (sock >= 0) {
        shutdown(sock, 0);
        close(sock);
    }
    free(param);              // 释放动态分配的参数
    vTaskDelete(NULL);
}

// 主函数：启动多个客户端
void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_sta_init();

    // 启动多个 TCP 客户端任务
    const int num_clients = 3;
    for (int i = 0; i < num_clients; i++) {
        client_task_param_t *param = malloc(sizeof(client_task_param_t));
        if (!param) continue;

        param->client_id = i + 1;
        param->server_ip = TCP_SERVER_ADDR;
        param->server_port = TCP_SERVER_PORT;

        char task_name[20];
        snprintf(task_name, sizeof(task_name), "tcp_client_%d", i+1);

        xTaskCreate(tcp_client_task_ex, task_name, 4096, param, 5, NULL);
    }
}
```

---

## ✅ 五、关键改进点总结

| 改进            | 说明                                     |
| --------------- | ---------------------------------------- |
| ✅ 动态参数传递 | 使用 `malloc` 分配参数，避免栈变量失效 |
| ✅ 多任务并发   | 启动 3 个客户端同时连接                  |
| ✅ 错峰连接     | `vTaskDelay` 避免瞬间高负载            |
| ✅ 日志区分     | 每个客户端有独立 TAG                     |
| ✅ 内存安全     | `free(param)` 防止泄漏                 |

---

## ✅ 六、注意事项

1. **服务器需支持多连接**（你的服务端是否允许多个客户端？）
2. **内存限制**：每个任务占用 ~4KB 栈 + 堆，ESP32 总内存有限
3. **不要用 `vTaskDelay(5000)` 等待 Wi-Fi** → 应使用 **事件组（Event Group）** 同步
4. **错误处理增强**：可加入自动重连机制

---

## ✅ 七、最终效果

启动后，你会看到日志中出现：

```
CLIENT_1: Connected to 192.168.137.1:8080
CLIENT_2: Connected to 192.168.137.1:8080
CLIENT_3: Connected to 192.168.137.1:8080
```

三个客户端同时与服务器通信，互不影响。

---

## ✅ 八、一句话总结

> **“单客户端是对话，多客户端是群聊”** ——
> 通过 `xTaskCreate` + 参数封装，你就能让 ESP32 同时扮演多个角色，与服务器建立多条 TCP 连接，实现并发通信。

如果你希望进一步升级为 **自动重连、心跳保活、数据加密** 等工业级特性，也可以继续扩展！欢迎继续提问。
