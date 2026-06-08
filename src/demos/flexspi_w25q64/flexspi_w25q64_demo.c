/*
 * W25Q64JVSSIQ onboard QSPI NOR flash validation demo using FlexSPI IP commands.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "app.h"
#include "fsl_clock.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "fsl_flexspi.h"

#define NOR_LUT_SEQ_IDX_READ          0U
#define NOR_LUT_SEQ_IDX_READ_STATUS   1U
#define NOR_LUT_SEQ_IDX_WRITE_ENABLE  2U
#define NOR_LUT_SEQ_IDX_READ_ID       3U
#define NOR_LUT_SEQ_IDX_ERASE_SECTOR  5U
#define NOR_LUT_SEQ_IDX_PAGE_PROGRAM  7U
#define NOR_LUT_SEQ_IDX_RESET_ENABLE  8U
#define NOR_LUT_SEQ_IDX_RESET_MEMORY  9U
#define NOR_LUT_LENGTH                40U
#define NOR_BUSY_TIMEOUT_LOOPS        1000000U
#define W25Q64_WINBOND_JEDEC_ID0      0xEFU

SDK_ALIGN(static uint8_t s_programBuffer[APP_FLEXSPI_NOR_PAGE_SIZE], 4);
SDK_ALIGN(static uint8_t s_readBuffer[APP_FLEXSPI_NOR_PAGE_SIZE], 4);
SDK_ALIGN(static uint8_t s_erasedBuffer[APP_FLEXSPI_NOR_PAGE_SIZE], 4);

static const uint8_t s_demoPattern[] = {0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U, 0x88U, 0x99U};

static const uint32_t s_w25q64Lut[NOR_LUT_LENGTH] = {
    /* Standard read data, command 0x03, 24-bit address, 1-bit data. */
    [4U * NOR_LUT_SEQ_IDX_READ] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x03,
                        kFLEXSPI_Command_RADDR_SDR, kFLEXSPI_1PAD, 0x18),
    [4U * NOR_LUT_SEQ_IDX_READ + 1U] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_READ_SDR, kFLEXSPI_1PAD, 0x00,
                        kFLEXSPI_Command_STOP, kFLEXSPI_1PAD, 0x00),

    /* Read status register-1, command 0x05. */
    [4U * NOR_LUT_SEQ_IDX_READ_STATUS] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x05,
                        kFLEXSPI_Command_READ_SDR, kFLEXSPI_1PAD, 0x00),

    /* Write enable, command 0x06. */
    [4U * NOR_LUT_SEQ_IDX_WRITE_ENABLE] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x06,
                        kFLEXSPI_Command_STOP, kFLEXSPI_1PAD, 0x00),

    /* JEDEC ID, command 0x9F. */
    [4U * NOR_LUT_SEQ_IDX_READ_ID] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x9F,
                        kFLEXSPI_Command_READ_SDR, kFLEXSPI_1PAD, 0x00),

    /* 4KB sector erase, command 0x20, 24-bit address. */
    [4U * NOR_LUT_SEQ_IDX_ERASE_SECTOR] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x20,
                        kFLEXSPI_Command_RADDR_SDR, kFLEXSPI_1PAD, 0x18),

    /* Page program, command 0x02, 24-bit address, 1-bit data. */
    [4U * NOR_LUT_SEQ_IDX_PAGE_PROGRAM] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x02,
                        kFLEXSPI_Command_RADDR_SDR, kFLEXSPI_1PAD, 0x18),
    [4U * NOR_LUT_SEQ_IDX_PAGE_PROGRAM + 1U] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_WRITE_SDR, kFLEXSPI_1PAD, 0x00,
                        kFLEXSPI_Command_STOP, kFLEXSPI_1PAD, 0x00),

    /* Software reset pair: 0x66 then 0x99. */
    [4U * NOR_LUT_SEQ_IDX_RESET_ENABLE] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x66,
                        kFLEXSPI_Command_STOP, kFLEXSPI_1PAD, 0x00),
    [4U * NOR_LUT_SEQ_IDX_RESET_MEMORY] =
        FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x99,
                        kFLEXSPI_Command_STOP, kFLEXSPI_1PAD, 0x00),
};

