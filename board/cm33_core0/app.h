/*
 * Copyright 2022 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef _APP_H_
#define _APP_H_

#include "board.h"
#include "fsl_ctimer.h"
#include "fsl_i3c.h"
#include "fsl_lpuart.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/*${macro:start}*/
#define APP_I2C_BASE       LPI2C2
#define APP_I2C_CLOCK_FREQ (CLOCK_GetLPFlexCommClkFreq(2U))

#define APP_I2C_P3T_BASE        LPI2C5
#define APP_I2C_P3T_CLOCK_FREQ  (CLOCK_GetLPFlexCommClkFreq(5U))
#define APP_I2C_P3T_BAUDRATE_HZ 100000U
#define APP_I2C_P3T_SENSOR_ADDR 0x48U

#define APP_FLEXSPI_NOR_BASE             FLEXSPI0
#define APP_FLEXSPI_NOR_PORT             kFLEXSPI_PortA1
#define APP_FLEXSPI_NOR_AMBA_BASE        0x80000000U
#define APP_FLEXSPI_NOR_SIZE_BYTES       (8U * 1024U * 1024U)
#define APP_FLEXSPI_NOR_SIZE_KB          (APP_FLEXSPI_NOR_SIZE_BYTES / 1024U)
#define APP_FLEXSPI_NOR_SECTOR_SIZE      0x1000U
#define APP_FLEXSPI_NOR_PAGE_SIZE        256U
#define APP_FLEXSPI_NOR_TEST_OFFSET      (APP_FLEXSPI_NOR_SIZE_BYTES - APP_FLEXSPI_NOR_SECTOR_SIZE)
#define APP_FLEXSPI_NOR_ROOT_CLOCK_HZ    75000000U

#define APP_SPI_BASE             LPSPI1
#define APP_SPI_CLOCK_FREQ       (CLOCK_GetLPFlexCommClkFreq(1U))
#define APP_SPI_PCS_FOR_INIT     kLPSPI_Pcs0
#define APP_SPI_PCS_FOR_TRANSFER kLPSPI_MasterPcs0

#define APP_CTIMER          CTIMER0
#define APP_CTIMER_CLK_FREQ CLOCK_GetCTimerClkFreq(0U)
#define APP_CTIMER_MAT_OUT  kCTIMER_Match_0

#define APP_RGB_PWM_RED_TIMER        CTIMER0
#define APP_RGB_PWM_GREEN_TIMER      CTIMER0
#define APP_RGB_PWM_BLUE_TIMER       CTIMER1
#define APP_RGB_PWM_RED_MATCH        kCTIMER_Match_0
#define APP_RGB_PWM_GREEN_MATCH      kCTIMER_Match_3
#define APP_RGB_PWM_BLUE_MATCH       kCTIMER_Match_0
#define APP_RGB_PWM_CTIMER0_PERIOD   kCTIMER_Match_1
#define APP_RGB_PWM_CTIMER1_PERIOD   kCTIMER_Match_3
#define APP_RGB_PWM_CTIMER0_CLK_FREQ CLOCK_GetCTimerClkFreq(0U)
#define APP_RGB_PWM_CTIMER1_CLK_FREQ CLOCK_GetCTimerClkFreq(1U)

#define APP_UART_BASE     ((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR)
#define APP_UART_CLK_FREQ CLOCK_GetLPFlexCommClkFreq(BOARD_DEBUG_UART_INSTANCE)

#define APP_WAKEUP_BUTTON_GPIO          GPIO0
#define APP_WAKEUP_BUTTON_GPIO_PIN      23U
#define APP_WAKEUP_BUTTON_PRESSED_LEVEL 0U

#define APP_TSI_TOUCH_BASE         TSI0
#define APP_TSI_TOUCH_CHANNEL      BOARD_TSI_ELECTRODE_1
#define APP_TSI_TOUCH_DELTA        25U
#define APP_TSI_TOUCH_SCAN_TIMEOUT 1000000U

#define APP_I3C_P3T_MASTER             I3C1
#define APP_I3C_P3T_CLOCK_FREQ         CLOCK_GetI3cClkFreq(1U)
#define APP_I3C_P3T_SENSOR_STATIC_ADDR 0x48U
#define APP_I3C_P3T_SENSOR_DYNAMIC_ADDR 0x08U
#define APP_I3C_P3T_I2C_BAUDRATE       100000U
#define APP_I3C_P3T_OD_BAUDRATE        625000U
#define APP_I3C_P3T_PP_BAUDRATE        1250000U

/*${macro:end}*/

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
/*${prototype:start}*/
void BOARD_InitHardware(void);
void APP_InitRedLedGpioPin(void);
void APP_InitRgbLedPins(void);
void APP_InitRgbPwmLedPins(void);
void APP_InitCtimer0Match0Pin(void);
void APP_InitWakeupButtonGpioPin(void);
void APP_InitP3t1755I3cPins(void);
void APP_InitP3t1755I2cPins(void);
void APP_InitFlexspiNorPins(void);
/*${prototype:end}*/

#endif /* _APP_H_ */
