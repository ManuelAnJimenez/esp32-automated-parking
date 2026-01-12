#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "StateManager.h"
#include "HardwareManager.h"
#include "ParkingManager.h"
#include "WebServerManager.h"
#include "ProcessManager.h"

// ============ PRIORIDADES DE TASKS ============
#define PRIORITY_LCD_UPDATE     3  // Alta - Actualización visual
#define PRIORITY_WEB_SERVER     2  // Media-Alta - Servidor web
#define PRIORITY_PROCESS_EXEC   2  // Media-Alta - Ejecución de procesos
#define PRIORITY_KEYPAD_HANDLER 1  // Media-Baja - Lectura de teclado
#define PRIORITY_TIMEOUT_CHECK  1  // Media-Baja - Verificación de timeouts

// ============ TAMAÑOS DE STACK ============
#define STACK_LCD_UPDATE     2048
#define STACK_WEB_SERVER     8192
#define STACK_PROCESS_EXEC   4096
#define STACK_KEYPAD_HANDLER 2048
#define STACK_TIMEOUT_CHECK  1024

class TaskManager {
private:
    StateManager* state;
    HardwareManager* hardware;
    ParkingManager* parking;
    WebServerManager* webServer;
    ProcessManager* process;

    // Handles de las tasks
    TaskHandle_t taskLCDHandle;
    TaskHandle_t taskWebHandle;
    TaskHandle_t taskProcessHandle;
    TaskHandle_t taskKeypadHandle;
    TaskHandle_t taskTimeoutHandle;

    // Funciones estáticas para las tasks (requerido por FreeRTOS)
    static void taskLCDUpdate(void* param);
    static void taskWebServer(void* param);
    static void taskProcessExecutor(void* param);
    static void taskKeypadHandler(void* param);
    static void taskTimeoutChecker(void* param);

public:
    TaskManager(StateManager* st, HardwareManager* hw,
                ParkingManager* pm, WebServerManager* ws, ProcessManager* pr);

    void init();
    void suspendTask(TaskHandle_t handle);
    void resumeTask(TaskHandle_t handle);
};

#endif
