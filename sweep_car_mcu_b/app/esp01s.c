/**
  ******************************************************************************
  * @file    esp01s.c
  * @brief   ESP-01S (ESP8266) WiFi 模块驱动源文件
  *          工作模式：STA 客户端模式（透传模式）
  ******************************************************************************
  */

#include "esp01s.h"

/* 全局接收控制句柄定义 */
ESP01S_RxHandle_t ESP01S_ReceiveHandle = {0};

/* 内部辅助函数声明 */
static ESP01S_Status_t ESP01S_SendCmdWaitAck(const char *cmd, const char *ack, uint32_t timeout_ms);
static void ESP01S_ExitTransModeIfAny(void);

/**
  * @brief  使用默认配置初始化 ESP-01S
  * @note   使用头文件中定义的宏参数自动配置并连接 WiFi 和 TCP 服务器
  * @retval 状态码: ESP01S_OK 表示成功进入透传模式，其余为对应错误码
  */
ESP01S_Status_t ESP01S_Init(void)
{
    return ESP01S_Init_Custom(ESP01S_DEFAULT_WIFI_SSID,
                              ESP01S_DEFAULT_WIFI_PWD,
                              ESP01S_DEFAULT_SERVER_IP,
                              ESP01S_DEFAULT_SERVER_PORT);
}

/**
  * @brief  使用自定义参数初始化 ESP-01S 并建立 TCP 透传连接
  * @param  ssid: 目标 WiFi 名称
  * @param  pwd: 目标 WiFi 密码
  * @param  server_ip: TCP 服务端 IP 地址字符串（如 "192.168.1.100"）
  * @param  server_port: TCP 服务端监听端口
  * @retval 状态码: ESP01S_OK 表示成功进入透传模式，其余为对应错误码
  */
ESP01S_Status_t ESP01S_Init_Custom(const char *ssid, const char *pwd, const char *server_ip, uint16_t server_port)
{
    char cmd_buf[128];
    uint8_t retry = 0;

    if (ssid == NULL || pwd == NULL || server_ip == NULL || server_port == 0) {
        return ESP01S_ERR_PARAM;
    }

    ESP01S_ReceiveHandle.is_transparent = false;
    ESP01S_ClearRxBuffer();

    // 启动单字节接收中断
    HAL_UART_Receive_IT(&ESP01S_UART_HANDLE, &ESP01S_ReceiveHandle.rx_byte, 1);

    // 0. 防御机制：防止单片机复位而模块仍处于透传状态导致指令无法识别
    ESP01S_ExitTransModeIfAny();

    // 1. 测试 AT 连通性（重试 3 次）
    for (retry = 0; retry < 3; retry++) {
        if (ESP01S_SendCmdWaitAck("AT\r\n", "OK", 1000) == ESP01S_OK) {
            break;
        }
        HAL_Delay(200);
    }
    if (retry >= 3) {
        return ESP01S_ERR_AT;
    }

    // 2. 设置为 STA 模式
    if (ESP01S_SendCmdWaitAck("AT+CWMODE=1\r\n", "OK", 1500) != ESP01S_OK) {
        return ESP01S_ERR_CWMODE;
    }

    // 3. 连接目标 WiFi 热点（网络握手耗时较长，超时设为 10 秒）
    snprintf(cmd_buf, sizeof(cmd_buf), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, pwd);
    if (ESP01S_SendCmdWaitAck(cmd_buf, "OK", 10000) != ESP01S_OK) {
        return ESP01S_ERR_CWJAP;
    }

    // 4. 设置为单连接模式（开启透传的前提条件）
    if (ESP01S_SendCmdWaitAck("AT+CIPMUX=0\r\n", "OK", 1500) != ESP01S_OK) {
        return ESP01S_ERR_CIPMUX;
    }

    // 5. 开启透传模式
    if (ESP01S_SendCmdWaitAck("AT+CIPMODE=1\r\n", "OK", 1500) != ESP01S_OK) {
        return ESP01S_ERR_CIPMODE;
    }

    // 6. 连接 TCP 服务器（如电脑端上位机服务器，超时设为 8 秒）
    snprintf(cmd_buf, sizeof(cmd_buf), "AT+CIPSTART=\"TCP\",\"%s\",%u\r\n", server_ip, server_port);
    if (ESP01S_SendCmdWaitAck(cmd_buf, "OK", 8000) != ESP01S_OK) {
        return ESP01S_ERR_CIPSTART;
    }

    // 7. 发送透传启动指令，等待返回 '>'
    if (ESP01S_SendCmdWaitAck("AT+CIPSEND\r\n", ">", 3000) != ESP01S_OK) {
        return ESP01S_ERR_CIPSEND;
    }

    // 进入透传成功，更新状态并清理残留 AT 字符
    ESP01S_ReceiveHandle.is_transparent = true;
    ESP01S_ClearRxBuffer();

    return ESP01S_OK;
}

