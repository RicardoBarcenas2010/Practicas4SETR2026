/**
 * @file main.cpp
 * @author Ricardo Gabriel Barcenas Benitez (10118) y Daniela Lendali Valle Campos (10093)
 * 
 * @brief Control de servomotor mediante LDR con filtro de mediana y Task Manager
 */

#include "task_manager.hpp"

extern "C" void app_main(void)
{
    App::app_tasks_create();
}


/**
 * ============================================================================
 * RESPUESTAS A PREGUNTAS 
 * ============================================================================
 * 
 * 1. ¿Cuál es la diferencia entre usar una variable global y una cola para 
 *    comunicar datos?
 *    Una variable global permite acceso directo sin sincronización, lo que 
 *    puede causar condiciones de carrera, una cola proporciona comunicación 
 *    entre tareas con mecanismos de bloqueo y sincronización para que las tareas 
 *    esperen  datos sin consumir CPU.
 * 
 * 2. ¿Qué tarea queda bloqueada cuando espera datos de una cola?
 *    La tarea que llama a xQueueReceive() bloqueada hasta que haya datos disponibles
 *     en la cola. 
 * 
 * 3. ¿Por qué TaskManager debe concentrar las decisiones del sistema?
 *    
 *     Para evitar que múltiples tareas tomen decisiones independientes que puedan 
 *     causar conflictos. TaskManager  tiene visión global del estado del sistema y 
 *     puede coordinar todas las tareas.
 * 
 * 4. ¿Por qué pvParameters es más flexible que crear una función distinta por 
 *    tarea?
 pvParameters permite reutilizar el mismo código de tarea con diferentes 
 *    configuraciones (pines, tiempos, nombres). Por ejemplo, ButtonTask se usa 
 *    tanto para Start como para Speed con diferentes configuraciones, evitando 
 *    duplicar código.
 * 
 * 5. ¿Qué diferencia existe entre suspender una tarea y bloquearla esperando 
 *    una cola?
 *     vTaskSuspend coloca la tarea en estado SUSPENDED, donde no consume CPU 
 *    y solo puede reanudarse con vTaskResume. Bloquear en una cola pone la tarea
 *    en estado BLOCKED, pero se desbloqueará cuando llegue un mensaje o expire el timeout.
 * 
 * 6. ¿Qué efecto tiene aumentar el tamaño de la ventana del filtro de mediana?
 *     Una ventana más grande reduce la capacidad de  respuesta a cambios rápidos en la iluminación.
 * 
 * 7. ¿Por qué un filtro de mediana rechaza picos mejor que un promedio simple?
 *    El filtro de mediana selecciona el valor central de las muestras 
 *    ordenadas, ignorando los (picos). El 
 * 
 * 8. ¿Qué ocurre si se presiona Start-operation mientras el servo está en 
 *    movimiento?
 *     El código ignora el evento porque elbotón Start está suspendido durante la operación 
 * 
 * 9. ¿Cómo se garantiza que el botón de velocidad solo funcione durante la 
 *    operación?
 *     La tarea SpeedButton está suspendida cuando no hay movimiento del servo. Solo se reanuda 
 *      al inicio de la operación y se vuelve a suspender al finalizar.
 * 
 * 10. ¿Por qué un constexpr en C++ es preferible a #define para constantes 
 *     tipadas?
 *     constexpr ofrece seguridad de tipos, evaluación en tiempo de compilación y permite 
 *     depuración. #define es un reemplazo textual sin tipo, sin ámbito y puede causar errores.
 * 
 * * ============================================================================
 * Cnclusiones
 * ============================================================================
 *    Aprendimos la comunicación entre tareas con colas que es lo correcto para comunicar tareas 
 * y  se bloqueen esperando datos sin consumir CPU y el filtro de mediana es excelente para eliminar ruido 
 *    y da un valor más estable.Tambien pasar estructuras de configuración como parámetro
 *    permite reutilizar la misma función para diferentes tareas. Esta práctica nos enseñó a trabajar de
 *    forma organizada, dividiendoel código en archivos por responsabilidad y asi llevar un orden.
 */