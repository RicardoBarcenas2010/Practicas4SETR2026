#include "task_manager.hpp"

extern "C" void app_main(void)
{
    App::app_tasks_create();
}


#include "task_manager.hpp"

extern "C" void app_main(void)
{
    App::app_tasks_create();
}

/**
 * ============================================================================
 * PRÁCTICA 4 - SISTEMAS EMBEBIDOS EN TIEMPO REAL
 * ============================================================================
 * 
 * @file main.cpp
 * @author [TU NOMBRE COMPLETO]
 * @date [FECHA ACTUAL]
 * @version 1.0
 * 
 * @brief Control de servomotor mediante LDR con filtro de mediana y Task Manager
 * 
 * ============================================================================
 * RESPUESTAS A PREGUNTAS DE LA PRÁCTICA
 * ============================================================================
 * 
 * 1. ¿Cuál es la diferencia entre usar una variable global y una cola para 
 *    comunicar datos?
 *    
 *    R: Una variable global permite acceso directo sin sincronización, lo que 
 *    puede causar condiciones de carrera y corrupción de datos. Una cola 
 *    FreeRTOS proporciona comunicación segura entre tareas con mecanismos de 
 *    bloqueo y sincronización integrados, permitiendo que las tareas esperen 
 *    datos sin consumir CPU.
 * 
 * 2. ¿Qué tarea queda bloqueada cuando espera datos de una cola?
 *    
 *    R: La tarea que llama a xQueueReceive() con un tiempo de espera (timeout) 
 *    mayor que 0 queda bloqueada (estado BLOCKED) hasta que haya datos 
 *    disponibles en la cola. Por ejemplo, ServoTask queda bloqueada en 
 *    xQueueReceive(g_queues.servo_cmd, &cmd, portMAX_DELAY).
 * 
 * 3. ¿Por qué TaskManager debe concentrar las decisiones del sistema?
 *    
 *    R: Para centralizar la lógica de control y evitar que múltiples tareas 
 *    tomen decisiones independientes que puedan causar conflictos. TaskManager 
 *    tiene visión global del estado del sistema y puede coordinar todas las 
 *    tareas mediante suspensiones/reanudaciones y envío de comandos.
 * 
 * 4. ¿Por qué pvParameters es más flexible que crear una función distinta por 
 *    tarea?
 *    
 *    R: pvParameters permite reutilizar el mismo código de tarea con diferentes 
 *    configuraciones (pines, tiempos, nombres). Por ejemplo, ButtonTask se usa 
 *    tanto para Start como para Speed con diferentes configuraciones, evitando 
 *    duplicar código.
 * 
 * 5. ¿Qué diferencia existe entre suspender una tarea y bloquearla esperando 
 *    una cola?
 *    
 *    R: vTaskSuspend coloca la tarea en estado SUSPENDED, donde no consume CPU 
 *    y solo puede reanudarse explícitamente con vTaskResume. Bloquear en una 
 *    cola (xQueueReceive) pone la tarea en estado BLOCKED, pero se desbloqueará 
 *    automáticamente cuando llegue un mensaje o expire el timeout.
 * 
 * 6. ¿Qué efecto tiene aumentar el tamaño de la ventana del filtro de mediana?
 *    
 *    R: Una ventana más grande produce un filtrado más suave y elimina mejor 
 *    el ruido impulsivo, pero introduce más latencia y reduce la capacidad de 
 *    respuesta a cambios rápidos en la iluminación.
 * 
 * 7. ¿Por qué un filtro de mediana rechaza picos mejor que un promedio simple?
 *    
 *    R: El filtro de mediana selecciona el valor central de las muestras 
 *    ordenadas, ignorando completamente los valores extremos (picos). El 
 *    promedio simple se ve afectado por todos los valores, incluyendo picos.
 * 
 * 8. ¿Qué ocurre si se presiona Start-operation mientras el servo está en 
 *    movimiento?
 *    
 *    R: El código ignora el evento porque verifica !operating. Además, el 
 *    botón Start está suspendido durante la operación 
 *    (vTaskSuspend(g_handles.start_button)), por lo que no puede generar eventos.
 * 
 * 9. ¿Cómo se garantiza que el botón de velocidad solo funcione durante la 
 *    operación?
 *    
 *    R: La tarea SpeedButton está suspendida (vTaskSuspend) cuando no hay 
 *    operación activa. Solo se reanuda al inicio de la operación y se vuelve a 
 *    suspender al finalizar.
 * 
 * 10. ¿Por qué un constexpr en C++ es preferible a #define para constantes 
 *     tipadas?
 *     
 *     R: constexpr ofrece seguridad de tipos, ámbito de namespace, evaluación 
 *     en tiempo de compilación y permite depuración. #define es un reemplazo 
 *     textual sin tipo, sin ámbito y puede causar errores sutiles.
 * 
 * ============================================================================

 * ============================================================================
 */