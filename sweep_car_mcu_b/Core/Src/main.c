/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "i2c.h"
#include "spi.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "dht11.h"
#include "esp01s.h"
#include "tft.h"
#include "rcc.h"
#include "mq2.h"
#include "menu.h"
#include "mqtt.h"
#include "comm.h"
#include "buzzer.h"
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define RFID_RELEASE_MS     250U
#define RFID_RELEASE_SCANS  3U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
// ESP01S与MQTT变量
ESP01S_Status_t esp_status;
MQTT_Status_t   mqtt_status = MQTT_ERR_CONNECT;
uint8_t         rx_data;
char            mqtt_cmd[32] = {0}; // 最新接收到的控制指令
uint8_t         mqtt_cmd_new = 0;   // 是否收到新的 MQTT 控制指令
uint32_t        last_mqtt_ping_time;


// DHT11变量
float temperature;
float humidity;
uint32_t last_tick_time;

// RC522变量
uint8_t card_id[4];
uint8_t rc522_ver;
uint8_t card_valid;
static uint8_t car_unlocked = 0;
static const uint8_t authorized_uids[][4] = {
  {0x7A, 0x1F, 0xBF, 0x81}
};

// MQ2变量
uint16_t mq2_adc;
float mq2_ppm;

// 菜单与 UI 显示数据
MenuData_t menu_data;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
// DHT11测试函数（每 2000ms 采样一次，避免每圈 HAL_Delay(20) 和关中断阻塞串口）
void DHT11_Test()
{
	static uint32_t last_dht_tick = 0;
	static uint8_t dht_inited = 0;
	uint32_t now = HAL_GetTick();
	if (dht_inited && (now - last_dht_tick < 2000U))
	{
		return;
	}
	dht_inited = 1;
	last_dht_tick = now;

	DHT11_Read_TempAndHumi(&temperature, &humidity);
	OLED_ShowDouble(1, 1, temperature, 3, 1, 12, 0);
	OLED_ShowDouble(1, 3, humidity, 3, 1, 12, 0);
}

// TFT测试函数
void TFT_Test(){
	TFT_Clear(BLACK);
	TFT_ShowString(10, 10, WHITE, BLACK, "ST7735S Ready");
	TFT_ShowNumber(10, 30, GREEN, BLACK, 12345);
	TFT_DrawCircle(64, 80, 20, RED);
	TFT_DrawRect(20, 110, 88, 30, BLUE);
	TFT_DrawLine(1, 1, 100, 1, YELLOW);
}

/* ESP-01S 与 MQTT 模块测试函数 */
void ESP01S_Test(void)
{
  static int8_t last_oled_state = -1;

  // 若 USART1 意外退出接收状态，及时恢复单字节中断接收
  if (ESP01S_USART.RxState == HAL_UART_STATE_READY)
  {
    HAL_UART_Receive_IT(&ESP01S_USART, &ESP01S_ReceiveHandle.rx_byte, 1);
  }

  if (esp_status == ESP01S_OK)
  {
    if (mqtt_status == MQTT_OK)
    {
      if (last_oled_state != 1)
      {
        last_oled_state = 1;
        OLED_ShowString(1, 5, "MQTT: OK  ", 12, 0);
      }

      // 定时 2 秒向 sweep_car_b/sensor 主题发布传感器 JSON 数据（包含温湿度、烟雾与卡号）
      if (HAL_GetTick() - last_tick_time >= 2000)
      {
        last_tick_time = HAL_GetTick();
        char msg[128];
        if (card_valid)
        {
          snprintf(msg, sizeof(msg), "{\"temp\":%.1f,\"humi\":%.1f,\"smoke\":%.1f,\"card\":\"%02X%02X%02X%02X\"}", 
                   temperature, humidity, mq2_ppm, 
                   card_id[0], card_id[1], card_id[2], card_id[3]);
        }
        else
        {
          snprintf(msg, sizeof(msg), "{\"temp\":%.1f,\"humi\":%.1f,\"smoke\":%.1f,\"card\":\"\"}", 
                   temperature, humidity, mq2_ppm);
        }
        MQTT_Publish("sweep_car_b/sensor", msg);
      }

      // 定时 30 秒发送 MQTT 心跳保活报文
      if (HAL_GetTick() - last_mqtt_ping_time >= 30000)
      {
        last_mqtt_ping_time = HAL_GetTick();
        MQTT_Ping();
      }
    }
    else if (last_oled_state != 2)
    {
      last_oled_state = 2;
      OLED_ShowString(1, 5, "MQTT Err  ", 12, 0);
    }
		
    // 类似 ESP01S_ReadData 规范封装，内部自动处理协议解析、超时与缓冲区清理
    char ctrl_cmd[32] = {0};
    if (MQTT_ReadData(ctrl_cmd, sizeof(ctrl_cmd)) > 0)
    {
      strncpy(mqtt_cmd, ctrl_cmd, sizeof(mqtt_cmd) - 1);
      mqtt_cmd[sizeof(mqtt_cmd) - 1] = '\0';
      mqtt_cmd_new = 1;
      OLED_ShowString(1, 7, "CMD:          ", 12, 0); // 先清空该行防重影
      OLED_ShowString(30, 7, ctrl_cmd, 12, 0);        // 实时显示收到的控制指令
    }
  }
  else if (last_oled_state != 3)
  {
    last_oled_state = 3;
    // 如果失败，屏幕会直接显示错误码（如 3 代表 WiFi 连不上，6 代表 TCP 连不上）
    OLED_ShowString(1, 5, "WiFi Err:", 12, 0);
    OLED_ShowNum(60, 5, esp_status, 1, 12, 0);
  }
}