/**
  * @brief  阻塞式发送原始二进制数据
  * @param  pData: 待发送数据指针
  * @param  size: 待发送字节数
  * @param  timeout: 阻塞超时时间 (ms)
  * @retval HAL_StatusTypeDef: HAL_OK 表示成功，HAL_ERROR 或 HAL_TIMEOUT 表示失败
  */
HAL_StatusTypeDef ESP01S_SendData(const uint8_t *pData, uint16_t size, uint32_t timeout)
{
    if (pData == NULL || size == 0) {
        return HAL_ERROR;
    }
    return HAL_UART_Transmit(&ESP01S_UART_HANDLE, (uint8_t *)pData, size, timeout);
}

/**
  * @brief  阻塞式发送字符串
  * @param  str: 以 '\0' 结尾的字符串指针
  * @retval HAL_StatusTypeDef: HAL_OK 表示成功
  */
HAL_StatusTypeDef ESP01S_SendString(const char *str)
{
    if (str == NULL) {
        return HAL_ERROR;
    }
    return ESP01S_SendData((const uint8_t *)str, (uint16_t)strlen(str), 1000);
}

/**
  * @brief  检查是否有从服务器接收到的完整数据
  * @retval 1: 有数据已就绪, 0: 无数据
  */
uint8_t ESP01S_IsDataReady(void)
{
    return ESP01S_ReceiveHandle.data_ready_flag;
}

/**
  * @brief  读取接收缓冲区中的数据并清除就绪标志
  * @param  pDest: 存储读取数据的目标缓冲区指针
  * @param  max_len: 目标缓冲区最大容纳字节数
  * @retval uint16_t: 实际读取复制出的字节数
  */
uint16_t ESP01S_ReadData(uint8_t *pDest, uint16_t max_len)
{
    uint16_t len = 0;

    if (pDest == NULL || max_len == 0 || ESP01S_ReceiveHandle.rx_len == 0) {
        return 0;
    }

    len = (ESP01S_ReceiveHandle.rx_len < max_len) ? ESP01S_ReceiveHandle.rx_len : max_len;
    memcpy(pDest, ESP01S_ReceiveHandle.rx_buffer, len);

    // 清空标志与计数
    ESP01S_ClearRxBuffer();

    return len;
}

/**
  * @brief  清空接收缓冲区和数据就绪标志
  * @retval 无
  */
void ESP01S_ClearRxBuffer(void)
{
    memset(ESP01S_ReceiveHandle.rx_buffer, 0, sizeof(ESP01S_ReceiveHandle.rx_buffer));
    ESP01S_ReceiveHandle.rx_len = 0;
    ESP01S_ReceiveHandle.data_ready_flag = 0;
    ESP01S_ReceiveHandle.last_rx_tick = 0;
}

/**
  * @brief  ESP-01S 串口接收中断处理函数
  * @note   需在集中管理的 HAL_UART_RxCpltCallback 中匹配对应串口句柄后调用此函数
  * @param  huart: 触发中断的串口句柄指针
  * @retval 无
  */
