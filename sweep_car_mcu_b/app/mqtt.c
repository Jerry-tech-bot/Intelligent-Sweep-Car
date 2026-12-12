/**
  ******************************************************************************
  * @file    mqtt.c
  * @brief   轻量级 MQTT 3.1.1 客户端协议实现源文件
  ******************************************************************************
  */

#include "mqtt.h"
#include "esp01s.h"

/*
 * @brief  初始化并登录连接 MQTT Broker
 * @param  client_id: 客户端唯一标识字符串
 * @retval MQTT_Status_t: MQTT_OK 表示连接成功，否则返回对应错误码
 */
MQTT_Status_t MQTT_Init(const char *client_id)
{
    uint8_t packet[MQTT_MAX_PACKET_SIZE];
    uint16_t id_len;
    uint16_t remain_len;
    uint16_t index = 0;
    uint32_t start_tick;

    if (client_id == NULL) {
        client_id = MQTT_DEFAULT_CLIENT_ID;
    }

    id_len = (uint16_t)strlen(client_id);
    remain_len = 10 + 2 + id_len; // 可变报头 10 字节 + 客户端ID长度 2 字节 + ID内容

    // 清空接收缓存区
    ESP01S_ClearRxBuffer();

    // 固定报头: CONNECT 报文 (0x10)
    packet[index++] = 0x10;
    packet[index++] = (uint8_t)remain_len;

    // 可变报头: 协议名 "MQTT"
    packet[index++] = 0x00;
    packet[index++] = 0x04;
    packet[index++] = 'M';
    packet[index++] = 'Q';
    packet[index++] = 'T';
    packet[index++] = 'T';

    // 协议级别 3.1.1 (0x04)
    packet[index++] = 0x04;

    // 连接标志 (Clean Session = 1, 无遗嘱, 无密码)
    packet[index++] = 0x02;

    // 保持连接心跳时间 (秒)
    packet[index++] = 0x00;
    packet[index++] = MQTT_DEFAULT_KEEPALIVE;

    // 载荷: Client ID
    packet[index++] = (uint8_t)(id_len >> 8);
    packet[index++] = (uint8_t)(id_len & 0xFF);
    memcpy(&packet[index], client_id, id_len);
    index += id_len;

    // 阻塞式发送 CONNECT 报文
    if (ESP01S_SendData(packet, index, 1000) != HAL_OK) {
        return MQTT_ERR_CONNECT;
    }

    // 等待服务器回送 CONNACK (固定 4 字节: 0x20 0x02 0x00 0x00)
    start_tick = HAL_GetTick();
    while (HAL_GetTick() - start_tick < 3000) {
        if (ESP01S_ReceiveHandle.rx_len >= 4) {
            for (uint16_t i = 0; i <= ESP01S_ReceiveHandle.rx_len - 4; i++) {
                if (ESP01S_ReceiveHandle.rx_buffer[i] == 0x20 &&
                    ESP01S_ReceiveHandle.rx_buffer[i + 1] == 0x02 &&
                    ESP01S_ReceiveHandle.rx_buffer[i + 3] == 0x00) {
                    ESP01S_ClearRxBuffer();
                    return MQTT_OK;
                }
            }
        }
        HAL_Delay(10);
    }

    return MQTT_ERR_CONNECT;
}

/*
 * @brief  向指定主题发布消息 (QoS 0)
 * @param  topic: 目标主题字符串
 * @param  payload: 消息内容字符串
 * @retval MQTT_Status_t: MQTT_OK 表示发布成功
 */
MQTT_Status_t MQTT_Publish(const char *topic, const char *payload)
{
    uint8_t packet[MQTT_MAX_PACKET_SIZE];
    uint16_t topic_len;
    uint16_t payload_len;
    uint16_t remain_len;
    uint16_t index = 0;

    if (topic == NULL || payload == NULL) {
        return MQTT_ERR_PARAM;
    }

    topic_len = (uint16_t)strlen(topic);
    payload_len = (uint16_t)strlen(payload);
    remain_len = 2 + topic_len + payload_len;

    if (remain_len + 5 > MQTT_MAX_PACKET_SIZE) {
        return MQTT_ERR_PARAM;
    }

    // 固定报头: PUBLISH (QoS 0, DUP=0, RETAIN=0)
    packet[index++] = 0x30;

    // 剩余长度编码
    do {
        uint8_t encoded_byte = remain_len % 128;
        remain_len /= 128;
        if (remain_len > 0) {
            encoded_byte |= 0x80;
        }
        packet[index++] = encoded_byte;
    } while (remain_len > 0);

    // 可变报头: 主题长度与主题名称
    packet[index++] = (uint8_t)(topic_len >> 8);
    packet[index++] = (uint8_t)(topic_len & 0xFF);
    memcpy(&packet[index], topic, topic_len);
    index += topic_len;

    // 有效载荷: Payload 数据
    memcpy(&packet[index], payload, payload_len);
    index += payload_len;

    // 阻塞式发送报文
    if (ESP01S_SendData(packet, index, 1000) != HAL_OK) {
        return MQTT_ERR_PUBLISH;
    }

    return MQTT_OK;
}

