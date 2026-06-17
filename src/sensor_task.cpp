#include "sensor_task.hpp"
#include "app_config.hpp"
#include "app_context.hpp"
#include "messages.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

namespace App
{
    static const char *TAG = "SENSOR";

    static uint16_t median_u16(uint16_t *v, uint8_t n)
    {
        // Copiar el array para no modificar el original
        uint16_t temp[32];
        for (uint8_t i = 0; i < n; i++)
            temp[i] = v[i];
        
        // Ordenar con bubble sort (n es pequeño)
        for (uint8_t i = 0; i < n - 1; i++)
        {
            for (uint8_t j = 0; j < n - i - 1; j++)
            {
                if (temp[j] > temp[j + 1])
                {
                    uint16_t t = temp[j];
                    temp[j] = temp[j + 1];
                    temp[j + 1] = t;
                }
            }
        }
        
        return temp[n / 2];  // Índice correcto para mediana
    }

    static uint8_t target_from_ldr(uint16_t filtered)
    {
        if (filtered >= AppConfig::LDR_THRESHOLD_HIGH)
            return AppConfig::SERVO_ANGLE_LIGHT;
            
        if (filtered <= AppConfig::LDR_THRESHOLD_LOW) 
            return AppConfig::SERVO_ANGLE_DARK;
            
        return (filtered > ((AppConfig::LDR_THRESHOLD_LOW + AppConfig::LDR_THRESHOLD_HIGH) / 2)) 
               ? AppConfig::SERVO_ANGLE_LIGHT 
               : AppConfig::SERVO_ANGLE_DARK;
    }

    void SensorTask::run(void *pvParameters)
    {
        auto *cfg = static_cast<SensorTaskConfig *>(pvParameters);

        adc_oneshot_unit_handle_t adc_handle;
        adc_oneshot_unit_init_cfg_t unit_cfg = {
            .unit_id = cfg->unit_id,
            .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
            .ulp_mode = ADC_ULP_MODE_DISABLE,
        };
        ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &adc_handle));

        adc_oneshot_chan_cfg_t chan_cfg = { 
            .atten = ADC_ATTEN_DB_12, 
            .bitwidth = ADC_BITWIDTH_12 
        };
        ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, cfg->channel, &chan_cfg));

        ESP_LOGI(TAG, "%s iniciado", cfg->name);

        uint16_t samples[32];
        uint8_t idx = 0;
        uint8_t cnt = 0;

        while (true)
        {
            int val;
            adc_oneshot_read(adc_handle, cfg->channel, &val);
            
            // Guardar muestra en el buffer circular
            samples[idx] = (uint16_t)val;
            idx = (idx + 1) % cfg->filter_window;
            if (cnt < cfg->filter_window) cnt++;
            
            // Calcular filtro SOLO cuando hay suficientes muestras
            uint16_t filt;
            if (cnt >= cfg->filter_window)
            {
                filt = median_u16(samples, cfg->filter_window);
            }
            else
            {
                filt = (uint16_t)val;  // Valor raw mientras se llena la ventana
            }
            
            uint8_t ang = target_from_ldr(filt);
            
            SensorMsg msg;
            msg.raw = (uint16_t)val;
            msg.filtered = filt;
            msg.target_angle = ang;
            msg.tick = xTaskGetTickCount();
            
            xQueueOverwrite(g_queues.sensor, &msg);
            
            ESP_LOGI(TAG, "raw=%d filt=%d target=%d", val, filt, ang);
            
            vTaskDelay(pdMS_TO_TICKS(cfg->period_ms));
        }
    }
}