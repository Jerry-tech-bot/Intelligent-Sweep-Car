/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define MOTOR_TIM htim2
#define ENCODER_E1A_CHANNEL TIM_CHANNEL_1
#define BRUSH_PWMB_CHANNEL TIM_CHANNEL_3
#define HCSR04_TIM htim4
#define ENCODER_E2B_CHANNEL TIM_CHANNEL_2
#define BRUSH_PWMA_CHANNEL TIM_CHANNEL_2
#define MOTOR_PWMA_CHANNEL TIM_CHANNEL_1
#define ENCODER_E2A_CHANNEL TIM_CHANNEL_1
#define MOTOR_PWMB_CHANNEL TIM_CHANNEL_4
#define ENCODER_E2_TIM htim3
#define ENCODER_E1_TIM htim1
#define ENCODER_E1B_CHANNEL TIM_CHANNEL_2
#define COMM_USART huart3
#define BRUSH_AIN1_Pin GPIO_PIN_13
#define BRUSH_AIN1_GPIO_Port GPIOC
#define BRUSH_AIN2_Pin GPIO_PIN_14
#define BRUSH_AIN2_GPIO_Port GPIOC
#define MOTOR_PWMA_Pin GPIO_PIN_0
#define MOTOR_PWMA_GPIO_Port GPIOA
#define BRUSH_PWMA_Pin GPIO_PIN_1
#define BRUSH_PWMA_GPIO_Port GPIOA
#define BRUSH_PWMB_Pin GPIO_PIN_2
#define BRUSH_PWMB_GPIO_Port GPIOA
#define MOTOR_PWMB_Pin GPIO_PIN_3
#define MOTOR_PWMB_GPIO_Port GPIOA
#define MOTOR_AIN1_Pin GPIO_PIN_4
#define MOTOR_AIN1_GPIO_Port GPIOA
#define MOTOR_AIN2_Pin GPIO_PIN_5
#define MOTOR_AIN2_GPIO_Port GPIOA
#define ENCODER_E2A_Pin GPIO_PIN_6
#define ENCODER_E2A_GPIO_Port GPIOA
#define ENCODER_E2B_Pin GPIO_PIN_7
#define ENCODER_E2B_GPIO_Port GPIOA
#define MOTOR_BIN1_Pin GPIO_PIN_0
#define MOTOR_BIN1_GPIO_Port GPIOB
#define MOTOR_BIN2_Pin GPIO_PIN_1
#define MOTOR_BIN2_GPIO_Port GPIOB
#define COMM_TX_Pin GPIO_PIN_10
#define COMM_TX_GPIO_Port GPIOB
#define COMM_RX_Pin GPIO_PIN_11
#define COMM_RX_GPIO_Port GPIOB
#define HCSR04_2_TRIG_Pin GPIO_PIN_12
#define HCSR04_2_TRIG_GPIO_Port GPIOB
#define HCSR04_2_ECHO_Pin GPIO_PIN_13
#define HCSR04_2_ECHO_GPIO_Port GPIOB
#define HCSR04_2_ECHO_EXTI_IRQn EXTI15_10_IRQn
#define ENCODER_E1A_Pin GPIO_PIN_8
#define ENCODER_E1A_GPIO_Port GPIOA
#define ENCODER_E1B_Pin GPIO_PIN_9
#define ENCODER_E1B_GPIO_Port GPIOA
#define VL53L1X_SCL_Pin GPIO_PIN_10
#define VL53L1X_SCL_GPIO_Port GPIOA
#define VL53L1X_SDA_Pin GPIO_PIN_11
#define VL53L1X_SDA_GPIO_Port GPIOA
#define VL53L1X_XSHUT_Pin GPIO_PIN_12
#define VL53L1X_XSHUT_GPIO_Port GPIOA
#define HCSR04_TRIG_Pin GPIO_PIN_4
#define HCSR04_TRIG_GPIO_Port GPIOB
#define HCSR04_ECHO_Pin GPIO_PIN_5
#define HCSR04_ECHO_GPIO_Port GPIOB
#define HCSR04_ECHO_EXTI_IRQn EXTI9_5_IRQn
#define MPU6050_SCL_Pin GPIO_PIN_6
#define MPU6050_SCL_GPIO_Port GPIOB
#define MPU6050_SDA_Pin GPIO_PIN_7
#define MPU6050_SDA_GPIO_Port GPIOB
#define OLED_SCL_Pin GPIO_PIN_8
#define OLED_SCL_GPIO_Port GPIOB
#define OLED_SDA_Pin GPIO_PIN_9
#define OLED_SDA_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
