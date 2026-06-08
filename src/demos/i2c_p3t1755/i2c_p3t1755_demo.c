/*
 * P3T1755 temperature sensor validation demo using I2C mode on LPI2C5.
 */

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"

#include "app.h"
#include "fsl_debug_console.h"
#include "fsl_lpi2c.h"
#include "fsl_p3t1755.h"

static p3t1755_handle_t s_p3t1755Handle;

static status_t i2c_write_sensor(uint8_t deviceAddress, uint32_t regAddress, uint8_t *regData, size_t dataSize)
{
    lpi2c_master_transfer_t transfer = {0};

    transfer.flags = kLPI2C_TransferDefaultFlag;
    transfer.slaveAddress = deviceAddress;
    transfer.direction = kLPI2C_Write;
    transfer.subaddress = regAddress;
    transfer.subaddressSize = 1U;
    transfer.data = regData;
    transfer.dataSize = dataSize;

    return LPI2C_MasterTransferBlocking(APP_I2C_P3T_BASE, &transfer);
}

static status_t i2c_read_sensor(uint8_t deviceAddress, uint32_t regAddress, uint8_t *regData, size_t dataSize)
{
    lpi2c_master_transfer_t transfer = {0};

    transfer.flags = kLPI2C_TransferDefaultFlag;
    transfer.slaveAddress = deviceAddress;
    transfer.direction = kLPI2C_Read;
    transfer.subaddress = regAddress;
    transfer.subaddressSize = 1U;
    transfer.data = regData;
    transfer.dataSize = dataSize;

    return LPI2C_MasterTransferBlocking(APP_I2C_P3T_BASE, &transfer);
}

static void print_temperature(double temperature)
{
    int32_t milliC = (int32_t)(temperature * 1000.0);
    int32_t absMilliC = (milliC < 0) ? -milliC : milliC;
    int32_t whole = absMilliC / 1000;
    int32_t frac = absMilliC % 1000;
    const char *sign = (milliC < 0) ? "-" : "";

    if (frac < 10)
    {
        PRINTF("Temperature: %s%d.00%d C\r\n", sign, (int)whole, (int)frac);
    }
    else if (frac < 100)
    {
        PRINTF("Temperature: %s%d.0%d C\r\n", sign, (int)whole, (int)frac);
    }
    else
    {
        PRINTF("Temperature: %s%d.%d C\r\n", sign, (int)whole, (int)frac);
    }
}

static uint32_t scan_i2c5_once(void)
{
    uint32_t foundCount = 0U;

    PRINTF("LPI2C5 scan: ");

    for (uint8_t address = 0x08U; address <= 0x77U; address++)
    {
        lpi2c_master_transfer_t transfer = {0};

        transfer.flags = kLPI2C_TransferDefaultFlag;
        transfer.slaveAddress = address;
        transfer.direction = kLPI2C_Write;

        if (LPI2C_MasterTransferBlocking(APP_I2C_P3T_BASE, &transfer) == kStatus_Success)
        {
            PRINTF("0x%x ", address);
            foundCount++;
        }
    }

    if (foundCount == 0U)
    {
        PRINTF("no device");
    }

    PRINTF("\r\n");
    return foundCount;
}

void i2c_p3t1755_demo_task(void *pvParameters)
{
    (void)pvParameters;

    lpi2c_master_config_t masterConfig;
    p3t1755_config_t p3t1755Config;
    status_t result;

    APP_InitP3t1755I2cPins();

    PRINTF("I2C P3T1755 validation demo.\r\n");
    PRINTF("LPI2C5 pins: PIO1_16=FC5_P0, PIO1_17=FC5_P1, no I3C PUR.\r\n");
    PRINTF("P3T1755 fixed I2C addr=0x%x\r\n", APP_I2C_P3T_SENSOR_ADDR);

    LPI2C_MasterGetDefaultConfig(&masterConfig);
    masterConfig.baudRate_Hz = APP_I2C_P3T_BAUDRATE_HZ;
    masterConfig.debugEnable = true;
    LPI2C_MasterInit(APP_I2C_P3T_BASE, &masterConfig, APP_I2C_P3T_CLOCK_FREQ);

    p3t1755Config.writeTransfer = i2c_write_sensor;
    p3t1755Config.readTransfer = i2c_read_sensor;
    p3t1755Config.sensorAddress = APP_I2C_P3T_SENSOR_ADDR;
    p3t1755Config.oneshotMode = false;

    scan_i2c5_once();
    PRINTF("If 0x48 is missing after running the I3C demo, power-cycle the board once and test again.\r\n");

    result = P3T1755_Init(&s_p3t1755Handle, &p3t1755Config);
    PRINTF("P3T1755 I2C init status=%d\r\n", result);

    for (;;)
    {
        double temperature = 0.0;

        result = P3T1755_ReadTemperature(&s_p3t1755Handle, &temperature);
        if (result == kStatus_Success)
        {
            print_temperature(temperature);
        }
        else
        {
            PRINTF("P3T1755 I2C read temperature failed, status=%d\r\n", result);
        }

        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}
