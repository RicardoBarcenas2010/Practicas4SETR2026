#include "servo_task.hpp"
#include "app_context.hpp"
#include "messages.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <cstdlib>  // Para abs()

namespace App
{
    static const char *TAG = "SERVO";

    static uint32_t angle_to_duty(const ServoTaskConfig *cfg, uint8_t angle)
    {
        uint32_t max_duty = (1UL << cfg->resolution) - 1UL;
        uint32_t pulse_us = cfg->min_us + ((uint32_t)angle * (cfg->max_us - cfg->min_us)) / 180UL;
        return (pulse_us * max_duty * cfg->freq_hz) / 1000000UL;
    }

    static void servo_write_angle(const ServoTaskConfig *cfg, uint8_t angle)
    {
        uint32_t duty = angle_to_duty(cfg, angle);
        ledc_set_duty(cfg->mode, cfg->channel, duty);
        ledc_update_duty(cfg->mode, cfg->channel);
        ESP_LOGI(TAG, "Escribiendo ángulo: %d° (duty=%lu)", angle, duty);
    }

    void ServoTask::run(void *pvParameters)
    {
        auto *cfg = static_cast<ServoTaskConfig *>(pvParameters);

        // Configurar timer
        ledc_timer_config_t timer_cfg;
        timer_cfg.speed_mode = cfg->mode;
        timer_cfg.duty_resolution = cfg->resolution;
        timer_cfg.timer_num = cfg->timer;
        timer_cfg.freq_hz = cfg->freq_hz;
        timer_cfg.clk_cfg = LEDC_AUTO_CLK;
        timer_cfg.deconfigure = false;
        ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

        // Configurar canal
        ledc_channel_config_t ch_cfg;
        ch_cfg.gpio_num = cfg->gpio;
        ch_cfg.speed_mode = cfg->mode;
        ch_cfg.channel = cfg->channel;
        ch_cfg.timer_sel = cfg->timer;
        ch_cfg.duty = 0;
        ch_cfg.hpoint = 0;
        ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));

        uint8_t current_angle = 0;
        servo_write_angle(cfg, current_angle);
        ESP_LOGI(TAG, "Servo inicializado en 0°");

        while (true)
        {
            ServoCmd cmd;
            if (xQueueReceive(g_queues.servo_cmd, &cmd, portMAX_DELAY) == pdTRUE)
            {
                ESP_LOGI(TAG, "Recibido comando: target=%d tol=%d step=%d delay=%d", 
                         cmd.target_angle, cmd.tolerance_deg, cmd.step_deg, cmd.step_delay_ms);
                
                int dir = (cmd.target_angle > current_angle) ? 1 : -1;
                
                while (true)
                {
                    int sig = current_angle + (dir * cmd.step_deg);
                    
                    // Verificar si está dentro de la banda de tolerancia
                    if (abs(sig - cmd.target_angle) <= cmd.tolerance_deg)
                    {
                        sig = cmd.target_angle;
                    }
                    else if (dir > 0 && sig >= cmd.target_angle) 
                    {
                        sig = cmd.target_angle;
                    }
                    else if (dir < 0 && sig <= cmd.target_angle) 
                    {
                        sig = cmd.target_angle;
                    }
                    
                    if (sig != current_angle)
                    {
                        current_angle = sig;
                        servo_write_angle(cfg, current_angle);
                        
                        ServoStatusMsg st;
                        st.status = ServoStatusType::Moving;
                        st.current_angle = current_angle;
                        st.target_angle = cmd.target_angle;
                        st.tick = xTaskGetTickCount();
                        xQueueOverwrite(g_queues.servo_status, &st);
                        
                        ESP_LOGI(TAG, "Movimiento: %d° -> %d°", current_angle - (dir * cmd.step_deg), current_angle);
                    }
                    
                    // Salir si alcanzó el objetivo (incluyendo tolerancia)
                    if (current_angle == cmd.target_angle) 
                        break;
                    
                    vTaskDelay(pdMS_TO_TICKS(cmd.step_delay_ms));
                }
                
                ServoStatusMsg st;
                st.status = ServoStatusType::Reached;
                st.current_angle = current_angle;
                st.target_angle = cmd.target_angle;
                st.tick = xTaskGetTickCount();
                xQueueOverwrite(g_queues.servo_status, &st);
                
                ESP_LOGI(TAG, "Alcanzado: %d° (objetivo: %d°)", current_angle, cmd.target_angle);
            }
        }
    }
}