/*
 * @brief  向 Broker 订阅指定主题 (QoS 0)
 * @param  topic: 待订阅的主题字符串
 * @retval MQTT_Status_t: MQTT_OK 表示订阅成功，否则返回错误码
 */
MQTT_Status_t MQTT_Subscribe(const char *topic)
{
    uint8_t packet[MQTT_MAX_PACKET_SIZE];
    uint16_t topic_len;
    uint16_t remain_len;
    uint16_t index = 0;
    uint32_t start_tick;

    if (topic == NULL) {
        return MQTT_ERR_PARAM;
    }

    topic_len = (uint16_t)strlen(topic);
    remain_len = 2 + 2 + topic_len + 1; // Packet ID(2) + 主题长度(2) + 主题内容 + 请求QoS(1)

    // 清空接收缓存区，防止历史残留数据影响 SUBACK 解析
    ESP01S_ClearRxBuffer();

    // 固定报头: SUBSCRIBE (0x82)
    packet[index++] = 0x82;
    packet[index++] = (uint8_t)remain_len;

    // 报文标识符 Packet ID
    packet[index++] = 0x00;
    packet[index++] = 0x01;

    // 载荷: 主题长度与主题内容
    packet[index++] = (uint8_t)(topic_len >> 8);
    packet[index++] = (uint8_t)(topic_len & 0xFF);
    memcpy(&packet[index], topic, topic_len);
    index += topic_len;

    // 请求的 QoS 等级 (0)
    packet[index++] = 0x00;

    // 发送 SUBSCRIBE 报文
    if (ESP01S_SendData(packet, index, 1000) != HAL_OK) {
        return MQTT_ERR_SUBSCRIBE;
    }

    // 等待 Broker 回复 SUBACK 报文 (报文头 0x90，长度至少 5 字节)
    start_tick = HAL_GetTick();
    while (HAL_GetTick() - start_tick < 3000) {
        if (ESP01S_ReceiveHandle.rx_len >= 5) {
            for (uint16_t i = 0; i <= ESP01S_ReceiveHandle.rx_len - 5; i++) {
                if (ESP01S_ReceiveHandle.rx_buffer[i] == 0x90 &&
                    ESP01S_ReceiveHandle.rx_buffer[i + 1] == 0x03 &&
                    ESP01S_ReceiveHandle.rx_buffer[i + 2] == 0x00 &&
                    ESP01S_ReceiveHandle.rx_buffer[i + 3] == 0x01) {
                    uint8_t qos_ack = ESP01S_ReceiveHandle.rx_buffer[i + 4];
                    ESP01S_ClearRxBuffer();
                    if (qos_ack <= 0x02) {
                        return MQTT_OK;
                    } else {
                        return MQTT_ERR_SUBSCRIBE; // 0x80 表示订阅失败
                    }
                }
            }
        }
        HAL_Delay(10);
    }

    return MQTT_ERR_SUBSCRIBE;
}

/*
 * @brief  向 Broker 发送心跳保活报文
 * @param  无
 * @retval MQTT_Status_t: MQTT_OK 表示心跳发送成功
 */
MQTT_Status_t MQTT_Ping(void)
{
    uint8_t ping_pkt[2] = {0xC0, 0x00}; // PINGREQ 报文固定 2 字节

    if (ESP01S_SendData(ping_pkt, 2, 500) != HAL_OK) {
        return MQTT_ERR_CONNECT;
    }

    return MQTT_OK;
}

/*
 * @brief  从接收到的原始数据中解析 MQTT PUBLISH 报文的有效载荷
 * @param  raw_buf: 串口中断接收到的原始数据指针
 * @param  raw_len: 原始数据有效字节长度
 * @param  out_payload: 解析出的有效载荷输出缓冲区
 * @param  max_len: 输出缓冲区最大容纳字节数
 * @retval uint16_t: 实际解析出的载荷字节长度，0 表示解析失败或未接收完整
 */
