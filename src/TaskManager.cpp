#include "TaskManager.h"

TaskManager::TaskManager(StateManager* st, HardwareManager* hw,
                         ParkingManager* pm, WebServerManager* ws, ProcessManager* pr)
    : state(st), hardware(hw), parking(pm), webServer(ws), process(pr),
      taskLCDHandle(NULL), taskWebHandle(NULL), taskProcessHandle(NULL),
      taskKeypadHandle(NULL), taskTimeoutHandle(NULL) {
}

void TaskManager::init() {
    Serial.println("Inicializando Tasks de FreeRTOS...");

    // Crear Task: LCD Update (Alta prioridad - visual feedback)
    xTaskCreatePinnedToCore(
        taskLCDUpdate,
        "LCDUpdate",
        STACK_LCD_UPDATE,
        this,
        PRIORITY_LCD_UPDATE,
        &taskLCDHandle,
        1  // Core 1
    );

    // Crear Task: Web Server (Media-Alta prioridad)
    xTaskCreatePinnedToCore(
        taskWebServer,
        "WebServer",
        STACK_WEB_SERVER,
        this,
        PRIORITY_WEB_SERVER,
        &taskWebHandle,
        0  // Core 0 (mismo core que WiFi)
    );

    // Crear Task: Process Executor (Media-Alta prioridad)
    xTaskCreatePinnedToCore(
        taskProcessExecutor,
        "ProcessExec",
        STACK_PROCESS_EXEC,
        this,
        PRIORITY_PROCESS_EXEC,
        &taskProcessHandle,
        1  // Core 1
    );

    // Crear Task: Keypad Handler (Media-Baja prioridad)
    xTaskCreatePinnedToCore(
        taskKeypadHandler,
        "KeypadHandler",
        STACK_KEYPAD_HANDLER,
        this,
        PRIORITY_KEYPAD_HANDLER,
        &taskKeypadHandle,
        1  // Core 1
    );

    // Crear Task: Timeout Checker (Baja prioridad)
    xTaskCreatePinnedToCore(
        taskTimeoutChecker,
        "TimeoutCheck",
        STACK_TIMEOUT_CHECK,
        this,
        PRIORITY_TIMEOUT_CHECK,
        &taskTimeoutHandle,
        0  // Core 0
    );

    Serial.println("Todas las tasks creadas exitosamente");

    // Mostrar info de tasks
    Serial.println("=== TASKS CREADAS ===");
    Serial.printf("LCD Update: Stack=%d, Priority=%d, Core=1\n",
                  STACK_LCD_UPDATE, PRIORITY_LCD_UPDATE);
    Serial.printf("Web Server: Stack=%d, Priority=%d, Core=0\n",
                  STACK_WEB_SERVER, PRIORITY_WEB_SERVER);
    Serial.printf("Process Executor: Stack=%d, Priority=%d, Core=1\n",
                  STACK_PROCESS_EXEC, PRIORITY_PROCESS_EXEC);
    Serial.printf("Keypad Handler: Stack=%d, Priority=%d, Core=1\n",
                  STACK_KEYPAD_HANDLER, PRIORITY_KEYPAD_HANDLER);
    Serial.printf("Timeout Checker: Stack=%d, Priority=%d, Core=0\n",
                  STACK_TIMEOUT_CHECK, PRIORITY_TIMEOUT_CHECK);
}

