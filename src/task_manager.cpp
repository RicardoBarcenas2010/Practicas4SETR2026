#include "task_manager.hpp"
#include "app_config.hpp"
#include "app_context.hpp"
#include "messages.hpp"
#include "sensor_task.hpp"
#include "button_task.hpp"
#include "servo_task.hpp"
#include "ready_led_task.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include <cstdlib>

namespace App
{
    static const char *TAG = "MANAGER";

    static SensorTaskConfig sensor_cfg 
    { 
        .unit_id = AppConfig::LDR_ADC_UNIT,
        .channel = AppConfig::LDR_ADC_CHANNEL,
        .period_ms = AppConfig::SENSOR_PERIOD_MS,
        .filter_window = AppConfig::FILTER_WINDOW_SIZE,
        .name = "SensorTask"
    };

    static ServoTaskConfig servo_cfg 
    { 
        .gpio = AppConfig::SERVO_GPIO,
        .channel = AppConfig::SERVO_PWM_CHANNEL,
        .timer = AppConfig::SERVO_PWM_TIMER,
        .mode = AppConfig::SERVO_PWM_MODE,
        .resolution = AppConfig::SERVO_PWM_RES_BITS,
        .freq_hz = AppConfig::SERVO_PWM_FREQ_HZ,
        .min_us = AppConfig::SERVO_MIN_US,
        .max_us = AppConfig::SERVO_MAX_US,
        .name = "ServoTask"
    };

    static ButtonTaskConfig start_btn_cfg 
    { 
        .gpio = AppConfig::START_BUTTON_GPIO,
        .name = "StartBtn",
        .event_type = ButtonEventType::Start,
        .poll_ms = AppConfig::BUTTON_POLL_MS,
        .send_on_change_only = true
    };

    static ButtonTaskConfig speed_btn_cfg 
    { 
        .gpio = AppConfig::SPEED_BUTTON_GPIO,
        .name = "SpeedBtn",
        .event_type = ButtonEventType::SpeedState,
        .poll_ms = AppConfig::BUTTON_POLL_MS,
        .send_on_change_only = true
    };

    static ReadyLedTaskConfig ready_led_cfg
    {
        .gpio = AppConfig::READY_LED_GPIO,
        .on_ms = AppConfig::READY_LED_ON_MS,
        .off_ms = AppConfig::READY_LED_OFF_MS,
        .name = "ReadyLed"
    };

    static ManagerTaskConfig manager_cfg 
    { 
        .hold_target_ms = AppConfig::HOLD_TARGET_MS,
        .tolerance_deg = AppConfig::SERVO_TOLERANCE_DEG,
        .slow_delay_ms = AppConfig::SERVO_DELAY_SLOW_MS,
        .fast_delay_ms = AppConfig::SERVO_DELAY_FAST_MS,
        .step_deg = AppConfig::SERVO_STEP_DEG,
        .name = "TaskManager"
    };

    static const char *state_text(eTaskState st)
    {
        switch (st)
        {
            case eRunning: 
                return "RUNNING";
            case eReady: 
                return "READY";
            case eBlocked: 
                return "BLOCKED";
            case eSuspended: 
                return "SUSPENDED";
            case eDeleted: 
                return "DELETED";
            default: 
                return "UNKNOWN";
        }
    }

    static void send_servo_cmd(uint8_t target, bool fast, const ManagerTaskConfig *cfg)
    {
        ServoCmd cmd = {
            .target_angle = target,
            .tolerance_deg = cfg->tolerance_deg,
            .step_delay_ms = fast ? cfg->fast_delay_ms : cfg->slow_delay_ms,
            .step_deg = cfg->step_deg
        };
        xQueueOverwrite(g_queues.servo_cmd, &cmd);
        ESP_LOGI(TAG, "CMD ENVIADO: target=%d %s (delay=%d ms)", 
                 target, fast ? "RAPIDO" : "LENTO", cmd.step_delay_ms);
    }

    static void print_states()
    {
        ESP_LOGI(TAG, "STATES sensor=%s servo=%s start=%s speed=%s ready=%s",
                 state_text(eTaskGetState(g_handles.sensor)),
                 state_text(eTaskGetState(g_handles.servo)),
                 state_text(eTaskGetState(g_handles.start_button)),
                 state_text(eTaskGetState(g_handles.speed_button)),
                 state_text(eTaskGetState(g_handles.ready_led)));
    }

