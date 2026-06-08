/*
 * Interactive UART command router demo on the board debug UART.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "app.h"
#include "board.h"
#include "fsl_debug_console.h"
#include "fsl_gpio.h"
#include "fsl_lpuart.h"

#define UART_COMMAND_LINE_SIZE 96U
#define UART_COMMAND_LOCAL_ECHO 0U

typedef status_t (*command_handler_t)(int argc, char *argv[]);

typedef struct _command_entry
{
    const char *name;
    const char *usage;
    command_handler_t handler;
} command_entry_t;

static bool s_redOn;
static bool s_greenOn;
static bool s_blueOn;

static status_t handle_help(int argc, char *argv[]);
static status_t handle_ping(int argc, char *argv[]);
static status_t handle_echo(int argc, char *argv[]);
static status_t handle_led(int argc, char *argv[]);
static status_t handle_rgb(int argc, char *argv[]);
static status_t handle_color(int argc, char *argv[]);
static status_t handle_testled(int argc, char *argv[]);
static status_t handle_status(int argc, char *argv[]);
static status_t handle_reboot(int argc, char *argv[]);

static const command_entry_t s_commands[] = {
    {"help", "help                         - list commands", handle_help},
    {"ping", "ping                         - reply pong", handle_ping},
    {"echo", "echo <text>                  - print text back", handle_echo},
    {"led",  "led [red|green|blue|all] <on|off|toggle>", handle_led},
    {"red",  "red <on|off|toggle>          - control red LED channel", handle_led},
    {"green", "green <on|off|toggle>       - control green LED channel", handle_led},
    {"blue", "blue <on|off|toggle>         - control blue LED channel", handle_led},
    {"rgb",  "rgb <0|1> <0|1> <0|1>       - set red green blue logical state", handle_rgb},
    {"color", "color <name>                - red green blue yellow cyan magenta purple white off", handle_color},
    {"testled", "testled                   - cycle red green blue white off", handle_testled},
    {"status", "status                     - show current RGB state", handle_status},
    {"reboot", "reboot                     - reset the MCU", handle_reboot},
};

static void uart_write_string(const char *text)
{
    (void)LPUART_WriteBlocking(APP_UART_BASE, (const uint8_t *)text, strlen(text));
}

static void uart_prompt(void)
{
    uart_write_string("\r\ncmd> ");
}

static void rgb_apply(void)
{
    GPIO_PinWrite(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, s_redOn ? LOGIC_LED_ON : LOGIC_LED_OFF);
    GPIO_PinWrite(BOARD_LED_GREEN_GPIO, BOARD_LED_GREEN_GPIO_PIN, s_greenOn ? LOGIC_LED_ON : LOGIC_LED_OFF);
    GPIO_PinWrite(BOARD_LED_BLUE_GPIO, BOARD_LED_BLUE_GPIO_PIN, s_blueOn ? LOGIC_LED_ON : LOGIC_LED_OFF);
}

static void rgb_set(bool red, bool green, bool blue)
{
    s_redOn = red;
    s_greenOn = green;
    s_blueOn = blue;
    rgb_apply();
}

static void rgb_init_gpio(void)
{
    gpio_pin_config_t ledConfig = {
        kGPIO_DigitalOutput,
        LOGIC_LED_OFF,
    };

    APP_InitRgbLedPins();
    GPIO_PinInit(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, &ledConfig);
    GPIO_PinInit(BOARD_LED_GREEN_GPIO, BOARD_LED_GREEN_GPIO_PIN, &ledConfig);
    GPIO_PinInit(BOARD_LED_BLUE_GPIO, BOARD_LED_BLUE_GPIO_PIN, &ledConfig);
    rgb_set(false, false, false);
}

static void to_lower_ascii(char *text)
{
    while (*text != '\0')
    {
        if ((*text >= 'A') && (*text <= 'Z'))
        {
            *text = (char)(*text - 'A' + 'a');
        }
        text++;
    }
}

static bool parse_on_off(const char *text, bool *value)
{
    if ((strcmp(text, "1") == 0) || (strcmp(text, "on") == 0))
    {
        *value = true;
        return true;
    }

    if ((strcmp(text, "0") == 0) || (strcmp(text, "off") == 0))
    {
        *value = false;
        return true;
    }

    return false;
}

static void print_bool_state(const char *name, bool value)
{
    PRINTF("%s=%s ", name, value ? "on" : "off");
}

static void print_status(void)
{
    print_bool_state("red", s_redOn);
    print_bool_state("green", s_greenOn);
    print_bool_state("blue", s_blueOn);
    PRINTF("gpio_level R=%u G=%u B=%u",
           GPIO_PinRead(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN),
           GPIO_PinRead(BOARD_LED_GREEN_GPIO, BOARD_LED_GREEN_GPIO_PIN),
           GPIO_PinRead(BOARD_LED_BLUE_GPIO, BOARD_LED_BLUE_GPIO_PIN));
    PRINTF("\r\n");
}

static int split_args(char *line, char *argv[], int maxArgs)
{
    int argc = 0;
    char *cursor = line;

    while ((*cursor != '\0') && (argc < maxArgs))
    {
        while ((*cursor == ' ') || (*cursor == '\t'))
        {
            cursor++;
        }

        if (*cursor == '\0')
        {
            break;
        }

        argv[argc++] = cursor;

        while ((*cursor != '\0') && (*cursor != ' ') && (*cursor != '\t'))
        {
            cursor++;
        }

        if (*cursor != '\0')
        {
            *cursor = '\0';
            cursor++;
        }
    }

    return argc;
}

static const command_entry_t *find_command(const char *name)
{
    for (uint32_t i = 0U; i < (sizeof(s_commands) / sizeof(s_commands[0])); i++)
    {
        if (strcmp(name, s_commands[i].name) == 0)
        {
            return &s_commands[i];
        }
    }

    return NULL;
}

static void execute_line(char *line)
{
    char *argv[8];
    int argc;
    const command_entry_t *command;

    to_lower_ascii(line);
    argc = split_args(line, argv, 8);
    if (argc == 0)
    {
        return;
    }

    command = find_command(argv[0]);
    if (command == NULL)
    {
        PRINTF("Unknown command: %s\r\n", argv[0]);
        PRINTF("Type help.\r\n");
        return;
    }

    if (command->handler(argc, argv) != kStatus_Success)
    {
        PRINTF("Usage: %s\r\n", command->usage);
    }
}

static void clear_uart_errors(void)
{
    uint32_t flags = LPUART_GetStatusFlags(APP_UART_BASE);
    const uint32_t errorFlags = kLPUART_ParityErrorFlag | kLPUART_FramingErrorFlag |
                                kLPUART_NoiseErrorFlag | kLPUART_RxOverrunFlag;

    if ((flags & errorFlags) != 0U)
    {
        (void)LPUART_ClearStatusFlags(APP_UART_BASE, flags & errorFlags);
    }
}

static status_t handle_help(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    PRINTF("Commands:\r\n");
    for (uint32_t i = 0U; i < (sizeof(s_commands) / sizeof(s_commands[0])); i++)
    {
        PRINTF("  %s\r\n", s_commands[i].usage);
    }

    return kStatus_Success;
}

static status_t handle_ping(int argc, char *argv[])
{
    (void)argv;

    if (argc != 1)
    {
        return kStatus_InvalidArgument;
    }

    PRINTF("pong\r\n");
    return kStatus_Success;
}

static status_t handle_echo(int argc, char *argv[])
{
    if (argc < 2)
    {
        return kStatus_InvalidArgument;
    }

    for (int i = 1; i < argc; i++)
    {
        PRINTF("%s", argv[i]);
        if ((i + 1) < argc)
        {
            PRINTF(" ");
        }
    }
    PRINTF("\r\n");

    return kStatus_Success;
}

static status_t handle_led(int argc, char *argv[])
{
    bool *target = NULL;
    bool setValue = false;
    bool isAll = false;
    bool isToggle = false;
    const char *targetText;
    const char *actionText;

    if ((strcmp(argv[0], "red") == 0) || (strcmp(argv[0], "green") == 0) || (strcmp(argv[0], "blue") == 0))
    {
        if (argc != 2)
        {
            return kStatus_InvalidArgument;
        }
        targetText = argv[0];
        actionText = argv[1];
    }
    else if ((argc == 2) || (argc == 3))
    {
        targetText = (argc == 2) ? "all" : argv[1];
        actionText = (argc == 2) ? argv[1] : argv[2];
    }
    else
    {
        return kStatus_InvalidArgument;
    }

    if (strcmp(targetText, "red") == 0)
    {
        target = &s_redOn;
    }
    else if (strcmp(targetText, "green") == 0)
    {
        target = &s_greenOn;
    }
    else if (strcmp(targetText, "blue") == 0)
    {
        target = &s_blueOn;
    }
    else if (strcmp(targetText, "all") == 0)
    {
        isAll = true;
    }
    else
    {
        return kStatus_InvalidArgument;
    }

    if (strcmp(actionText, "toggle") == 0)
    {
        isToggle = true;
    }
    else if (!parse_on_off(actionText, &setValue))
    {
        return kStatus_InvalidArgument;
    }

    if (isAll)
    {
        if (isToggle)
        {
            rgb_set(!s_redOn, !s_greenOn, !s_blueOn);
        }
        else
        {
            rgb_set(setValue, setValue, setValue);
        }
    }
    else
    {
        *target = isToggle ? !(*target) : setValue;
        rgb_apply();
    }

    print_status();
    return kStatus_Success;
}

static status_t handle_color(int argc, char *argv[])
{
    if (argc != 2)
    {
        return kStatus_InvalidArgument;
    }

    if (strcmp(argv[1], "red") == 0)
    {
        rgb_set(true, false, false);
    }
    else if (strcmp(argv[1], "green") == 0)
    {
        rgb_set(false, true, false);
    }
    else if (strcmp(argv[1], "blue") == 0)
    {
        rgb_set(false, false, true);
    }
    else if (strcmp(argv[1], "yellow") == 0)
    {
        rgb_set(true, true, false);
    }
    else if (strcmp(argv[1], "cyan") == 0)
    {
        rgb_set(false, true, true);
    }
    else if ((strcmp(argv[1], "magenta") == 0) || (strcmp(argv[1], "purple") == 0))
    {
        rgb_set(true, false, true);
    }
    else if (strcmp(argv[1], "white") == 0)
    {
        rgb_set(true, true, true);
    }
    else if (strcmp(argv[1], "off") == 0)
    {
        rgb_set(false, false, false);
    }
    else
    {
        return kStatus_InvalidArgument;
    }

    print_status();
    return kStatus_Success;
}

static status_t handle_rgb(int argc, char *argv[])
{
    bool red;
    bool green;
    bool blue;

    if (argc != 4)
    {
        return kStatus_InvalidArgument;
    }

    if (!parse_on_off(argv[1], &red) || !parse_on_off(argv[2], &green) || !parse_on_off(argv[3], &blue))
    {
        return kStatus_InvalidArgument;
    }

    rgb_set(red, green, blue);
    print_status();
    return kStatus_Success;
}

static status_t handle_testled(int argc, char *argv[])
{
    (void)argv;

    if (argc != 1)
    {
        return kStatus_InvalidArgument;
    }

    PRINTF("LED self-test: red\r\n");
    rgb_set(true, false, false);
    vTaskDelay(pdMS_TO_TICKS(300U));

    PRINTF("LED self-test: green\r\n");
    rgb_set(false, true, false);
    vTaskDelay(pdMS_TO_TICKS(300U));

    PRINTF("LED self-test: blue\r\n");
    rgb_set(false, false, true);
    vTaskDelay(pdMS_TO_TICKS(300U));

    PRINTF("LED self-test: white\r\n");
    rgb_set(true, true, true);
    vTaskDelay(pdMS_TO_TICKS(300U));

    PRINTF("LED self-test: off\r\n");
    rgb_set(false, false, false);
    print_status();

    return kStatus_Success;
}

static status_t handle_status(int argc, char *argv[])
{
    (void)argv;

    if (argc != 1)
    {
        return kStatus_InvalidArgument;
    }

    PRINTF("UART: LPUART4 debug console, 115200 8N1\r\n");
    PRINTF("RGB: ");
    print_status();
    return kStatus_Success;
}

static status_t handle_reboot(int argc, char *argv[])
{
    (void)argv;

    if (argc != 1)
    {
        return kStatus_InvalidArgument;
    }

    PRINTF("Rebooting...\r\n");
    vTaskDelay(pdMS_TO_TICKS(50U));
    NVIC_SystemReset();
    return kStatus_Success;
}

void uart_command_demo_task(void *pvParameters)
{
    (void)pvParameters;

    char line[UART_COMMAND_LINE_SIZE];
    uint32_t lineLen = 0U;
    uint8_t ch = 0U;

    rgb_init_gpio();

    PRINTF("UART command router demo.\r\n");
    PRINTF("Use the debug serial port at 115200 8N1. Press Enter to execute.\r\n");
    PRINTF("Type help to list commands.\r\n");
    uart_prompt();

    for (;;)
    {
        clear_uart_errors();

        if (LPUART_ReadBlocking(APP_UART_BASE, &ch, 1U) != kStatus_Success)
        {
            clear_uart_errors();
            continue;
        }

        if ((ch == '\r') || (ch == '\n'))
        {
            line[lineLen] = '\0';
            PRINTF("\r\n");
            if (lineLen > 0U)
            {
                PRINTF("RX command: %s\r\n", line);
            }
            execute_line(line);
            lineLen = 0U;
            uart_prompt();
        }
        else if ((ch == '\b') || (ch == 0x7FU))
        {
            if (lineLen > 0U)
            {
                lineLen--;
#if UART_COMMAND_LOCAL_ECHO
                uart_write_string("\b \b");
#endif
            }
        }
        else if (ch == 0x03U)
        {
            lineLen = 0U;
            PRINTF("\r\nRX control: 0x03 Ctrl-C, input cleared.\r\n");
            uart_prompt();
        }
        else if ((ch >= 32U) && (ch <= 126U))
        {
            if (lineLen < (UART_COMMAND_LINE_SIZE - 1U))
            {
                line[lineLen++] = (char)ch;
#if UART_COMMAND_LOCAL_ECHO
                (void)LPUART_WriteBlocking(APP_UART_BASE, &ch, 1U);
#endif
            }
            else
            {
                PRINTF("\r\nLine too long. Input cleared.\r\n");
                lineLen = 0U;
                uart_prompt();
            }
        }
    }
}
