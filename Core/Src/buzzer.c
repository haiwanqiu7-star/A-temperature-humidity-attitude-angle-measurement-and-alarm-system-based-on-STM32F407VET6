#include "FreeRTOS.h"
#include "task.h"
#include "gpio.h"
#include "buzzer.h"
#include "MPU6050.h"
#include "bme280.h"
#include "Freertos_demo.h"
/* MPU6050 is configured to +/-2g by mpu_init(), so 1g equals 16384 LSB.
 * If the accelerometer range is changed later, update this scale too.
 */

#define MPU6050_ACCEL_LSB_PER_G             16384.0f
#define MPU6050_GRAVITY_G                   1.0f
#define BUZZER_MPU6050_STARTUP_IGNORE_MS    2000U
#define BUZZER_MPU6050_BEEP_COOLDOWN_MS     800U

/* BME280_Data_t uses fixed-point units:
 * temperature: 0.01 C, so 30.00 C is 3000.
 * humidity:    0.01 %RH, so 80.00 %RH is 8000.
 */

#define BME280_TEMP_HIGH_CENTI_C          2800
#define BME280_TEMP_LOW_CENTI_C           2000
#define BME280_HUMIDITY_HIGH_CENTI_RH     8000U
#define BME280_HUMIDITY_LOW_CENTI_RH      2000U
#define BUZZER_BME280_BEEP_MS             500U
#define BUZZER_BME280_BEEP_COOLDOWN_MS    2000U


extern BME280_Data_t bme_data;
void Buzzer_On(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, BUZZER_ACTIVE_LEVEL);
}

void Buzzer_Off(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, BUZZER_INACTIVE_LEVEL);
}
void Buzzer_Beep(uint32_t duration_ms)
{
    Buzzer_On();
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    Buzzer_Off();
}
uint8_t Buzzer_MPU6050_Detect(void)
{
    short ax_raw;
    short ay_raw;
    short az_raw;
    float ax_g;
    float ay_g;
    float az_g;
    float acc_total_g2;
    float upper_limit_g;
    float lower_limit_g;
    float delta_g2;
    uint32_t now;
    static uint8_t detector_started = 0U;
    static uint8_t has_last_accel = 0U;
    static uint32_t detector_start_tick = 0U;
    static uint32_t last_beep_tick = 0U;
    static float last_ax_g = 0.0f;
    static float last_ay_g = 0.0f;
    static float last_az_g = 0.0f;

    now = HAL_GetTick();
    if (detector_started == 0U)
    {
        detector_started = 1U;
        detector_start_tick = now;
        return 0;
    }

    /* Ignore the first samples after MPU/DMP startup. The accelerometer output
     * can jump while the chip and filters settle, which would cause a false
     * alarm immediately after power-on.
     */
    if ((now - detector_start_tick) < BUZZER_MPU6050_STARTUP_IGNORE_MS)
    {
        return 0;
    }

    /* Acceleration is read here.
     * MPU_Get_Accelerometer() returns raw X/Y/Z ADC counts read from the
     * MPU6050 accelerometer registers, not converted g values.
     */
    if (MPU_Get_Accelerometer(&ax_raw, &ay_raw, &az_raw) != 0U)
    {
        return 0;
    }

    /* Convert raw values to g. A still board usually has a magnitude near 1g
     * because gravity is always measured by the accelerometer.
     */
    ax_g = (float)ax_raw / MPU6050_ACCEL_LSB_PER_G;
    ay_g = (float)ay_raw / MPU6050_ACCEL_LSB_PER_G;
    az_g = (float)az_raw / MPU6050_ACCEL_LSB_PER_G;

    if (has_last_accel == 0U)
    {
        has_last_accel = 1U;
        last_ax_g = ax_g;
        last_ay_g = ay_g;
        last_az_g = az_g;
        return 0;
    }

    /* Static board magnitude is near 1g, not 0g, because gravity is included.
     * Compare against a window around 1g to detect shake/impact/free-fall-like
     * changes instead of treating normal gravity as an alarm.
     */
    acc_total_g2 = (ax_g * ax_g) + (ay_g * ay_g) + (az_g * az_g);
    upper_limit_g = MPU6050_GRAVITY_G + SHAKE_THRESHOLD;
    lower_limit_g = MPU6050_GRAVITY_G - SHAKE_THRESHOLD;

    /* Swing/shake detection: compare how much the acceleration vector changed
     * from the previous sample. This catches hand shaking even when the total
     * magnitude stays close to 1g.
     */
    delta_g2 = ((ax_g - last_ax_g) * (ax_g - last_ax_g)) +
               ((ay_g - last_ay_g) * (ay_g - last_ay_g)) +
               ((az_g - last_az_g) * (az_g - last_az_g));

    if ((acc_total_g2 > (upper_limit_g * upper_limit_g)) ||
        (acc_total_g2 < (lower_limit_g * lower_limit_g)) ||
        (delta_g2 > (SHAKE_DELTA_THRESHOLD * SHAKE_DELTA_THRESHOLD)))
    {
        /* Cooldown prevents continuous beeping while the board is still shaking. */
        if ((last_beep_tick == 0U) || ((now - last_beep_tick) >= BUZZER_MPU6050_BEEP_COOLDOWN_MS))
        {
            last_beep_tick = now;
            /* 这里只返回报警结果，不直接蜂鸣。
             * task3 会在释放 I2C 互斥锁后再调用 Buzzer_Beep()，避免蜂鸣延时占住 I2C 总线。
             */
            return 1U;
        }
    }

    last_ax_g = ax_g;
    last_ay_g = ay_g;
    last_az_g = az_g;
    return 0U;
}

uint8_t Buzzer_BME280_Detect(void)
{
    uint32_t now;
    static uint32_t last_bme280_beep_tick=0U;
    if(bme_data.temperature>g_system_config.temp_high_limit*100.0f)
    {
        now=HAL_GetTick();
        if((last_bme280_beep_tick==0U||
        (now-last_bme280_beep_tick)>=BUZZER_BME280_BEEP_COOLDOWN_MS))
        {
            last_bme280_beep_tick=now;
            Buzzer_Beep(BUZZER_BME280_BEEP_MS);           
        } 
         return 1U;  
    }
    if(bme_data.temperature<g_system_config.temp_low_limit*100.0f)
    {
        now=HAL_GetTick();
        if((last_bme280_beep_tick==0U||
        (now-last_bme280_beep_tick)>=BUZZER_BME280_BEEP_COOLDOWN_MS))
        {
            last_bme280_beep_tick=now;
            Buzzer_Beep(BUZZER_BME280_BEEP_MS);
            
        }
        return 2U;
    }
    if(bme_data.humidity>g_system_config.humidity_high_limit*100.0f)
    {
        now=HAL_GetTick();
        if((last_bme280_beep_tick==0U||
        (now-last_bme280_beep_tick)>=BUZZER_BME280_BEEP_COOLDOWN_MS))
        {
            last_bme280_beep_tick=now;
            Buzzer_Beep(BUZZER_BME280_BEEP_MS);           
        }
        return 3U;
    }
    if(bme_data.humidity<g_system_config.humidity_low_limit*100.0f)
    {
        now=HAL_GetTick();
        if((last_bme280_beep_tick==0U||
        (now-last_bme280_beep_tick)>=BUZZER_BME280_BEEP_COOLDOWN_MS))
        {
            last_bme280_beep_tick=now;
            Buzzer_Beep(BUZZER_BME280_BEEP_MS);            
        }
        return 4U;
    }
    return 0U;
}
