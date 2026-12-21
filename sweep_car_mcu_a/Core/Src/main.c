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
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "control.h"
#include "avoid.h"
#include "motor.h"
#include "encoder.h"
#include "brush.h"
#include "mpu6050_plus.h"
#include "speed.h"
#include "position.h"
#include "angle.h"
#include "vl53l1x.h"
#include "hcsr04.h"
#include "oled.h"
#include "comm.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint8_t oled_ready;
// MPU6050变量
EulerAngles_t euler;
float roll, pitch, yaw;

// HCSR04变量
float distance = 0;
uint32_t last_dist_time = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void COMM_OLED_Test(void)
{
    static uint32_t last_refresh;
    static const char *const commands[] = {
        [0] = "--", [FORWARD] = "FORWARD", [BACKWARD] = "BACKWARD",
        [STOP] = "STOP", [LEFT] = "LEFT", [RIGHT] = "RIGHT"
    };
    if (!oled_ready || HAL_GetTick() - last_refresh < 250U)
        return;
    last_refresh = HAL_GetTick();

    COMM_RxStatus status = COMM_GetRxStatus();
    char line[22];
    const char *link = !status.state ? "WAIT" :
        HAL_GetTick() - status.state_tick >= COMM_TIMEOUT_MS ? "TIMEOUT" : "ONLINE";
    snprintf(line, sizeof(line), "B:%-7s RX:%06lu", link,
             (unsigned long)(status.state_count % 1000000U));
    OLED_ShowString(0, 0, line, 12, 0);
    if (status.state)
        snprintf(line, sizeof(line), "RX: %-6s 0x%02X", status.state == COMM_UNLOCK ? "UNLOCK" : "LOCK", status.state);
    else
        snprintf(line, sizeof(line), "RX: --         ");
    OLED_ShowString(0, 2, line, 12, 0);
    OLED_ShowString(0, 4, COMM_IsUnlocked() ? "A: UNLOCKED" : "A: LOCKED  ", 16, 0);
    snprintf(line, sizeof(line), "CMD: %-8s", commands[status.command]);
    OLED_ShowString(0, 6, line, 16, 0);
    OLED_ShowDouble(1, 1, HCSR04_GetDistanceById(0), 3, 3, 12, 0);
    OLED_ShowDouble(1, 3, HCSR04_GetDistanceById(1), 3, 3, 12, 0);
}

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
  MX_TIM4_Init();
  MX_TIM2_Init();
  MX_USART3_UART_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  // MOTOR初始化
  MOTOR_Init();

  // ENCODER初始化
  ENCODER_Init();
	
	// 边刷电机初始化
	BRUSH_Init();
  BRUSH_SetSpeed(0, 0);

  // MPU6050初始化
//  while (MPU6050_Init() != 0);
//  MPU6050_Calibrate(200);

  // 闭环控制初始化
	// CONTROL_Init();

	// VL53L1X初始化
//	while (VL53L1X_Init() != 0);
//	VL53L1X_GetDistance();

  // HCSR04初始化
  HCSR04_Init();

  // OLED初始化
  if (HAL_I2C_IsDeviceReady(&hi2c1, 0x78, 2, 10) == HAL_OK)
  {
    OLED_Init();
    OLED_Clear();
    oled_ready = 1;
  }
	
	// 双击通信初始化
  COMM_Init();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	// 速度环测试
	// CONTROL_Speed(100);

	// 位置环测试
	// CONTROL_Position(1000);

	// 角度环测试
	// CONTROL_Angle(0);
	
	// CONTROL_GoStraight(100);
	
 	// CONTROL_TurnRelativeAngle(-90); 
	// CONTROL_TurnRelativeAngle(90); 
	
	// CONTROL_TurnAbsoluteAngle(0);
	
	// CONTROL_GoRelativePosition(300, 3000);
	
	// CONTROL_GoAbsolutePosition(300, 0);
	
//	CONTROL_TurnRelativeAngle(90);
//	CONTROL_GoRelativePosition(300, 600);
//	CONTROL_TurnRelativeAngle(-90);
//	CONTROL_GoRelativePosition(300, 600);
//	CONTROL_TurnRelativeAngle(-90);
//	CONTROL_GoRelativePosition(300, 600);
//	CONTROL_TurnRelativeAngle(-90);
//	CONTROL_GoRelativePosition(300, 600);

	// CONTROL_GoArc(300, 1000, 45);
	
  // OLED测试
  // OLED_ShowString(1,1,"hello,world",12,0);
  while (1)
  {
    // 编码器测速
//    OLED_ShowDouble(1, 1, ENCODER_GetLeftSpeed(), 4, 3, 12, 0);
//    OLED_ShowDouble(1, 3, ENCODER_GetLeftDistance(), 4, 3, 12, 0);
//    OLED_ShowDouble(1, 5, ENCODER_GetRightSpeed(), 4, 3, 12, 0);
//    OLED_ShowDouble(1, 7, ENCODER_GetRightDistance(), 4, 3, 12, 0);

    // MPU6050姿态更新
    // MPU6050_QuaternionUpdate();
//    MPU6050_GetEuler(&euler);
//    roll = euler.roll;
//    pitch = euler.pitch;
//    yaw = euler.yaw;
    // printf("%.2f, %.2f, %.2f\r\n", roll, pitch, yaw);

		// VL53L1X测距
//		uint16_t distance_mm = VL53L1X_GetDistance();
//		OLED_ShowDouble(60, 1, distance_mm / 10.0, 3, 1, 12, 0);
		
		// 双机通信指令处理
		COMM_Process();
		// COMM_Transmit();

		// 非阻塞双路超声波更新（可用 HCSR04_GetDistanceById(0/1) 获取最新距离）
		HCSR04_Update();

		COMM_OLED_Test();
		// 避障测试
		// CONTROL_AvoidObstacle(100);
    // HCSR04测距
    //		if (HAL_GetTick() - last_dist_time >= 60){
    //        last_dist_time = HAL_GetTick();
    //        distance = HCSR04_GetDistance();
    //				OLED_ShowDouble(1, 2, distance, 3, 3, 12, 0);
    //    }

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
}

/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == USART3)
	{
		COMM_Receive(); // 双机通信串口接收中断回调
	}
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	HCSR04_EXTI_Callback(GPIO_Pin); // 双路超声波 ECHO 双边沿外部中断回调
}

void HAL_TIM_OC_DelayElapsedCallback(TIM_HandleTypeDef *htim)
{
	if (htim->Instance == TIM4)
	{
		BRUSH_TIM_OC_Callback(htim); // TIM4 输出比较中断：生成 PA1/PA2 两路 50Hz 舵机 PWM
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