static flexspi_device_config_t s_deviceConfig = {
    .flexspiRootClk       = APP_FLEXSPI_NOR_ROOT_CLOCK_HZ,
    .flashSize            = APP_FLEXSPI_NOR_SIZE_KB,
    .CSIntervalUnit       = kFLEXSPI_CsIntervalUnit1SckCycle,
    .CSInterval           = 2,
    .CSHoldTime           = 3,
    .CSSetupTime          = 3,
    .dataValidTime        = 2,
    .columnspace          = 0,
    .enableWordAddress    = false,
    .AWRSeqIndex          = NOR_LUT_SEQ_IDX_PAGE_PROGRAM,
    .AWRSeqNumber         = 1,
    .ARDSeqIndex          = NOR_LUT_SEQ_IDX_READ,
    .ARDSeqNumber         = 1,
    .AHBWriteWaitUnit     = kFLEXSPI_AhbWriteWaitUnit2AhbCycle,
    .AHBWriteWaitInterval = 0,
    .enableWriteMask      = false,
};

static status_t flexspi_command(uint32_t address, uint32_t seqIndex)
{
    flexspi_transfer_t transfer = {0};

    transfer.deviceAddress = address;
    transfer.port = APP_FLEXSPI_NOR_PORT;
    transfer.cmdType = kFLEXSPI_Command;
    transfer.SeqNumber = 1U;
    transfer.seqIndex = seqIndex;

    return FLEXSPI_TransferBlocking(APP_FLEXSPI_NOR_BASE, &transfer);
}

static status_t flexspi_read(uint32_t address, uint8_t *data, uint32_t dataSize)
{
    flexspi_transfer_t transfer = {0};

    transfer.deviceAddress = address;
    transfer.port = APP_FLEXSPI_NOR_PORT;
    transfer.cmdType = kFLEXSPI_Read;
    transfer.SeqNumber = 1U;
    transfer.seqIndex = NOR_LUT_SEQ_IDX_READ;
    transfer.data = (uint32_t *)data;
    transfer.dataSize = dataSize;

    return FLEXSPI_TransferBlocking(APP_FLEXSPI_NOR_BASE, &transfer);
}

static status_t flexspi_read_id(uint8_t id[3])
{
    SDK_ALIGN(uint8_t rawId[4], 4) = {0};
    flexspi_transfer_t transfer = {0};
    status_t status;

    transfer.deviceAddress = 0U;
    transfer.port = APP_FLEXSPI_NOR_PORT;
    transfer.cmdType = kFLEXSPI_Read;
    transfer.SeqNumber = 1U;
    transfer.seqIndex = NOR_LUT_SEQ_IDX_READ_ID;
    transfer.data = (uint32_t *)rawId;
    transfer.dataSize = 3U;

    status = FLEXSPI_TransferBlocking(APP_FLEXSPI_NOR_BASE, &transfer);
    id[0] = rawId[0];
    id[1] = rawId[1];
    id[2] = rawId[2];

    return status;
}

static status_t flexspi_read_status(uint8_t *statusValue)
{
    uint32_t rawStatus = 0U;
    flexspi_transfer_t transfer = {0};
    status_t status;

    transfer.deviceAddress = 0U;
    transfer.port = APP_FLEXSPI_NOR_PORT;
    transfer.cmdType = kFLEXSPI_Read;
    transfer.SeqNumber = 1U;
    transfer.seqIndex = NOR_LUT_SEQ_IDX_READ_STATUS;
    transfer.data = &rawStatus;
    transfer.dataSize = 1U;

    status = FLEXSPI_TransferBlocking(APP_FLEXSPI_NOR_BASE, &transfer);
    *statusValue = (uint8_t)rawStatus;

    return status;
}

static status_t flexspi_wait_not_busy(void)
{
    uint8_t statusValue = 0U;

    for (uint32_t i = 0U; i < NOR_BUSY_TIMEOUT_LOOPS; i++)
    {
        status_t status = flexspi_read_status(&statusValue);
        if (status != kStatus_Success)
        {
            return status;
        }

        if ((statusValue & 0x01U) == 0U)
        {
            return kStatus_Success;
        }
    }

    return kStatus_Timeout;
}

