#include "button_task.hpp"
#include "app_context.hpp"
#include "messages.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"

namespace App
{
    static const char *TAG = "BUTTON";

    struct Debounce
    {
        int last_raw = 1;
        int stable = 1;
        int count = 0;
        
    };

    static bool debounce(uint8_t gpio, Debounce &db, bool &level_pressed)
    {
        int raw = gpio_get_level(static_cast<gpio_num_t>(gpio));
        bool changed = false;

        if (raw == db.last_raw)
        {
            // Aumentar a 5 para mejor estabilidad
            if (db.count < 5) db.count++;
            if (db.count >= 5 && raw != db.stable)
            {
                db.stable = raw;
                changed = true;
            }
        }
        else
        {
            db.count = 0;
            db.last_raw = raw;
        }

        level_pressed = (db.stable == 0);
        return changed;
    }

    void ButtonTask::run(void *pvParameters)
    {
        auto *cfg = static_cast<ButtonTaskConfig *>(pvParameters);

        gpio_reset_pin(static_cast<gpio_num_t>(cfg->gpio));
        gpio_set_direction(static_cast<gpio_num_t>(cfg->gpio), GPIO_MODE_INPUT);
        gpio_set_pull_mode(static_cast<gpio_num_t>(cfg->gpio), GPIO_PULLUP_ONLY);

        Debounce db;
        bool pressed = false;
        bool last_pressed = false;  // Para rastrear cambios

        ESP_LOGI(TAG, "%s iniciado en GPIO %d", cfg->name, cfg->gpio);

        while (true)
        {
            bool changed = debounce(cfg->gpio, db, pressed);
            
            // Si solo enviamos en cambios, verificar que realmente cambió
            if (cfg->send_on_change_only)
            {
                if (changed || (pressed != last_pressed))
                {
                    ButtonMsg msg;
                    msg.type = cfg->event_type;
                    msg.pressed = pressed;
                    msg.tick = xTaskGetTickCount();
                    
                    if (xQueueSend(g_queues.buttons, &msg, pdMS_TO_TICKS(10)) == pdTRUE)
                    {
                        ESP_LOGI(TAG, "%s: %s", cfg->name, pressed ? "PRESIONADO" : "LIBERADO");
                    }
                    else
                    {
                        ESP_LOGE(TAG, "%s: ERROR al enviar a cola", cfg->name);
                    }
                    last_pressed = pressed;
                }
            }
            else
            {
                // Enviar siempre (útil para botón de velocidad que necesita estado continuo)
                ButtonMsg msg;
                msg.type = cfg->event_type;
                msg.pressed = pressed;
                msg.tick = xTaskGetTickCount();
                
                if (xQueueSend(g_queues.buttons, &msg, pdMS_TO_TICKS(10)) == pdTRUE)
                {
                    ESP_LOGI(TAG, "%s: %s", cfg->name, pressed ? "PRESIONADO" : "LIBERADO");
                }
                else
                {
                    ESP_LOGE(TAG, "%s: ERROR al enviar a cola", cfg->name);
                }
            }
            
            vTaskDelay(pdMS_TO_TICKS(cfg->poll_ms));
        }
    }
}