// ============ TASK 1: LCD UPDATE (Actualización en tiempo real) ============
void TaskManager::taskLCDUpdate(void* param) {
    TaskManager* manager = static_cast<TaskManager*>(param);
    String lineaAnterior1 = "";
    String lineaAnterior2 = "";

    Serial.println("Task LCD Update iniciada");

    while(1) {
        // Leer mensajes del estado global
        String linea1 = manager->state->getMensajeDisplay(0);
        String linea2 = manager->state->getMensajeDisplay(1);

        // Solo actualizar si cambió (evita parpadeo)
        if(linea1 != lineaAnterior1 || linea2 != lineaAnterior2) {
            manager->hardware->lcdClear();
            if(linea1.length() > 0) {
                manager->hardware->lcdPrint(linea1, 0, 0);
            }
            if(linea2.length() > 0) {
                manager->hardware->lcdPrint(linea2, 1, 0);
            }

            lineaAnterior1 = linea1;
            lineaAnterior2 = linea2;

            Serial.print("LCD actualizado: [");
            Serial.print(linea1);
            Serial.print("] [");
            Serial.print(linea2);
            Serial.println("]");
        }

        // Actualizar cada 200ms (5 veces por segundo)
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

// ============ TASK 2: WEB SERVER (Servidor web siempre responsive) ============
void TaskManager::taskWebServer(void* param) {
    TaskManager* manager = static_cast<TaskManager*>(param);

    Serial.println("Task Web Server iniciada");

    while(1) {
        // Manejar peticiones web
        manager->webServer->handleClient();

        // Yield rápido para no saturar
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ============ TASK 3: PROCESS EXECUTOR (Máquina de estados de procesos) ============
void TaskManager::taskProcessExecutor(void* param) {
    TaskManager* manager = static_cast<TaskManager*>(param);

    Serial.println("Task Process Executor iniciada");

    while(1) {
        EstadoSistema estadoActual = manager->state->getEstado();

        // Ejecutar lógica según el estado (máquina de estados)
        switch(estadoActual) {
            case MENU_PRINCIPAL:
                // En menú, no hacer nada
                break;

            case ESPERANDO_VEHICULO_INGRESO:
                // Ingreso iniciado desde WEB - ejecutar proceso completo
                {
                    // IMPORTANTE: Cambiar estado INMEDIATAMENTE para evitar re-ejecución
                    manager->state->setEstado(SISTEMA_OCUPADO);

                    Serial.println("Ejecutando ingreso desde WEB");
                    manager->process->procesoIngreso();

                    // Liberar interfaz (esto también resetea estado a MENU_PRINCIPAL)
                    manager->state->liberarInterfaz();
                }
                break;

            case DETECTANDO_VEHICULO_INGRESO:
                // Estado obsoleto - no se usa
                break;

            case VALIDANDO_CODIGO_RETIRO:
                // Retiro iniciado desde WEB - ejecutar proceso con código de StateManager
                {
                    // IMPORTANTE: Cambiar estado INMEDIATAMENTE para evitar re-ejecución
                    manager->state->setEstado(SISTEMA_OCUPADO);

                    String codigo = manager->state->getCodigoTemporal();
                    Serial.printf("Ejecutando retiro desde WEB con código: %s\n", codigo.c_str());
                    manager->process->procesoRetiro(codigo);  // Pasar código desde WEB

                    // Liberar interfaz (esto también resetea estado a MENU_PRINCIPAL)
                    manager->state->liberarInterfaz();
                }
                break;

            case RESET_EMERGENCIA_CODIGO:
                // Reset emergencia iniciado - ejecutar proceso completo
                {
                    // IMPORTANTE: Cambiar estado INMEDIATAMENTE para evitar re-ejecución
                    manager->state->setEstado(SISTEMA_OCUPADO);

                    Serial.println("Ejecutando reset emergencia");
                    manager->process->procesoReinicioEmergencia();

                    // Liberar interfaz (esto también resetea estado a MENU_PRINCIPAL)
                    manager->state->liberarInterfaz();
                }
                break;

            case MENU_ADMIN_CODIGO:
                // Menu admin iniciado - ejecutar proceso completo
                {
                    // IMPORTANTE: Cambiar estado INMEDIATAMENTE para evitar re-ejecución
                    manager->state->setEstado(SISTEMA_OCUPADO);

                    Serial.println("Ejecutando menu admin");
                    manager->process->procesoMenuAdministrador();

                    // Liberar interfaz (esto también resetea estado a MENU_PRINCIPAL)
                    manager->state->liberarInterfaz();
                }
                break;

            case SISTEMA_OCUPADO:
                // Sistema ocupado ejecutando proceso - no hacer nada
                break;

            default:
                break;
        }

        // Ejecutar cada 100ms
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ============ TASK 4: KEYPAD HANDLER (Lectura de teclado con baja prioridad) ============
void TaskManager::taskKeypadHandler(void* param) {
    TaskManager* manager = static_cast<TaskManager*>(param);

    Serial.println("Task Keypad Handler iniciada");

    // Esperar un poco antes de empezar (para que WiFi se estabilice)
    vTaskDelay(pdMS_TO_TICKS(2000));
    Serial.println("Keypad: Iniciando lectura...");

    while(1) {
        // IMPORTANTE: Leer keypad SIN delay interno para mejor timing
        char key = manager->hardware->leerTecla();

        if(key) {
            Serial.print("KEYPAD: Tecla detectada: ");
            Serial.println(key);

            // Verificar si puede tomar control
            if(manager->state->intentarBloquearInterfaz(KEYPAD)) {
                Serial.print("KEYPAD: Tecla procesada: ");
                Serial.println(key);

                EstadoSistema estadoActual = manager->state->getEstado();

                // Solo procesar si estamos en menú principal
                if(estadoActual == MENU_PRINCIPAL) {
                    if(key == '1') {
                        // Iniciar ingreso - IGUAL QUE WEB: cambiar estado
                        Serial.println("KEYPAD: Solicitando proceso de ingreso");
                        manager->state->setEstado(ESPERANDO_VEHICULO_INGRESO);
                        manager->state->setMensajeDisplay("Proceso ingreso", "iniciado KEYPAD");
                        // NO liberar interfaz aquí - lo hará ProcessExecutor
                    } else if(key == '2') {
                        // Iniciar retiro - CAMBIAR ESTADO (código vacío = pedir por keypad)
                        Serial.println("KEYPAD: Solicitando proceso de retiro");
                        manager->state->setCodigoTemporal("");  // Código vacío = pedir en proceso
                        manager->state->setEstado(VALIDANDO_CODIGO_RETIRO);
                        manager->state->setMensajeDisplay("Proceso retiro", "iniciado KEYPAD");
                        // NO liberar interfaz aquí - lo hará ProcessExecutor
                    } else if(key == '3') {
                        // Reset emergencia - CAMBIAR ESTADO
                        Serial.println("KEYPAD: Solicitando reset emergencia");
                        manager->state->setEstado(RESET_EMERGENCIA_CODIGO);
                        // NO actualizar LCD aquí - el proceso lo hará inmediatamente
                    } else if(key == '4') {
                        // Menú admin - CAMBIAR ESTADO
                        Serial.println("KEYPAD: Solicitando menu admin");
                        manager->state->setEstado(MENU_ADMIN_CODIGO);
                        // NO actualizar LCD aquí - el proceso lo hará inmediatamente
                    }
                } else {
                    Serial.printf("KEYPAD: Estado actual no es MENU_PRINCIPAL (estado=%d)\n", estadoActual);
                }
            } else {
                // Interfaz ocupada por WEB
                Serial.println("KEYPAD: Bloqueado por WEB");
            }

            // Delay adicional después de detectar tecla (anti-rebote)
            vTaskDelay(pdMS_TO_TICKS(200));
        }

        // Leer cada 100ms (aumentado de 50ms para mejor estabilidad)
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ============ TASK 5: TIMEOUT CHECKER (Verificación de timeouts) ============
void TaskManager::taskTimeoutChecker(void* param) {
    TaskManager* manager = static_cast<TaskManager*>(param);

    Serial.println("Task Timeout Checker iniciada");

    while(1) {
        // Verificar timeout
        manager->state->verificarTimeout();

        // Verificar cada 5 segundos
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void TaskManager::suspendTask(TaskHandle_t handle) {
    if(handle != NULL) {
        vTaskSuspend(handle);
    }
}

void TaskManager::resumeTask(TaskHandle_t handle) {
    if(handle != NULL) {
        vTaskResume(handle);
    }
}