uint16_t MQTT_ParsePublish(const uint8_t *raw_buf, uint16_t raw_len, char *out_payload, uint16_t max_len)
{
    uint16_t start_idx = 0;
    uint16_t idx = 0;
    uint16_t multiplier = 1;
    uint32_t remain_len = 0;
    uint8_t byte;
    uint16_t topic_len;
    uint16_t payload_len;
    uint16_t packet_end;
    uint8_t qos;

    if (raw_buf == NULL || raw_len < 4 || out_payload == NULL || max_len == 0) {
        return 0;
    }

    // 检索 PUBLISH 报文起始位置 (固定报头高 4 位为 0x30)
    while (start_idx < raw_len && (raw_buf[start_idx] & 0xF0) != 0x30) {
        start_idx++;
    }
    if (start_idx >= raw_len) {
        return 0;
    }

    idx = start_idx;
    qos = (raw_buf[idx] >> 1) & 0x03;
    idx++; // 跳过固定报头首字节

    // 解析剩余长度字段 (Variable Byte Integer)
    do {
        if (idx >= raw_len) {
            return 0; // 长度字段尚未接收完整
        }
        byte = raw_buf[idx++];
        remain_len += (byte & 0x7F) * multiplier;
        multiplier *= 128;
    } while ((byte & 0x80) != 0);

    // 校验整包是否已完整接收
    packet_end = idx + (uint16_t)remain_len;
    if (raw_len < packet_end) {
        return 0; // 报文内容尚未完整到达
    }

    // 解析主题长度
    if (idx + 2 > packet_end) {
        return 0;
    }
    topic_len = ((uint16_t)raw_buf[idx] << 8) | raw_buf[idx + 1];
    idx += 2;

    // 跳过主题内容
    if (idx + topic_len > packet_end) {
        return 0;
    }
    idx += topic_len;

    // 若 QoS > 0，跳过 2 字节报文标识符 Packet ID
    if (qos > 0) {
        if (idx + 2 > packet_end) {
            return 0;
        }
        idx += 2;
    }

    // 校验并计算有效载荷长度
    if (idx > packet_end) {
        return 0;
    }
    payload_len = packet_end - idx;
    if (payload_len >= max_len) {
        payload_len = max_len - 1;
    }

    memcpy(out_payload, &raw_buf[idx], payload_len);
    out_payload[payload_len] = '\0'; // 补齐字符串结束符

    return payload_len;
}

/*
 * @brief  读取从 Broker 下发的 MQTT 数据载荷/控制指令 (类似 ESP01S_ReadData 风格封装)
 * @param  out_payload: 存储读取到的控制指令的目标字符数组指针
 * @param  max_len: 目标缓冲区最大容纳字节数
 * @retval uint16_t: 实际读取到的指令字节长度，0 表示当前无新指令或尚未就绪
 */
uint16_t MQTT_ReadData(char *out_payload, uint16_t max_len)
{
    uint16_t len = 0;

    if (out_payload == NULL || max_len == 0) {
        return 0;
    }

    if (!ESP01S_ReceiveHandle.data_ready_flag) {
        return 0;
    }

    // 从下发的 MQTT 报文中提取有效控制指令
    len = MQTT_ParsePublish(ESP01S_ReceiveHandle.rx_buffer,
                            ESP01S_ReceiveHandle.rx_len,
                            out_payload,
                            max_len);

    if (len > 0) {
        // 成功解析出完整指令，清空接收缓存并复位就绪标志
        ESP01S_ClearRxBuffer();
        return len;
    } else if (HAL_GetTick() - ESP01S_ReceiveHandle.last_rx_tick >= 50) {
        // 静默超过 50ms 仍未解析出有效 PUBLISH 报文（如心跳响应或无效帧），清空接收缓存
        ESP01S_ClearRxBuffer();
    }

    return 0;
}

/*
 * @brief  读取控制指令的规范别名函数
 * @param  out_cmd: 目标字符数组指针
 * @param  max_len: 目标缓冲区最大容纳字节数
 * @retval uint16_t: 实际读取到的指令字节长度
 */
uint16_t MQTT_ReadCommand(char *out_cmd, uint16_t max_len)
{
    return MQTT_ReadData(out_cmd, max_len);
}

