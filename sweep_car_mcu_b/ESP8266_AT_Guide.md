# ESP8266 (ESP-01S) AT 指令极简速查手册

> **注**：所有 AT 指令输入均需附加回车换行（`\r\n`），透传退出符 `+++` 除外。

---

## 1. 核心指令全称与速查

| 指令 | 英文全称 (Full Name) | 功能说明 |
| :--- | :--- | :--- |
| **`AT`** | **AT**tention | 测试模块连通性 |
| **`AT+RST`** | **R**e**ST**art | 软件复位重启 |
| **`AT+RESTORE`** | **RESTORE** | 恢复出厂设置 |
| **`AT+CWMODE`** | **C**onnection **W**ireless **MODE** | WiFi 模式：`1:STA`, `2:AP`, `3:STA+AP` |
| **`AT+CWSAP`** | **C**onnection **W**ireless **S**oft**AP** | 配置自身 AP 参数 (SSID, 密码, 信道, 加密) |
| **`AT+CWJAP`** | **C**onnection **W**ireless **J**oin **AP** | 连接外部 WiFi |
| **`AT+CWLAP`** | **C**onnection **W**ireless **L**ist **AP** | 扫描周边 WiFi 列表 |
| **`AT+CWQAP`** | **C**onnection **W**ireless **Q**uit **AP** | 断开当前外部 WiFi |
| **`AT+CIFSR`** | **C**onnection **I**P **F**etch **S**tatus & **R**esources | 查询本机 IP 及 MAC 地址 |
| **`AT+CIPMUX`** | **C**onnection **IP** **M**ultiple**UX** | 连接复用：`0:单连接`, `1:多连接` |
| **`AT+CIPSERVER`** | **C**onnection **IP** **SERVER** | 创建/关闭 TCP 服务器 (`0:关`, `1:开`) |
| **`AT+CIPSTART`** | **C**onnection **IP** **START** | 作为客户端建立 TCP/UDP 连接 |
| **`AT+CIPSEND`** | **C**onnection **IP** **SEND** | 发送数据 |
| **`AT+CIPMODE`** | **C**onnection **IP** **MODE** | 传输模式：`0:普通`, `1:透传` |
| **`AT+CIPCLOSE`** | **C**onnection **IP** **CLOSE** | 关闭指定连接通道 |
| **`AT+CIPSTO`** | **C**onnection **IP** **S**erver **T**ime**O**ut | 设置服务器自动断开超时时间 (秒) |
| **`+IPD`** *(上报)* | **IP** **D**ata | 接收到网络数据包的前缀标记 |

---

## 2. 四种工作模式指令流

### 模式一：AP 模式 - TCP Server（模块开热点，手机连小车）
```text
AT+CWMODE=2
AT+CWSAP="ESP01S_Car","12345678",1,3
AT+CIPMUX=1
AT+CIPSERVER=1,8080
AT+CIFSR                                    // 默认 IP: 192.168.4.1

// 发送数据给 0 号客户端 (长度 5):
AT+CIPSEND=0,5
> Hello
```

### 模式二：AP 模式 - TCP Client（模块开热点，手机开服务器）
```text
AT+CWMODE=2
AT+CWSAP="ESP01S_Car","12345678",1,3
// 手机连接该热点，在网络调试助手创建 Server (假设 IP 为 192.168.4.2:8888)
AT+CIPMUX=0
AT+CIPSTART="TCP","192.168.4.2",8888

// 发送数据 (长度 5):
AT+CIPSEND=5
> Hello
```

### 模式三：STA 模式 - TCP Server（同局域网，模块作服务端）
```text
AT+CWMODE=1
AT+CWJAP="WiFi_SSID","WiFi_Password"
AT+CIFSR                                    // 查看路由器分配的 STA IP (如 192.168.1.105)
AT+CIPMUX=1
AT+CIPSERVER=1,8080

// 发送数据给 0 号客户端 (长度 5):
AT+CIPSEND=0,5
> Hello
```

### 模式四：STA 模式 - TCP Client（透传模式，★ 单片机最推荐）
```text
AT+CWMODE=1
AT+CWJAP="WiFi_SSID","WiFi_Password"
AT+CIPMUX=0                                 // 透传必须为单连接
AT+CIPMODE=1                                // 开启透传模式
AT+CIPSTART="TCP","192.168.1.100",8080      // 连接目标服务器
AT+CIPSEND                                  // 返回 '>' 后进入透传

// 此时串口直接收发纯数据，无需 AT 指令前缀
// 退出透传: 连续发送 "+++" (不带回车换行，前后保持 1 秒静默)
```

---

## 3. 关键规则与错误码速查

* **约束关系**：
  * 做 **TCP Server** 时，必须先设置 `AT+CIPMUX=1`（多连接）。
  * 开启 **透传模式 (`AT+CIPMODE=1`)** 时，必须先设置 `AT+CIPMUX=0`（单连接）。
* **`+CWJAP:<error>` 错误码**：
  * `1`: 连接超时
  * `2`: 密码错误
  * `3`: 找不到目标 AP
  * `4`: 连接失败