// RC522模块测试函数 (仅获取固件版本)
void RC522_Test(void)
{
  rc522_ver = ReadRawRC(VersionReg);
}

static uint8_t RFID_IsAuthorized(const uint8_t *uid)
{
  for (size_t index = 0; index < sizeof(authorized_uids) / sizeof(authorized_uids[0]); ++index)
  {
    if (memcmp(uid, authorized_uids[index], sizeof(authorized_uids[index])) == 0)
      return 1;
  }
  return 0;
}

// 一次放卡只切换一次。连续确认无卡后，才允许下一次刷卡。
static void RFID_Process(void)
{
  static uint8_t swipe_consumed;
  static uint8_t empty_scans;
  static uint32_t empty_since;
  uint8_t uid[sizeof(card_id)];
  uint8_t status = PcdRequest(PICC_REQALL, uid);

  if (status == MI_NOTAGERR)
  {
    if (!swipe_consumed) return;
    uint32_t now = HAL_GetTick();
    if (empty_scans == 0U) empty_since = now;
    if (empty_scans < RFID_RELEASE_SCANS) ++empty_scans;
    if (empty_scans >= RFID_RELEASE_SCANS && now - empty_since >= RFID_RELEASE_MS)
      swipe_consumed = 0;
    return;
  }

  // 寻卡异常或 UID 读取失败都不能作为移卡依据。
  empty_scans = 0;
  if (status != MI_OK) return;
  menu_data.uid_read_failed = (PcdAnticoll(uid) != MI_OK);
  if (menu_data.uid_read_failed)
  {
    car_unlocked = 0;
    card_valid = 0;
    swipe_consumed = 1;
    return;
  }
  PcdHalt();

  card_valid = 1;
  memcpy(card_id, uid, sizeof(card_id));
  if (!RFID_IsAuthorized(uid))
    car_unlocked = 0;  // 保留原有行为：非白名单卡锁车
  else if (!swipe_consumed)
    car_unlocked = !car_unlocked;
  swipe_consumed = 1;
}

// MQ2烟雾传感器测试函数（每 500ms 采样一次，单次平均同时算出 ADC 与 PPM，避免每圈死等 40ms）
void MQ2_Test ( void )
{
	static uint32_t last_mq2_tick = 0;
	static uint8_t mq2_inited = 0;
	uint32_t now = HAL_GetTick();
	if (mq2_inited && (now - last_mq2_tick < 500U))
	{
		return;
	}
	mq2_inited = 1;
	last_mq2_tick = now;

	mq2_adc = MQ2_Get_Average_ADC(5);
	mq2_ppm = MQ2_Calculate_PPM_From_ADC(mq2_adc);
}