    void TaskManager::run(void *pvParameters)
    {
        auto *cfg = static_cast<ManagerTaskConfig *>(pvParameters);

        bool fast_mode = false;
        bool operating = false;
        bool moving = false;
        bool reached = false;
        uint8_t current_target = AppConfig::SERVO_ANGLE_DARK;
        TickType_t reached_tick = 0;
        bool start_btn_was_pressed = false;
        bool first_read = true;  // Para leer el sensor al inicio

        // Estado inicial: solo LED ready y botón Start activos
        vTaskSuspend(g_handles.sensor);
        vTaskSuspend(g_handles.servo);
        vTaskSuspend(g_handles.speed_button);
        vTaskResume(g_handles.ready_led);
        vTaskResume(g_handles.start_button);

        TickType_t last_log = 0;

        while (true)
        {
            if ((xTaskGetTickCount() - last_log) >= pdMS_TO_TICKS(3000))
            {
                print_states();
                last_log = xTaskGetTickCount();
            }

            // Procesar botones
            ButtonMsg btn;
            while (xQueueReceive(g_queues.buttons, &btn, 0) == pdTRUE)
            {
                if (btn.type == ButtonEventType::Start)
                {
                    if (!operating && btn.pressed && !start_btn_was_pressed)
                    {
                        start_btn_was_pressed = true;
                        ESP_LOGI(TAG, "*** INICIANDO OPERACION ***");
                        operating = true;
                        moving = true;
                        reached = false;
                        fast_mode = false;
                        first_read = true;
                        
                        // Suspender UI, activar operación
                        vTaskSuspend(g_handles.ready_led);
                        vTaskSuspend(g_handles.start_button);
                        vTaskResume(g_handles.sensor);
                        vTaskResume(g_handles.servo);
                        vTaskResume(g_handles.speed_button);
                        
                        // Leer sensor inicial - esperar a que el sensor tenga datos
                        SensorMsg sens;
                        if (xQueuePeek(g_queues.sensor, &sens, pdMS_TO_TICKS(200)) == pdTRUE)
                        {
                            current_target = sens.target_angle;
                            ESP_LOGI(TAG, "Sensor inicial: raw=%d filt=%d target=%d", 
                                     sens.raw, sens.filtered, sens.target_angle);
                        }
                        else
                        {
                            ESP_LOGW(TAG, "No se pudo leer el sensor inicial");
                        }
                        
                        send_servo_cmd(current_target, fast_mode, cfg);
                    }
                    else if (!btn.pressed)
                    {
                        start_btn_was_pressed = false;
                    }
                }
                else if (btn.type == ButtonEventType::SpeedState && operating)
                {
                    bool new_fast_mode = btn.pressed;
                    if (new_fast_mode != fast_mode)
                    {
                        fast_mode = new_fast_mode;
                        // Siempre reenviar comando cuando cambia la velocidad
                        send_servo_cmd(current_target, fast_mode, cfg);
                        ESP_LOGI(TAG, "Velocidad cambiada a: %s", fast_mode ? "RAPIDA" : "LENTA");
                    }
                }
            }

            // Leer sensor y actualizar objetivo si cambió
            if (operating)
            {
                SensorMsg sens;
                if (xQueuePeek(g_queues.sensor, &sens, 0) == pdTRUE)
                {
                    // Solo actualizar si el objetivo cambió
                    if (sens.target_angle != current_target)
                    {
                        current_target = sens.target_angle;
                        ESP_LOGI(TAG, "Nuevo objetivo del sensor: %d°", current_target);
                        // Reenviar comando con nuevo objetivo
                        send_servo_cmd(current_target, fast_mode, cfg);
                        // Resetear estado de alcanzado porque hay nuevo objetivo
                        reached = false;
                        moving = true;
                    }
                }
            }

            // Leer estado del servo
            ServoStatusMsg est;
            if (operating && xQueuePeek(g_queues.servo_status, &est, 0) == pdTRUE)
            {
                if (est.status == ServoStatusType::Moving)
                {
                    moving = true;
                    reached = false;
                }
                else if (est.status == ServoStatusType::Reached && !reached)
                {
                    moving = false;
                    reached = true;
                    reached_tick = xTaskGetTickCount();
                    ESP_LOGI(TAG, "*** OBJETIVO ALCANZADO: %d° ***", est.current_angle);
                }
            }

            // Hold de 8 segundos después de alcanzar objetivo
            if (reached && (xTaskGetTickCount() - reached_tick) >= pdMS_TO_TICKS(cfg->hold_target_ms))
            {
                ESP_LOGI(TAG, "*** HOLD COMPLETADO - SISTEMA LISTO ***");
                operating = false;
                moving = false;
                reached = false;
                fast_mode = false;
                start_btn_was_pressed = false;
                first_read = true;
                
                // Suspender tareas de operación
                vTaskSuspend(g_handles.sensor);
                vTaskSuspend(g_handles.servo);
                vTaskSuspend(g_handles.speed_button);
                vTaskResume(g_handles.ready_led);
                vTaskResume(g_handles.start_button);
                
                ESP_LOGI(TAG, "Sistema listo para nueva operación");
            }

            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }

    void app_tasks_create()
    {
        g_queues.sensor = xQueueCreate(1, sizeof(SensorMsg));
        g_queues.buttons = xQueueCreate(AppConfig::BUTTON_QUEUE_LEN, sizeof(ButtonMsg));
        g_queues.servo_cmd = xQueueCreate(1, sizeof(ServoCmd));
        g_queues.servo_status = xQueueCreate(1, sizeof(ServoStatusMsg));

        xTaskCreate(SensorTask::run, sensor_cfg.name, 4096, &sensor_cfg, 3, &g_handles.sensor);
        xTaskCreate(ServoTask::run, servo_cfg.name, 4096, &servo_cfg, 3, &g_handles.servo);
        xTaskCreate(ButtonTask::run, start_btn_cfg.name, 2048, &start_btn_cfg, 4, &g_handles.start_button);
        xTaskCreate(ButtonTask::run, speed_btn_cfg.name, 2048, &speed_btn_cfg, 4, &g_handles.speed_button);
        xTaskCreate(ReadyLedTask::run, ready_led_cfg.name, 2048, &ready_led_cfg, 1, &g_handles.ready_led);
        xTaskCreate(TaskManager::run, manager_cfg.name, 4096, &manager_cfg, 5, &g_handles.manager);
    }
}