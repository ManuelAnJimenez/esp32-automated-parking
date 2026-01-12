#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_task_wdt.h>
#include "Config.h"
#include "StateManager.h"
#include "HardwareManager.h"
#include "StorageManager.h"
#include "ParkingManager.h"
#include "ProcessManager.h"
#include "WebServerManager.h"
#include "TaskManager.h"

// ============ OBJETOS GLOBALES ============
StateManager state;
HardwareManager hardware;
StorageManager storage;
ParkingManager parking(&hardware, &storage);
ProcessManager process(&hardware, &parking);
WebServerManager webServer(&hardware, &parking, &state);
TaskManager taskMgr(&state, &hardware, &parking, &webServer, &process);

// ============ SETUP ============
void setup() {
    Serial.begin(115200);
    delay(500);

    // ============ CONFIGURAR WATCHDOG TIMER ============
    // Incrementar timeout del watchdog a 60 segundos (los procesos pueden tardar hasta 40s)
    esp_task_wdt_init(60, true);  // 60 segundos, panic enabled
    Serial.println("Watchdog configurado: 60 segundos timeout");

    // Detectar causa del reinicio
    esp_reset_reason_t reset_reason = esp_reset_reason();
    Serial.println("\n\n=== SISTEMA DE PARKING CON FREERTOS INICIANDO ===");
    Serial.print("Causa del último reinicio: ");
    switch(reset_reason) {
        case ESP_RST_POWERON:   Serial.println("Power-on"); break;
        case ESP_RST_SW:        Serial.println("Software reset"); break;
        case ESP_RST_PANIC:     Serial.println("Exception/panic"); break;
        case ESP_RST_INT_WDT:   Serial.println("Interrupt watchdog"); break;
        case ESP_RST_TASK_WDT:  Serial.println("Task watchdog"); break;
        case ESP_RST_WDT:       Serial.println("Other watchdog"); break;
        case ESP_RST_DEEPSLEEP: Serial.println("Deep sleep wake"); break;
        case ESP_RST_BROWNOUT:  Serial.println("⚠️ BROWNOUT (Batería débil!)"); break;
        case ESP_RST_SDIO:      Serial.println("SDIO reset"); break;
        default:                Serial.println("Desconocida"); break;
    }

    randomSeed(analogRead(0));

    // Inicializar StateManager (debe ser primero)
    state.init();
    Serial.println("StateManager inicializado");

    // Inicializar hardware
    hardware.init();
    Serial.println("Hardware inicializado");

    delay(1000);

    // Cargar estado de EEPROM
    state.setMensajeDisplay("Cargando datos", "");
    parking.init();
    Serial.println("Parking Manager inicializado");

    // Mostrar estado de NVS
    state.setMensajeDisplay("Sistema Listo",
                           storage.isNVSDisponible() ? "NVS: OK" : "NVS: NO DISP");
    vTaskDelay(pdMS_TO_TICKS(2000));

    // Calibrar posición inicial
    parking.calibrarPosicionInicial();
    Serial.println("Calibración completada");

    // Inicializar WiFi y servidor web
    webServer.init();
    Serial.println("Web Server inicializado");

    // Mostrar menú principal
    state.setMensajeDisplay("1:Ingr 2:Retir", "3:Reset 4:Admin");

    Serial.println("=== SISTEMA LISTO ===\n");
    Serial.println("Inicializando Tasks FreeRTOS...");

    // Inicializar TaskManager (crea todas las tasks)
    taskMgr.init();

    Serial.println("\n=== FREERTOS ACTIVO ===");
    Serial.println("Tasks ejecutándose en background");
    Serial.println("LCD se actualiza automáticamente");
    Serial.println("Web siempre responsive");
    Serial.println("Keypad con baja prioridad");
}

// ============ LOOP ============
void loop() {
    // Con FreeRTOS, el loop queda vacío o con tareas mínimas
    // Todas las tareas se ejecutan en background mediante tasks

    // Opcional: Mostrar info de debug cada 10 segundos
    static unsigned long lastDebug = 0;
    if(millis() - lastDebug > 10000) {
        lastDebug = millis();

        Serial.println("\n=== STATUS DEL SISTEMA ===");
        Serial.printf("Estado: %s\n", state.getEstadoNombre().c_str());
        Serial.printf("Interfaz: %s\n",
                     state.getInterfaz() == NINGUNA ? "NINGUNA" :
                     state.getInterfaz() == KEYPAD ? "KEYPAD" : "WEB");
        Serial.printf("LCD L1: %s\n", state.getMensajeDisplay(0).c_str());
        Serial.printf("LCD L2: %s\n", state.getMensajeDisplay(1).c_str());
        Serial.printf("Heap libre: %d bytes\n", ESP.getFreeHeap());
        Serial.println("==========================\n");
    }

    // Yield para dar tiempo a las tasks
    vTaskDelay(pdMS_TO_TICKS(1000));
}
