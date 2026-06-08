#ifndef APP_DEMO_H_
#define APP_DEMO_H_

void idle_demo_task(void *pvParameters);
void i2c_demo_task(void *pvParameters);
void spi_demo_task(void *pvParameters);
void uart_demo_task(void *pvParameters);
void gpio_demo_task(void *pvParameters);
void rgb_led_demo_task(void *pvParameters);
void rgb_pwm_led_demo_task(void *pvParameters);
void timer_demo_task(void *pvParameters);
void pwm_demo_task(void *pvParameters);
void button_gpio_demo_task(void *pvParameters);
void tsi_touch_demo_task(void *pvParameters);
void i3c_p3t1755_demo_task(void *pvParameters);
void i2c_p3t1755_demo_task(void *pvParameters);
void flexspi_w25q64_demo_task(void *pvParameters);
void uart_command_demo_task(void *pvParameters);

#endif /* APP_DEMO_H_ */
