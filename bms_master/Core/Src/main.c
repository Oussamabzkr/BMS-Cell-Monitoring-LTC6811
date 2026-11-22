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
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "spi_driver.h"
#include "ltc6811.h"
#include "bms_soc.h"
#include "bms_app.h"
#include "bms_can_pack.h"
#include "can_driver.h"
#include "bms_control.h"
#include "timing_dwt.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define BMS_MOCK_WHEN_NO_AFE  0   /* 1 = bring-up without the Blue Pill AFE */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;
LTC6811_PackData_t bms_pack;
BMS_SOC_State_t bms_soc;
BMS_AppState_t bms_app;
/* USER CODE BEGIN PV */
static uint32_t can_tx_failed = 0;
static Timing_Stat_t tm_start, tm_cells, tm_aux, tm_read, tm_loop;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
int _write(int file, char *ptr, int len) {
    HAL_UART_Transmit(&huart2, (uint8_t*)ptr, len, HAL_MAX_DELAY);
    return len;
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
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  LTC6811_Init();
  BMS_SOC_Init(&bms_soc);
  BMS_App_Init(&bms_app);
  {
      int st = CAN1_SelfTestLoopback();
      printf("[CAN] loopback self-test: %s (code %d)\r\n", st == 0 ? "PASS" : "FAIL", st);
      int ini = CAN1_Init(CAN_MODE_NORMAL);
      printf("[CAN] normal mode init: %s, bitrate = %lu bit/s (APB1 = %lu Hz)\r\n",
             ini == 0 ? "OK" : "FAILED", (unsigned long)CAN1_GetBitrateActual(),
             (unsigned long)HAL_RCC_GetPCLK1Freq());
  }

  printf("\r\n========================================\r\n");
  printf("[BMS MASTER] Application Layer Active (100 ms Cycle)\r\n");
  printf("========================================\r\n");

  Timing_Init();
  Timing_Reset(&tm_start); Timing_Reset(&tm_cells); Timing_Reset(&tm_aux);
  Timing_Reset(&tm_read);  Timing_Reset(&tm_loop);
  Timing_MarkInit();
  uint32_t last_cycle_tick = 0;
  uint32_t print_counter = 0;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
#if 0
  while (1)
    {
        uint32_t now = HAL_GetTick();

        if (now - last_cycle_tick >= 100) {
            last_cycle_tick = now;

            /* Populate Mock Voltages directly (bypassing SPI freeze) */
           // bms_pack.cell_count = 12;
            for (int i = 0; i < TOTAL_CELLS; i++) {
                bms_pack.cell_voltage_mv[i] = 3500 + (i * 10);
            }

            /* Broadcast CAN Frames (0x200, 0x201, 0x202, 0x203) */
            BMS_CAN_SendAll(&bms_pack, &bms_app, &bms_soc);

            print_counter++;
            if (print_counter >= 10) {
                print_counter = 0;
                printf("[F407 TX TICK] Broadcasting 4 CAN frames\r\n");
            }
        }
    }
#endif
//#if 0
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  BMS_Control_Poll(&bms_app);          /* A9: clear-faults control frame */
	  uint32_t now = HAL_GetTick();

	      /* Execute BMS Task Cycle every 100 ms */
	      if (now - last_cycle_tick >= 100) {
	          last_cycle_tick = now;

	          /* 1. Acquire cell voltages from the AFE (SPI) */
	          uint32_t t_loop0 = Timing_Now();
	          Timing_MarkReadHigh();                      /* logic analyzer: start of read cycle */
	          uint32_t t0 = Timing_Now();
	          LTC6811_StartCellADC();
	          uint32_t t1 = Timing_Now();
	          int read_status = LTC6811_ReadAllCells(&bms_pack);
	          uint32_t t2 = Timing_Now();
	          LTC6811_ReadAux(&bms_pack);
	          uint32_t t3 = Timing_Now();
	          Timing_MarkReadLow();                       /* logic analyzer: end of read cycle */
	          Timing_Add(&tm_start, t1 - t0);
	          Timing_Add(&tm_cells, t2 - t1);
	          Timing_Add(&tm_aux,   t3 - t2);
	          Timing_Add(&tm_read,  t3 - t0);

#if BMS_MOCK_WHEN_NO_AFE
	          /* Bring-up only: fake voltages when the AFE is absent. Keep at 0 for real tests,
	             otherwise CAN shows healthy values while COMM_LOSS is active. */
	          if (read_status != LTC6811_OK) {
	              for (int i = 0; i < TOTAL_CELLS; i++) bms_pack.cell_voltage_mv[i] = 3500 + (i * 10);
	          }
#endif

	          /* 2. Evaluate thresholds, faults, balancing (A-REQ-01..05) */
	          BMS_App_Process(&bms_app, &bms_pack, read_status);

	          /* 3. SOC update (only on valid data) */
	          if (read_status == LTC6811_OK) {
	              BMS_SOC_Update(&bms_soc, bms_pack.cell_voltage_mv);
	          }

	          /* 4. Publish AFTER evaluation, so the frame carries this cycle's result */
	          can_tx_failed += BMS_CAN_SendAll(&bms_pack, &bms_app, &bms_soc);
	          Timing_Add(&tm_loop, Timing_Now() - t_loop0);   /* whole 100 ms body, without the printf below */

	          /* 5. Print Debug Summary to USART2 every 1000 ms (10 cycles) */
	          print_counter++;
	          if (print_counter >= 10) {
	              print_counter = 0;

	              int p_soc_int = (int)bms_soc.pack_soc;
	              int p_soc_dec = (int)(bms_soc.pack_soc * 10.0f) % 10;

	              printf("\r\n--- BMS STATUS | SOC: %d.%d%% | FAULTS: 0x%02X | BALANCING: 0x%03X ---\r\n",
	                     p_soc_int, p_soc_dec, bms_app.fault_flags, bms_app.balancing_mask);

	              {
	                  CAN_Diag_t d; CAN1_GetDiag(&d);
	                  printf("[CAN] TEC=%u REC=%u LEC=%u busoff=%u passive=%u txfail=%lu\r\n",
	                         d.tec, d.rec, d.lec, d.bus_off, d.err_passive, (unsigned long)can_tx_failed);
	              }
	              if (tm_read.count >= TIMING_REPORT_N) {
	                  Timing_Print("start_adc", &tm_start);
	                  Timing_Print("read_cells", &tm_cells);
	                  Timing_Print("read_aux", &tm_aux);
	                  Timing_Print("READ_CYCLE", &tm_read);
	                  Timing_Print("loop_body", &tm_loop);
	                  Timing_Reset(&tm_start); Timing_Reset(&tm_cells); Timing_Reset(&tm_aux);
	                  Timing_Reset(&tm_read);  Timing_Reset(&tm_loop);
	              }
	              if (bms_app.fault_flags != 0) {
	                  printf("[FAULT DETECTED] ");
	                  if (bms_app.fault_flags & BMS_FAULT_OV)        printf("OV ");
	                  if (bms_app.fault_flags & BMS_FAULT_UV)        printf("UV ");
	                  if (bms_app.fault_flags & BMS_FAULT_OT)        printf("OT ");
	                  if (bms_app.fault_flags & BMS_FAULT_OPEN_WIRE) printf("OPEN_WIRE ");
	                  if (bms_app.fault_flags & BMS_FAULT_COMM_LOSS) printf("COMM_LOSS ");
	                  printf("\r\n");
	              }

	              for (int i = 0; i < TOTAL_CELLS; i++) {
	                  int c_soc_int = (int)bms_soc.cell_soc[i];
	                  int c_soc_dec = (int)(bms_soc.cell_soc[i] * 10.0f) % 10;
	                  uint8_t is_balancing = (bms_app.balancing_mask & (1 << i)) ? 1 : 0;

	                  printf("C%02d:%4lumV(%2d.%d%%)%s ",
	                         i + 1, (unsigned long)bms_pack.cell_voltage_mv[i],
	                         c_soc_int, c_soc_dec,
	                         is_balancing ? "[B]" : "   ");

	                  if ((i + 1) % 3 == 0) printf("\r\n");
	              }
	          }
	      }


  }
//#endif
}
  /* USER CODE END 3 */
/**
  * @brief System Clock Configuration
  * @retval None
  */

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
#if 1
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);

  /*Configure GPIO pin : PA6 */
  GPIO_InitStruct.Pin = GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}
#endif

/* USER CODE BEGIN 4 */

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
