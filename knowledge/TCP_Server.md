非常好！你已经理解了原始 TCP 服务器是“单连接串行处理”模式，现在我们来 **改进代码**，实现：

> ✅ 每次 `accept()` 成功后，**创建一个独立的任务（Task）来处理该客户端连接**
> ✅ 实现 **多客户端并发通信**（虽然 ESP32 是单核，但 FreeRTOS 支持任务调度模拟并发）

---

## ✅ 改进目标

让多个客户端可以：

- 同时连接到 ESP32 的 TCP 服务器
- 各自发送数据
- 各自收到回传
- 互不阻塞

---

## ✅ 改进后的完整代码（支持多客户端并发）

```c
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include <sys/socket.h>

#define ESP_WIFI_STA_SSID "duruofu_win10"
#define ESP_WIFI_STA_PASSWD "1234567890"

#define TCP_SERVER_PORT 8080
#define CLIENT_TASK_STACK_SIZE 4096
#define MAX_CLIENTS 5  // 最大同时连接数（根据内存调整）

static const char *TAG = "tcp_server";

// 全局监听套接字
static int listen_sock = -1;

// 数据接收与回传函数（现在作为任务运行）
void client_task(void *pvParameters)
{
    int sock = (int)(intptr_t)pvParameters;  // 传入的客户端 socket
    struct sockaddr_storage source_addr;
    socklen_t addr_len = sizeof(source_addr);
    char addr_str[128];
    int keepAlive = 1;
    int keepIdle = 5;
    int keepInterval = 5;
    int keepCount = 3;

    // 获取客户端地址并打印
    if (getpeername(sock, (struct sockaddr *)&source_addr, &addr_len) == 0) {
        if (source_addr.ss_family == PF_INET) {
            inet_ntoa_r(((struct sockaddr_in *)&source_addr)->sin_addr, addr_str, sizeof(addr_str) - 1);
        }
        ESP_LOGI(TAG, "Client connected from %s", addr_str);
    }

    // 设置 Keep-Alive
    setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, &keepAlive, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPIDLE, &keepIdle, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPINTVL, &keepInterval, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPCNT, &keepCount, sizeof(int));

    // 接收和回传数据
    char rx_buffer[128];
    int len;

    do {
        len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
        if (len < 0) {
            ESP_LOGE(TAG, "Error receiving data: errno %d", errno);
        } else if (len == 0) {
            ESP_LOGW(TAG, "Client disconnected");
        } else {
            rx_buffer[len] = 0;
            ESP_LOGI(TAG, "Received %d bytes from %s: %s", len, addr_str, rx_buffer);

            // 回传数据（带容错）
            int to_write = len;
            while (to_write > 0) {
                int written = send(sock, rx_buffer + (len - to_write), to_write, 0);
                if (written < 0) {
                    ESP_LOGE(TAG, "Error sending data: errno %d", errno);
                    break;
                }
                to_write -= written;
            }
        }
    } while (len > 0);

    // 清理资源
    shutdown(sock, 0);
    close(sock);
    ESP_LOGI(TAG, "Closed connection from %s", addr_str);

    // 删除自身任务
    vTaskDelete(NULL);
}

// TCP 服务器主任务
static void tcp_server_task(void *pvParameters)
{
    // 创建监听套接字
    listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) {
        ESP_LOGE(TAG, "Failed to create socket: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    // 设置地址复用
    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    ESP_LOGI(TAG, "Socket created");

    // 绑定地址
    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(TCP_SERVER_PORT);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listen_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) != 0) {
        ESP_LOGE(TAG, "Socket bind failed: errno %d", errno);
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "Socket bound on port %d", TCP_SERVER_PORT);

    // 开始监听
    if (listen(listen_sock, MAX_CLIENTS) != 0) {
        ESP_LOGE(TAG, "Socket listen failed: errno %d", errno);
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "TCP server listening on port %d", TCP_SERVER_PORT);

    // 主循环：等待客户端连接
    while (1) {
        struct sockaddr_storage source_addr;
        socklen_t addr_len = sizeof(source_addr);
      
        ESP_LOGI(TAG, "Waiting for new connection...");

        int sock = accept(listen_sock, (struct sockaddr *)&source_addr, &addr_len);
        if (sock < 0) {
            ESP_LOGE(TAG, "Unable to accept connection: errno %d", errno);
            continue;  // 出错继续尝试，不停止服务器
        }

        // 创建新任务处理这个客户端
        BaseType_t ret = xTaskCreate(
            client_task,                  // 任务函数
            "client_handler",             // 任务名
            CLIENT_TASK_STACK_SIZE,       // 栈大小（单位：word）
            (void *)(intptr_t)sock,       // 传入 socket
            4,                            // 优先级（低于 WiFi 任务）
            NULL                          // 不需要任务句柄
        );

        if (ret != pdTRUE) {
            ESP_LOGE(TAG, "Failed to create client task");
            shutdown(sock, 0);
            close(sock);
        } else {
            ESP_LOGI(TAG, "Client task created successfully");
        }
    }

    // 正常不会走到这里
    close(listen_sock);
    vTaskDelete(NULL);
}

// WIFI 回调函数（不变）
void WIFI_CallBack(void *event_handler_arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    static uint8_t connect_count = 0;
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI("WIFI_EVENT", "WIFI_EVENT_STA_START");
        ESP_ERROR_CHECK(esp_wifi_connect());
    }
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI("WIFI_EVENT", "WIFI_EVENT_STA_DISCONNECTED");
        connect_count++;
        if (connect_count < 6) {
            vTaskDelay(1000 / portTICK_PERIOD_MS);
            ESP_ERROR_CHECK(esp_wifi_connect());
        } else {
            ESP_LOGI("WIFI_EVENT", "Failed to connect after 6 attempts");
        }
    }
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI("WIFI_EVENT", "WIFI_EVENT_STA_GOT_IP");
        ip_event_got_ip_t *info = (ip_event_got_ip_t *)event_data;
        ESP_LOGI("WIFI_EVENT", "Got IP: " IPSTR, IP2STR(&info->ip_info.ip));
    }
}

// WiFi 初始化（不变）
static void wifi_sta_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_START, WIFI_CallBack, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, WIFI_CallBack, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, WIFI_CallBack, NULL, NULL));

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    wifi_config_t sta_config = {
        .sta = {
            .ssid = ESP_WIFI_STA_SSID,
            .password = ESP_WIFI_STA_PASSWD,
            .bssid_set = false,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));

    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
}

// 主函数（不变）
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

    // 启动 TCP 服务器任务
    xTaskCreate(tcp_server_task, "tcp_server", 4096, NULL, 5, NULL);
}
```