// 双机通信串口测试函数（仅在收到新 MQTT 指令时转发一次）
void COMM_Test(){
	if(!mqtt_cmd_new) return;
	mqtt_cmd_new = 0;

	// 注意：STOP_SWEEP 必须在 STOP 之前判断，避免前 4 字节误匹配 STOP
	if(strncmp(mqtt_cmd, "STOP_SWEEP", 10) == 0) COMM_Transmit(STOP_SWEEP);
	else if(strncmp(mqtt_cmd, "STOP", 4) == 0) COMM_Transmit(STOP);
	else if(!car_unlocked || COMM_ConfirmedState() != COMM_UNLOCK) return;
	else if(strncmp(mqtt_cmd, "START_SWEEP", 11) == 0) COMM_Transmit(START_SWEEP);
	else if(strncmp(mqtt_cmd, "FORWARD", 7) == 0) COMM_Transmit(FORWARD);
	else if(strncmp(mqtt_cmd, "BACKWARD", 8) == 0) COMM_Transmit(BACKWARD);
	else if(strncmp(mqtt_cmd, "LEFT", 4) == 0) COMM_Transmit(LEFT);
	else if(strncmp(mqtt_cmd, "RIGHT", 5) == 0) COMM_Transmit(RIGHT);
}

// 菜单数据统一整合赋值函数
void Menu_Data_Update(void)
{
  menu_data.temp = temperature;
  menu_data.humi = humidity;
  menu_data.smoke_adc = mq2_adc;
  menu_data.smoke_ppm = mq2_ppm;
  menu_data.rc522_ver = rc522_ver;
  menu_data.rc522_ok = (rc522_ver != 00 && rc522_ver != 0xFF) ? 1 : 0;
  menu_data.card_valid = card_valid;
  menu_data.car_unlocked = car_unlocked;
  menu_data.drive_state = COMM_ConfirmedState();
  COMM_GetStats(&menu_data.sent_count, &menu_data.ack_count, &menu_data.tx_state);
  memcpy(menu_data.card_id, card_id, 4);
  menu_data.esp_status = (uint8_t)esp_status;
  menu_data.wifi_rx_data = rx_data;
  strncpy(menu_data.cmd, mqtt_cmd, sizeof(menu_data.cmd) - 1);
  menu_data.cmd[sizeof(menu_data.cmd) - 1] = '\0';
}

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  MX_SPI2_Init();
  MX_SPI1_Init();
  MX_ADC1_Init();
  MX_USART2_UART_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  // ESP01S与MQTT模块初始化
  esp_status = ESP01S_Init();
  if (esp_status == ESP01S_OK)
  {
    mqtt_status = MQTT_Init("STM32_MCU_B_Car_01");
    if (mqtt_status == MQTT_OK)
    {
      mqtt_status = MQTT_Subscribe("sweep_car_b/control"); // 订阅下发控制主题并等待 Broker 确认
    }
  }

  // DHT11温湿度传感器初始化
  DHT11_Init();

  // OLED初始化
  OLED_Init();
  OLED_Clear();

  // TFT初始化
  TFT_Init();

  // RC522初始化 (基于rcc.c)
  PcdReset();
  M500PcdConfigISOType('A');

  // MQ2烟雾传感器初始化
  MQ2_Init();

  // 蜂鸣器初始化（默认静音）
  BUZZER_Init();

  // 菜单系统初始化 (清屏并绘制静态框架)
  Menu_Init();
	
	// 双机通信串口与 K230 视觉串口初始化
	COMM_Init();
	COMM_VisionInit();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 1. 最高优先级：每圈无阻塞轮询 MQTT 下发与双机串口转发/状态同步
    ESP01S_Test();
    COMM_Sync(car_unlocked);
    COMM_Test();
    COMM_VisionForward(car_unlocked);

    // 2. 分频采集传感器与 RFID（消除每圈阻塞，降低响应延迟）
    DHT11_Test(); // 内部 2000ms 分频
    MQ2_Test();   // 内部 500ms 分频
    BUZZER_AlarmCheck(mq2_ppm, temperature);

    static uint32_t last_rfid_tick = 0;
    if (HAL_GetTick() - last_rfid_tick >= 100U)
    {
      last_rfid_tick = HAL_GetTick();
      RC522_Test();
      RFID_Process();
    }

    // 3. 定时刷新 TFT UI 界面（配合脏行缓存，内容不变的行不写 SPI）
    static uint32_t last_ui_tick = 0;
    if (HAL_GetTick() - last_ui_tick >= 100U)
    {
      last_ui_tick = HAL_GetTick();
      Menu_Data_Update();
      Menu_Update(&menu_data);
    }

		
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
//接收中断回调函数
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    ESP01S_UART_RxCallback(huart); // ESP01S接收中断回调
  }
	if (huart->Instance == USART2)
	{
		COMM_Receive(); // 双机通信串口接收中断回调
	}
	if (huart->Instance == USART3)
	{
		COMM_VisionReceive(); // K230 视觉串口接收中断回调
	}
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
