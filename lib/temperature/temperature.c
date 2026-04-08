#include "temperature.h"

#if NUM_TEMP_SENSORS > 0

#include "config.h"
#include "sr_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "esp_adc_cal.h"
#include <math.h>
#include <string.h>

static const char *TAG = "temperature";

#define ADC_MAX_VALUE    4095U
#define SAMPLE_BUF_SIZE  8
#define ADC_VREF_MV      1100

static volatile float s_temp_celsius[NUM_TEMP_SENSORS];

static const int s_adc_channels[NUM_TEMP_SENSORS] = {
#if NUM_TEMP_SENSORS >= 1
    TEMP_ADC_CHANNEL_0,
#endif
#if NUM_TEMP_SENSORS >= 2
    TEMP_ADC_CHANNEL_1,
#endif
};

static esp_adc_cal_characteristics_t s_adc_chars;

static int  s_buf[NUM_TEMP_SENSORS][SAMPLE_BUF_SIZE];
static int  s_head[NUM_TEMP_SENSORS];
static bool s_primed[NUM_TEMP_SENSORS];

static float adc_raw_to_celsius(int raw)
{
    if (raw <= 0) return -99.0f;
    if (raw >= (int)ADC_MAX_VALUE) return -99.0f;

    float r_ntc = (float)TEMP_SERIES_RESISTOR * (float)raw
                  / ((float)ADC_MAX_VALUE - (float)raw);

    float steinhart = logf(r_ntc / (float)NTC_NOMINAL_RESISTANCE);
    steinhart /= (float)NTC_BETA_VALUE;
    steinhart += 1.0f / NTC_NOMINAL_TEMP_K;

    return (1.0f / steinhart) - 273.15f;
}

static float update_average_celsius(int idx, int raw)
{
    s_buf[idx][s_head[idx]] = raw;
    s_head[idx] = (s_head[idx] + 1) % SAMPLE_BUF_SIZE;
    if (s_head[idx] == 0) {
        s_primed[idx] = true;
    }

    int count = s_primed[idx] ? SAMPLE_BUF_SIZE : s_head[idx];
    if (count == 0) {
        return s_temp_celsius[idx];
    }

    int sum = 0;
    for (int j = 0; j < count; j++) {
        sum += s_buf[idx][j];
    }
    return adc_raw_to_celsius(sum / count);
}

void temperature_init(void)
{
    memset(s_buf,    0,     sizeof(s_buf));
    memset(s_head,   0,     sizeof(s_head));
    memset(s_primed, false, sizeof(s_primed));

    for (int i = 0; i < NUM_TEMP_SENSORS; i++) {
        adc1_config_width(ADC_WIDTH_BIT_12);
        adc1_config_channel_atten((adc1_channel_t)s_adc_channels[i], ADC_ATTEN_DB_11);
        s_temp_celsius[i] = 25.0f;
    }

    esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11,
                             ADC_WIDTH_BIT_12, ADC_VREF_MV, &s_adc_chars);

    SR_LOGI(TAG, "Initialised %d NTC sensor(s) on ADC1", NUM_TEMP_SENSORS);
}

float temperature_get_max_celsius(void)
{
    float max = s_temp_celsius[0];
    for (int i = 1; i < NUM_TEMP_SENSORS; i++) {
        if (s_temp_celsius[i] > max) max = s_temp_celsius[i];
    }
    return max;
}

void temperature_task(void *pvParameters)
{
    while (true) {
        for (int i = 0; i < NUM_TEMP_SENSORS; i++) {
            int raw = adc1_get_raw((adc1_channel_t)s_adc_channels[i]);
            if (raw < 0) {
                SR_LOGW(TAG, "ADC read error on channel %d", s_adc_channels[i]);
                continue;
            }
            s_temp_celsius[i] = update_average_celsius(i, raw);
        }

        vTaskDelay(pdMS_TO_TICKS(TEMP_SAMPLE_PERIOD_MS));
    }
}

#endif // NUM_TEMP_SENSORS > 0