---

## ✅ 改进点说明

| 改进                          | 说明                                    |
| ----------------------------- | --------------------------------------- |
| ✅`client_task` 独立任务    | 每个客户端由单独任务处理，互不阻塞      |
| ✅`xTaskCreate` 动态创建    | `accept` 后立即创建任务               |
| ✅`pvParameters` 传 socket  | 使用 `(void*)(intptr_t)` 安全传递整型 |
| ✅`vTaskDelete(NULL)`       | 任务结束时自我删除                      |
| ✅`continue` 而非 `break` | 单个连接失败不影响整体服务              |
| ✅ 日志区分客户端             | 打印 IP 地址便于调试                    |

---

## ✅ 测试方法

使用多个终端同时连接：

```bash
# 终端1
nc 192.168.1.xxx 8080
hello

# 终端2（另开窗口）
nc 192.168.1.xxx 8080
world
```

你会看到日志中两个客户端都能正常通信。

---

## ✅ 注意事项

| 项目                 | 建议                                     |
| -------------------- | ---------------------------------------- |
| **栈大小**     | `CLIENT_TASK_STACK_SIZE=4096` 是安全值 |
| **最大连接数** | 受内存限制，建议 ≤5                     |
| **内存泄漏**   | 确保每次 `close(sock)`                 |
| **任务优先级** | 设为 4，避免抢 WiFi 任务（通常为 5~6）   |

---

## ✅ 总结

通过将每个客户端连接交给独立任务处理，你的 TCP 服务器就从“单线程服务员”升级为“多服务员团队”，实现了真正的 **并发服务能力**。

💡 **一句话记住**：

> **`accept()` 是门卫，`xTaskCreate()` 是调度员 —— 来一个客户，派一个服务员！**

这样设计后，ESP32 就能轻松应对多个设备同时连接，适用于远程控制、日志转发、调试接口等场景。