void ESP01S_UART_RxCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == ESP01S_UART_HANDLE.Instance) {
        uint8_t byte = ESP01S_ReceiveHandle.rx_byte;

        // 防止接收缓冲区溢出
        if (ESP01S_ReceiveHandle.rx_len < ESP01S_RX_BUF_SIZE - 1) {
            ESP01S_ReceiveHandle.rx_buffer[ESP01S_ReceiveHandle.rx_len++] = byte;
            ESP01S_ReceiveHandle.rx_buffer[ESP01S_ReceiveHandle.rx_len] = '\0'; // 保持字符串终止符
            ESP01S_ReceiveHandle.last_rx_tick = HAL_GetTick();

            // 在透传模式下，收到数据即标记就绪，支持二进制数据流分帧处理
            if (ESP01S_ReceiveHandle.is_transparent) {
                ESP01S_ReceiveHandle.data_ready_flag = 1;
                if (byte == '\n' || byte == '\r' || ESP01S_ReceiveHandle.rx_len >= ESP01S_RX_BUF_SIZE - 2) {
                    ESP01S_DataReceived_Callback(ESP01S_ReceiveHandle.rx_buffer, ESP01S_ReceiveHandle.rx_len);
                }
            } else {
                if (byte == '\n' || byte == '\r') {
                    ESP01S_ReceiveHandle.data_ready_flag = 1;
                }
            }
        } else {
            // 缓冲区满，强制置位并保留截断
            ESP01S_ReceiveHandle.data_ready_flag = 1;
        }

        // 重新使能下一次单字节接收中断
        HAL_UART_Receive_IT(&ESP01S_UART_HANDLE, &ESP01S_ReceiveHandle.rx_byte, 1);
    }
}

/**
  * @brief  弱定义数据就绪回调函数（供用户业务层重载）
  * @note   如果用户在 main.c 中定义了同名函数，中断接收到整包数据后会自动跳转执行用户的函数
  * @param  data: 接收到的数据首地址指针
  * @param  len: 接收到的数据有效字节数
  * @retval 无
  */
__weak void ESP01S_DataReceived_Callback(uint8_t *data, uint16_t len)
{
    // 默认空实现，用户可在外部根据需要重新实现此函数
    UNUSED(data);
    UNUSED(len);
}

/* ==================== 内部辅助函数 ==================== */

/**
  * @brief  发送 AT 指令并阻塞等待预期的响应字符串
  * @param  cmd: AT 指令字符串
  * @param  ack: 期望匹配的应答字符串（如 "OK"、">"）
  * @param  timeout_ms: 最大等待超时时间 (ms)
  * @retval ESP01S_Status_t: ESP01S_OK 匹配成功，ESP01S_ERR_TIMEOUT 超时或返回错误
  */
static ESP01S_Status_t ESP01S_SendCmdWaitAck(const char *cmd, const char *ack, uint32_t timeout_ms)
{
    uint32_t start_tick = HAL_GetTick();

    ESP01S_ClearRxBuffer();
    HAL_UART_Transmit(&ESP01S_UART_HANDLE, (uint8_t *)cmd, (uint16_t)strlen(cmd), 1000);

    while (HAL_GetTick() - start_tick < timeout_ms) {
        if (strstr((char *)ESP01S_ReceiveHandle.rx_buffer, ack) != NULL) {
            return ESP01S_OK;
        }
        // 若遇到明确的报错，提前退出避免无谓等待
        if (strstr((char *)ESP01S_ReceiveHandle.rx_buffer, "ERROR") != NULL ||
            strstr((char *)ESP01S_ReceiveHandle.rx_buffer, "FAIL") != NULL) {
            return ESP01S_ERR_TIMEOUT;
        }
        HAL_Delay(10);
    }

    return ESP01S_ERR_TIMEOUT;
}

/**
  * @brief  尝试退出此前可能遗留的透传模式
  * @note   连续发送 "+++"，并在前后各保持 1 秒静默，防止单片机复位时模块卡在透传中
  * @retval 无
  */
static void ESP01S_ExitTransModeIfAny(void)
{
    // 发送 +++ 退出透传：前后需保持各 1s 的静默无字符间隔
    HAL_Delay(1000);
    HAL_UART_Transmit(&ESP01S_UART_HANDLE, (uint8_t *)"+++", 3, 500);
    HAL_Delay(1000);
}
