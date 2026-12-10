#include <stdio.h>
#include <stdint.h>
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern int32_t nx_predict(int32_t raw);

void app_main(void) {
    adc_oneshot_unit_handle_t adc;
    adc_oneshot_unit_init_cfg_t init = { .unit_id = ADC_UNIT_1 };
    adc_oneshot_chan_cfg_t config = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init, &adc));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, ADC_CHANNEL_4, &config));
    while (1) {
        int raw;
        if (adc_oneshot_read(adc, ADC_CHANNEL_4, &raw) == ESP_OK) {
            int label = nx_predict(raw);
            if (label >= 0) printf("%d\n", raw);
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