static status_t flexspi_write_enable(void)
{
    status_t status = flexspi_command(0U, NOR_LUT_SEQ_IDX_WRITE_ENABLE);
    if (status != kStatus_Success)
    {
        return status;
    }

    return flexspi_wait_not_busy();
}

static status_t flexspi_erase_sector(uint32_t address)
{
    status_t status = flexspi_write_enable();
    if (status != kStatus_Success)
    {
        return status;
    }

    status = flexspi_command(address, NOR_LUT_SEQ_IDX_ERASE_SECTOR);
    if (status != kStatus_Success)
    {
        return status;
    }

    return flexspi_wait_not_busy();
}

static status_t flexspi_page_program(uint32_t address, const uint8_t *data, uint32_t dataSize)
{
    flexspi_transfer_t transfer = {0};
    status_t status = flexspi_write_enable();
    if (status != kStatus_Success)
    {
        return status;
    }

    transfer.deviceAddress = address;
    transfer.port = APP_FLEXSPI_NOR_PORT;
    transfer.cmdType = kFLEXSPI_Write;
    transfer.SeqNumber = 1U;
    transfer.seqIndex = NOR_LUT_SEQ_IDX_PAGE_PROGRAM;
    transfer.data = (uint32_t *)data;
    transfer.dataSize = dataSize;

    status = FLEXSPI_TransferBlocking(APP_FLEXSPI_NOR_BASE, &transfer);
    if (status != kStatus_Success)
    {
        return status;
    }

    return flexspi_wait_not_busy();
}

static void print_hex_byte(uint8_t value)
{
    if (value < 0x10U)
    {
        PRINTF("0%x", value);
    }
    else
    {
        PRINTF("%x", value);
    }
}

static void print_hex_dump(const uint8_t *data, uint32_t dataSize)
{
    for (uint32_t i = 0U; i < dataSize; i++)
    {
        print_hex_byte(data[i]);
        PRINTF(" ");
    }
    PRINTF("\r\n");
}

static void flexspi_w25q64_init(void)
{
    flexspi_config_t config;

    APP_InitFlexspiNorPins();

    CLOCK_SetClkDiv(kCLOCK_DivFlexspiClk, 2U);
    CLOCK_AttachClk(kPLL0_to_FLEXSPI);

    FLEXSPI_GetDefaultConfig(&config);
    config.rxSampleClock = kFLEXSPI_ReadSampleClkLoopbackFromDqsPad;
    config.ahbConfig.enableAHBPrefetch = false;
    config.ahbConfig.enableAHBBufferable = false;
    config.ahbConfig.enableReadAddressOpt = false;
    config.ahbConfig.enableAHBCachable = false;

    FLEXSPI_Init(APP_FLEXSPI_NOR_BASE, &config);
    FLEXSPI_SetFlashConfig(APP_FLEXSPI_NOR_BASE, &s_deviceConfig, APP_FLEXSPI_NOR_PORT);
    FLEXSPI_UpdateLUT(APP_FLEXSPI_NOR_BASE, 0U, s_w25q64Lut, NOR_LUT_LENGTH);
    FLEXSPI_SoftwareReset(APP_FLEXSPI_NOR_BASE);
}

void flexspi_w25q64_demo_task(void *pvParameters)
{
    (void)pvParameters;

    uint8_t id[3] = {0};
    status_t status;
    const uint32_t testOffset = APP_FLEXSPI_NOR_TEST_OFFSET;

    PRINTF("FlexSPI W25Q64 external flash demo.\r\n");
    PRINTF("Pins: PIO3_0=SS0, PIO3_6=DQS, PIO3_7=SCLK, PIO3_8..PIO3_11=IO0..IO3.\r\n");
    PRINTF("Test sector offset=0x%x, size=%u bytes. This demo erases that sector.\r\n",
           testOffset, APP_FLEXSPI_NOR_SECTOR_SIZE);

    flexspi_w25q64_init();

    (void)flexspi_command(0U, NOR_LUT_SEQ_IDX_RESET_ENABLE);
    (void)flexspi_command(0U, NOR_LUT_SEQ_IDX_RESET_MEMORY);
    vTaskDelay(pdMS_TO_TICKS(1U));

    status = flexspi_read_id(id);
    if (status != kStatus_Success)
    {
        PRINTF("Read JEDEC ID failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    PRINTF("JEDEC ID: 0x%x 0x%x 0x%x\r\n", id[0], id[1], id[2]);
    if (id[0] != W25Q64_WINBOND_JEDEC_ID0)
    {
        PRINTF("Unexpected manufacturer ID. Expected Winbond 0x%x.\r\n", W25Q64_WINBOND_JEDEC_ID0);
        vTaskSuspend(NULL);
    }

    memset(s_erasedBuffer, 0xFF, sizeof(s_erasedBuffer));
    for (uint32_t i = 0U; i < sizeof(s_programBuffer); i++)
    {
        s_programBuffer[i] = s_demoPattern[i % sizeof(s_demoPattern)];
    }

    PRINTF("Erasing sector...\r\n");
    status = flexspi_erase_sector(testOffset);
    if (status != kStatus_Success)
    {
        PRINTF("Erase failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    memset(s_readBuffer, 0, sizeof(s_readBuffer));
    status = flexspi_read(testOffset, s_readBuffer, sizeof(s_readBuffer));
    if (status != kStatus_Success)
    {
        PRINTF("Read after erase failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    if (memcmp(s_readBuffer, s_erasedBuffer, sizeof(s_readBuffer)) != 0)
    {
        PRINTF("Erase verify failed.\r\n");
        vTaskSuspend(NULL);
    }

    PRINTF("Erase verify OK.\r\n");
    PRINTF("Programming one page with repeating pattern:\r\n");
    print_hex_dump(s_demoPattern, sizeof(s_demoPattern));
    status = flexspi_page_program(testOffset, s_programBuffer, sizeof(s_programBuffer));
    if (status != kStatus_Success)
    {
        PRINTF("Page program failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    memset(s_readBuffer, 0, sizeof(s_readBuffer));
    status = flexspi_read(testOffset, s_readBuffer, sizeof(s_readBuffer));
    if (status != kStatus_Success)
    {
        PRINTF("Read back failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    if (memcmp(s_readBuffer, s_programBuffer, sizeof(s_readBuffer)) == 0)
    {
        PRINTF("Program/read verify OK.\r\n");
        PRINTF("Read first 64 bytes after program:\r\n");
        print_hex_dump(s_readBuffer, 64U);
    }
    else
    {
        PRINTF("Program/read verify failed.\r\n");
        PRINTF("First bytes read: 0x%x 0x%x 0x%x 0x%x\r\n",
               s_readBuffer[0], s_readBuffer[1], s_readBuffer[2], s_readBuffer[3]);
        vTaskSuspend(NULL);
    }

    PRINTF("Erasing sector again to clear data...\r\n");
    status = flexspi_erase_sector(testOffset);
    if (status != kStatus_Success)
    {
        PRINTF("Final erase failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    memset(s_readBuffer, 0, sizeof(s_readBuffer));
    status = flexspi_read(testOffset, s_readBuffer, sizeof(s_readBuffer));
    if (status != kStatus_Success)
    {
        PRINTF("Read after final erase failed, status=%d\r\n", status);
        vTaskSuspend(NULL);
    }

    PRINTF("Read first 64 bytes after clear/erase:\r\n");
    print_hex_dump(s_readBuffer, 64U);

    if (memcmp(s_readBuffer, s_erasedBuffer, sizeof(s_readBuffer)) == 0)
    {
        PRINTF("Clear/erase verify OK. Flash erased state is 0xff.\r\n");
        PRINTF("FlexSPI W25Q64 test PASS.\r\n");
    }
    else
    {
        PRINTF("Clear/erase verify failed.\r\n");
    }

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}
