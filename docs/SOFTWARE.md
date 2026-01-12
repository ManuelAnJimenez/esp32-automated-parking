# Documentación de Software

## Índice

- [Visión General](#visión-general)
- [Arquitectura del Sistema](#arquitectura-del-sistema)
- [FreeRTOS y Multitasking](#freertos-y-multitasking)
- [Máquina de Estados](#máquina-de-estados)
- [Módulos y Managers](#módulos-y-managers)
- [Procesos Principales](#procesos-principales)
- [Sincronización y Concurrencia](#sincronización-y-concurrencia)
- [Persistencia de Datos](#persistencia-de-datos)
- [Configuración](#configuración)

## Visión General

El software del sistema está construido sobre **FreeRTOS** con una arquitectura de **4 tareas concurrentes** ejecutándose en los dos núcleos del ESP32. La comunicación entre tareas se realiza mediante una **máquina de estados centralizada** protegida con **mutex**, garantizando sincronización thread-safe.

### Stack Tecnológico

```
┌─────────────────────────────────────┐
│        Capa de Aplicación           │
│  ProcessManager, ParkingManager     │
├─────────────────────────────────────┤
│      Capa de Coordinación           │
│  StateManager, TaskManager          │
├─────────────────────────────────────┤
│      Capa de Hardware               │
│  HardwareManager, WebServerManager  │
├─────────────────────────────────────┤
│        Librerías / Drivers          │
│  AccelStepper, ESP32Servo, I2C, etc │
├─────────────────────────────────────┤
│          FreeRTOS / ESP-IDF         │
│    Task Scheduler, Mutex, Queues    │
├─────────────────────────────────────┤
│            Hardware (ESP32)         │
│        Dual-Core Xtensa LX6         │
└─────────────────────────────────────┘
```

## Arquitectura del Sistema

### Distribución de Tareas por Núcleo

El ESP32 tiene **2 núcleos independientes** (Core 0 y Core 1). La distribución se realiza estratégicamente:

```
╔════════════════════════════════════════════════════════════════╗
║                      ESP32 DUAL-CORE SYSTEM                    ║
╠════════════════════════════════╦═══════════════════════════════╣
║          CORE 0                ║          CORE 1               ║
║    (WiFi / Network)            ║   (Hardware / Processes)      ║
╠════════════════════════════════╬═══════════════════════════════╣
║                                ║                               ║
║  ┌──────────────────────────┐ ║  ┌─────────────────────────┐ ║
║  │   taskWebServer          │ ║  │  taskProcessExecutor    │ ║
║  │   Prioridad: 1           │ ║  │  Prioridad: 3 (ALTA)    │ ║
║  │   Stack: 8KB             │ ║  │  Stack: 10KB            │ ║
║  │                          │ ║  │                         │ ║
║  │  - Servidor HTTP async   │ ║  │  - Ejecuta procesos     │ ║
║  │  - Manejo de requests    │ ║  │  - Control de motor     │ ║
║  │  - JSON responses        │ ║  │  - Lógica de ingreso    │ ║
║  │  - WebSockets (futuro)   │ ║  │  - Lógica de retiro     │ ║
║  └──────────────────────────┘ ║  └─────────────────────────┘ ║
║                                ║                               ║
║                                ║  ┌─────────────────────────┐ ║
║                                ║  │  taskLCDDisplay         │ ║
║                                ║  │  Prioridad: 2           │ ║
║                                ║  │  Stack: 4KB             │ ║
║                                ║  │                         │ ║
║                                ║  │  - Actualiza LCD I2C    │ ║
║                                ║  │  - Lee StateManager     │ ║
║                                ║  │  - Refresco cada 100ms  │ ║
║                                ║  └─────────────────────────┘ ║
║                                ║                               ║
║                                ║  ┌─────────────────────────┐ ║
║                                ║  │  taskKeypadHandler      │ ║
║                                ║  │  Prioridad: 2           │ ║
║                                ║  │  Stack: 4KB             │ ║
║                                ║  │                         │ ║
║                                ║  │  - Lee teclado 4x4      │ ║
║                                ║  │  - Detecta pulsaciones  │ ║
║                                ║  │  - Cambia estados       │ ║
║                                ║  └─────────────────────────┘ ║
║                                ║                               ║
╚════════════════════════════════╩═══════════════════════════════╝
                   │                           │
                   └──────────┬────────────────┘
                              │
                    ┌─────────▼─────────┐
                    │   StateManager    │
                    │   (Mutex-locked)  │
                    │                   │
                    │  - Estado actual  │
                    │  - Mensaje LCD    │
                    │  - Flags interfaz │
                    └───────────────────┘
```

### Flujo de Comunicación

```
Usuario presiona tecla "1" (Ingresar)
           │
           ▼
    ┌──────────────────┐
    │ taskKeypadHandler│
    │  (Core 1)        │
    └──────┬───────────┘
           │ Cambia estado
           ▼
    ┌──────────────────┐
    │  StateManager    │ ◄────────── Mutex protección
    │  setEstado()     │
    └──────┬───────────┘
           │
           ├─────────────────────┬──────────────────┐
           ▼                     ▼                  ▼
    ┌──────────────┐     ┌──────────────┐   ┌──────────────┐
    │taskProcessExec│     │taskLCDDisplay│   │ taskWebServer│
    │ Lee estado   │     │ Lee mensaje  │   │ Lee flags    │
    │ Ejecuta      │     │ Actualiza LCD│   │ Actualiza UI │
    └──────────────┘     └──────────────┘   └──────────────┘
```

## FreeRTOS y Multitasking

### Definición de Tareas

**Archivo**: `TaskManager.cpp`

```cpp
void TaskManager::iniciarTareas() {
    // CORE 1: Proceso principal (alta prioridad)
    xTaskCreatePinnedToCore(
        taskProcessExecutor,     // Función de la tarea
        "ProcessExecutor",       // Nombre
        10240,                   // Stack size (10KB)
        this,                    // Parámetro (puntero a TaskManager)
        3,                       // Prioridad ALTA
        NULL,                    // Handle (no usado)
        1                        // Core 1
    );

    // CORE 1: Actualización de LCD
    xTaskCreatePinnedToCore(
        taskLCDDisplay,
        "LCDDisplay",
        4096,                    // 4KB suficiente para I2C
        this,
        2,                       // Prioridad media
        NULL,
        1                        // Core 1
    );

    // CORE 1: Lectura de teclado
    xTaskCreatePinnedToCore(
        taskKeypadHandler,
        "KeypadHandler",
        4096,
        this,
        2,                       // Prioridad media
        NULL,
        1                        // Core 1
    );

    // CORE 0: Servidor web (baja prioridad, pero dedicado)
    xTaskCreatePinnedToCore(
        taskWebServer,
        "WebServer",
        8192,                    // 8KB para HTTP async
        this,
        1,                       // Prioridad baja
        NULL,
        0                        // Core 0 (WiFi)
    );
}
```

### Prioridades de Tareas

| Tarea | Prioridad | Justificación |
|-------|-----------|---------------|
| ProcessExecutor | 3 (ALTA) | Control crítico de motor y procesos |
| LCDDisplay | 2 (MEDIA) | Feedback visual importante |
| KeypadHandler | 2 (MEDIA) | Entrada de usuario en tiempo real |
| WebServer | 1 (BAJA) | Red tolera latencias |

**Regla de oro**: Tareas de hardware crítico (motor, sensores) tienen prioridad sobre interfaz de usuario.

### Ciclos de Ejecución

```cpp
// taskProcessExecutor - Polling de estado cada 200ms
void taskProcessExecutor(void* param) {
    while(true) {
        EstadoSistema estado = state->getEstado();

        switch(estado) {
            case ESPERANDO_VEHICULO_INGRESO:
                // Ejecutar proceso de ingreso
                process->procesoIngreso();
                break;
            // ... otros estados
        }

        vTaskDelay(pdMS_TO_TICKS(200));  // FreeRTOS delay
    }
}

// taskLCDDisplay - Actualización cada 100ms
void taskLCDDisplay(void* param) {
    while(true) {
        String linea1 = state->getLinea1();
        String linea2 = state->getLinea2();
        hardware->lcdPrintLine(linea1, linea2);

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// taskKeypadHandler - Lectura cada 50ms
void taskKeypadHandler(void* param) {
    while(true) {
        char key = hardware->leerTeclado();
        if(key != NO_KEY) {
            // Procesar tecla
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// taskWebServer - Event-driven (no polling activo)
void taskWebServer(void* param) {
    // El servidor async maneja eventos automáticamente
    while(true) {
        vTaskDelay(pdMS_TO_TICKS(1000));  // Keep-alive
    }
}
```

## Máquina de Estados

### Estados Definidos

**Archivo**: `StateManager.h`

```cpp
enum EstadoSistema {
    // Estados principales
    MENU_PRINCIPAL,                    // Esperando comando
    SISTEMA_OCUPADO,                   // Proceso en ejecución

    // Estados de ingreso
    ESPERANDO_VEHICULO_INGRESO,        // Esperando detección IR
    VEHICULO_INGRESANDO,               // Vehículo pasando

    // Estados de retiro
    ESPERANDO_CODIGO_RETIRO,           // Esperando input código
    VALIDANDO_CODIGO,                  // Verificando código
    VEHICULO_RETIRANDO,                // Vehículo saliendo

    // Estados administrativos
    RESET_EMERGENCIA_CODIGO,           // Solicita código reset
    MENU_ADMIN_CODIGO,                 // Solicita código admin

    // Estados especiales
    ERROR_SISTEMA,                     // Error crítico
    HOMING                             // Calibrando posición HOME
};
```

### Transiciones de Estado

```
                    POWER ON
                        │
                        ▼
                ┌───────────────┐
        ┌──────►│ MENU_PRINCIPAL│◄──────┐
        │       └───────┬───────┘       │
        │               │               │
        │  ┌────────────┼────────────┐  │
        │  │            │            │  │
        │  ▼            ▼            ▼  │
        │ [1]          [2]          [3] │
        │  │            │            │  │
        │  ▼            ▼            ▼  │
    ┌───┴─────────┐ ┌──────────┐ ┌──────────┐
    │ ESPERANDO_  │ │ESPERANDO_│ │  RESET_  │
    │ VEHICULO_   │ │ CODIGO_  │ │EMERGENCIA│
    │  INGRESO    │ │ RETIRO   │ │ _CODIGO  │
    └───┬─────────┘ └────┬─────┘ └────┬─────┘
        │                │              │
        ▼                ▼              ▼
    ┌──────────┐    ┌──────────┐   ┌──────────┐
    │VEHICULO_ │    │VALIDANDO_│   │ SISTEMA_ │
    │INGRESANDO│    │ CODIGO   │   │ OCUPADO  │
    └───┬──────┘    └────┬─────┘   └────┬─────┘
        │                │              │
        │                ▼              │
        │         ┌──────────┐         │
        │         │VEHICULO_ │         │
        │         │RETIRANDO │         │
        │         └────┬─────┘         │
        │              │               │
        └──────────────┴───────────────┘
                       │
                       ▼
                 MENU_PRINCIPAL
```

### Implementación Thread-Safe

**Archivo**: `StateManager.cpp`

```cpp
class StateManager {
private:
    EstadoSistema estadoActual;
    String mensajeLCD_linea1;
    String mensajeLCD_linea2;

    bool interfazWebBloqueada;
    bool interfazKeypadBloqueada;

    SemaphoreHandle_t mutex;  // Protección concurrencia

public:
    StateManager() {
        mutex = xSemaphoreCreateMutex();  // Crear mutex
        estadoActual = MENU_PRINCIPAL;
    }

    // Cambiar estado (thread-safe)
    void setEstado(EstadoSistema nuevoEstado) {
        xSemaphoreTake(mutex, portMAX_DELAY);  // Lock
        estadoActual = nuevoEstado;
        xSemaphoreGive(mutex);                 // Unlock
    }

    // Leer estado (thread-safe)
    EstadoSistema getEstado() {
        xSemaphoreTake(mutex, portMAX_DELAY);
        EstadoSistema estado = estadoActual;
        xSemaphoreGive(mutex);
        return estado;
    }

    // Actualizar mensaje LCD (thread-safe)
    void setMensajeDisplay(String linea1, String linea2) {
        xSemaphoreTake(mutex, portMAX_DELAY);
        mensajeLCD_linea1 = linea1;
        mensajeLCD_linea2 = linea2;
        xSemaphoreGive(mutex);
    }

    // Bloquear interfaz (thread-safe)
    void bloquearInterfaz() {
        xSemaphoreTake(mutex, portMAX_DELAY);
        interfazWebBloqueada = true;
        interfazKeypadBloqueada = true;
        estadoActual = SISTEMA_OCUPADO;
        xSemaphoreGive(mutex);
    }

    // Liberar interfaz (thread-safe)
    void liberarInterfaz() {
        xSemaphoreTake(mutex, portMAX_DELAY);
        interfazWebBloqueada = false;
        interfazKeypadBloqueada = false;
        estadoActual = MENU_PRINCIPAL;
        mensajeLCD_linea1 = "Sistema Parking";
        mensajeLCD_linea2 = "1=In 2=Out";
        xSemaphoreGive(mutex);
    }
};
```

## Módulos y Managers

### 1. HardwareManager

**Responsabilidad**: Abstracción de hardware, control de bajo nivel.

```cpp
class HardwareManager {
private:
    AccelStepper* motor;
    Servo servo;
    LiquidCrystal_I2C* lcd;
    Keypad* keypad;

public:
    // Motor paso a paso
    void moverAPosicion(int posicion);
    void hacerHoming();
    bool moverMotorConTimeout(long pasos, int timeout);

    // Servo barrera
    void moverServo(int angulo);  // 0° = abierto, 90° = cerrado

    // Sensores IR
    bool detectarIRHome();
    bool detectarIRMin();
    bool detectarVehiculoPor3Segundos();  // IR BARRERA
    void detectarYEsperarIRBarrera();
    bool esperarCicloCompletoIR(int pin);

    // LCD
    void lcdPrintLine(String linea1, String linea2);
    void lcdClear();

    // Teclado
    char leerTeclado();
    String leerCodigoTeclado(int digitos);  // Lee N dígitos

    // Utilidades
    void inicializarHardware();
};
```

### 2. ParkingManager

**Responsabilidad**: Gestión de espacios, códigos y persistencia.

```cpp
class ParkingManager {
private:
    Preferences preferences;  // EEPROM emulada

    bool parkingOcupado[NUM_ESPACIOS];      // Array booleano
    String codigosParking[NUM_ESPACIOS];    // Códigos de 4 dígitos

public:
    // Gestión de espacios
    bool hayEspaciosLibres();
    int buscarPrimerEspacioLibre();
    int contarEspaciosOcupados();

    // Búsqueda y validación
    int buscarCodigoParking(String codigo);
    bool validarCodigo(String codigo);

    // Códigos
    String generarCodigoAleatorio();  // 4 dígitos únicos

    // Setters
    void setParkingOcupado(int indice, bool ocupado);
    void setCodigoParking(int indice, String codigo);

    // Getters
    bool isParkingOcupado(int indice);
    String getCodigoParking(int indice);

    // Persistencia
    void cargarEstado();   // Lee de Preferences
    void guardarEstado();  // Escribe a Preferences
};
```

### 3. ProcessManager

**Responsabilidad**: Lógica de procesos de negocio (ingreso, retiro, reset, admin).

```cpp
class ProcessManager {
private:
    HardwareManager* hardware;
    ParkingManager* parking;
    StateManager* state;

public:
    // Proceso principal de ingreso
    void procesoIngreso();
    /*
    1. Detectar vehículo (IR BARRERA, 3s)
    2. Abrir barrera (servo 0°)
    3. Esperar ciclo IR PLATAFORMA (detecta → deja detectar)
    4. Cerrar barrera (servo 90°)
    5. Generar código
    6. Asignar espacio
    7. Mover a posición de almacenamiento
    8. Guardar estado
    */

    // Proceso principal de retiro
    void procesoRetiro(String codigo);
    /*
    1. Validar código
    2. Buscar espacio asociado
    3. Mover plataforma a posición salida
    4. Esperar IR BARRERA (2s)
    5. Abrir barrera (servo 0°)
    6. Esperar ciclo IR PLATAFORMA (sale)
    7. Cerrar barrera (servo 90°)
    8. Liberar espacio
    9. Volver a HOME
    10. Guardar estado
    */

    // Procesos administrativos
    void procesoReinicioEmergencia();
    /*
    Solicita código "1234"
    - Opción 1: Hacer homing y liberar todos los espacios
    - Opción *: Cancelar
    */

    void procesoMenuAdministrador();
    /*
    Solicita código "5678"
    Muestra estadísticas:
    - Espacios ocupados / libres
    - Códigos activos
    */

    // Utilidades
    void mostrarMenuPrincipal();
    void moverConIndicadorLCD(int posicion);
};
```

### 4. StateManager

**Responsabilidad**: Gestión centralizada de estado y sincronización.

Ya descrito en sección [Máquina de Estados](#máquina-de-estados).

### 5. TaskManager

**Responsabilidad**: Creación y coordinación de tareas FreeRTOS.

Ya descrito en sección [FreeRTOS y Multitasking](#freertos-y-multitasking).

### 6. WebServerManager

**Responsabilidad**: Servidor HTTP, API REST, interfaz web.

```cpp
class WebServerManager {
private:
    AsyncWebServer server;
    StateManager* state;
    ParkingManager* parking;

public:
    void iniciar();
    /*
    Configura endpoints:
    - GET /            → Página HTML principal
    - GET /status      → JSON con estado sistema
    - POST /ingresar   → Inicia proceso ingreso
    - POST /retirar    → Inicia proceso retiro (requiere código)
    - POST /admin      → Consulta admin (requiere código)
    */

    String generarHTML();
    String generarJSON();
};
```

## Procesos Principales

### Proceso de Ingreso (Detallado)

**Archivo**: `ProcessManager.cpp::procesoIngreso()`

```cpp
void ProcessManager::procesoIngreso() {
    // ============ VERIFICACIONES INICIALES ============
    if(!parking->hayEspaciosLibres()) {
        hardware->lcdPrintLine("Parking lleno", "");
        delay(3000);
        mostrarMenuPrincipal();
        return;
    }

    int posicionActual = parking->buscarPrimerEspacioLibre() + 1;

    // ============ PASO 1: DETECTAR VEHÍCULO ============
    Serial.println("=== INGRESO: Esperando vehículo ===");
    hardware->moverServo(90);  // Barrera cerrada

    if(!hardware->detectarVehiculoPor3Segundos()) {
        // Usuario canceló con *
        hardware->lcdPrintLine("Cancelado", "");
        delay(1000);
        mostrarMenuPrincipal();
        return;
    }

    // ============ PASO 2: ABRIR BARRERA ============
    hardware->lcdPrintLine("Abriendo pluma", "");
    hardware->moverServo(0);  // Barrera abierta
    Serial.println("Pluma subida - Vehículo puede ingresar");
    delay(1000);

    // ============ PASO 3: ESPERAR ENTRADA COMPLETA ============
    hardware->lcdPrintLine("Ingrese vehiculo", "Pluma abierta");
    Serial.println("Esperando ciclo completo IR1: detecta → deja de detectar...");

    if(!hardware->esperarCicloCompletoIR(PIN_IR_BARRERA)) {
        // Timeout o cancelación
        hardware->moverServo(90);  // Cerrar barrera
        hardware->lcdPrintLine("Timeout", "Reintente");
        delay(3000);
        mostrarMenuPrincipal();
        return;
    }

    // ============ PASO 4: ESPERAR 2 SEGUNDOS ============
    hardware->lcdPrintLine("Vehiculo paso", "Cerrando en 2s");
    Serial.println("Esperando 2 segundos antes de cerrar pluma...");
    delay(2000);

    // ============ PASO 5: CERRAR BARRERA ============
    hardware->lcdPrintLine("Cerrando pluma", "");
    hardware->moverServo(90);  // Barrera cerrada
    Serial.println("Pluma cerrada");
    delay(1000);

    // ============ PASO 6: GENERAR CÓDIGO Y ASIGNAR ============
    int espacioLibre = parking->buscarPrimerEspacioLibre();
    String codigo = parking->generarCodigoAleatorio();

    parking->setParkingOcupado(espacioLibre, true);
    parking->setCodigoParking(espacioLibre, codigo);
    parking->guardarEstado();

    // ============ PASO 7: MOSTRAR CÓDIGO EN LCD ============
    hardware->lcdPrintLine("Codigo: " + codigo, "Parking " + String(espacioLibre + 1));
    Serial.printf("Código asignado: %s para espacio P%d\n", codigo.c_str(), espacioLibre + 1);
    delay(5000);  // 5 segundos para que usuario vea código

    // ============ PASO 8: MOVER A POSICIÓN ============
    if(posicionActual != 1) {
        moverConIndicadorLCD(posicionActual);
    } else {
        hardware->lcdPrintLine("Ya en posicion", String(posicionActual));
        delay(2000);
    }

    hardware->lcdPrintLine("Ingreso completo", "");
    delay(2000);
    mostrarMenuPrincipal();
}
```

### Proceso de Retiro (Detallado)

**Archivo**: `ProcessManager.cpp::procesoRetiro(String codigo)`

```cpp
void ProcessManager::procesoRetiro(String codigo) {
    // ============ PASO 1: VALIDAR CÓDIGO ============
    Serial.printf("=== RETIRO: Validando código %s ===\n", codigo.c_str());

    int indiceParking = parking->buscarCodigoParking(codigo);

    if(indiceParking == -1) {
        hardware->lcdPrintLine("Codigo invalido", "Reintente");
        Serial.println("Código no encontrado");
        delay(3000);
        mostrarMenuPrincipal();
        return;
    }

    Serial.printf("Código válido - Parking %d\n", indiceParking + 1);
    int posicionObjetivo = indiceParking + 1;

    // ============ PASO 2: MOVER PLATAFORMA A SALIDA ============
    hardware->lcdPrintLine("Moviendo P" + String(posicionObjetivo), "a salida");
    Serial.printf("Moviendo plataforma %d a posición de salida\n", posicionObjetivo);

    moverConIndicadorLCD(posicionObjetivo);

    hardware->lcdPrintLine("En posicion", "Acerque vehiculo");
    delay(2500);

    // ============ PASO 3: ESPERAR VEHÍCULO EN BARRERA ============
    Serial.println("=== RETIRO PASO 2: Esperando IR1 (barrera) ===");
    hardware->detectarYEsperarIRBarrera();  // Detecta + espera 2s
    Serial.println("RETIRO: IR1 detectó vehículo en barrera");

    // ============ PASO 4: ABRIR BARRERA ============
    hardware->lcdPrintLine("Abriendo pluma", "");
    hardware->moverServo(0);  // Barrera abierta
    Serial.println("RETIRO: Pluma levantada - Vehículo puede salir");
    delay(1000);

    // ============ PASO 5: ESPERAR SALIDA COMPLETA ============
    Serial.println("=== RETIRO PASO 3: Esperando salida (IR2) ===");
    hardware->lcdPrintLine("Retire vehiculo", "Pluma abierta");

    if(!hardware->esperarCicloCompletoIR(PIN_IR_PLATAFORMA)) {
        // Timeout
        hardware->moverServo(90);  // Cerrar por seguridad
        hardware->lcdPrintLine("Timeout salida", "");
        delay(3000);
        mostrarMenuPrincipal();
        return;
    }

    Serial.println("RETIRO PASO 4: Vehículo salió completamente");

    // ============ PASO 6: ESPERAR Y CERRAR ============
    hardware->lcdPrintLine("Vehiculo salio", "Cerrando en 2s");
    Serial.println("RETIRO PASO 4: Esperando 2 segundos antes de cerrar pluma...");
    delay(2000);

    hardware->lcdPrintLine("Cerrando pluma", "");
    hardware->moverServo(90);  // Barrera cerrada
    Serial.println("RETIRO PASO 5: Pluma bajada");
    delay(1000);

    // ============ PASO 7: LIBERAR ESPACIO ============
    parking->setParkingOcupado(indiceParking, false);
    parking->setCodigoParking(indiceParking, "");
    parking->guardarEstado();

    Serial.printf("Parking %d liberado\n", indiceParking + 1);

    // ============ PASO 8: MOSTRAR DISPONIBILIDAD ============
    int ocupados = parking->contarEspaciosOcupados();
    int libres = NUM_ESPACIOS - ocupados;

    hardware->lcdPrintLine("Parking disponible", String(libres) + " de " + String(NUM_ESPACIOS));
    Serial.printf("Espacios: %d ocupados, %d libres\n", ocupados, libres);
    delay(4000);

    // ============ PASO 9: VOLVER A HOME (OPCIONAL) ============
    hardware->lcdPrintLine("Volviendo a HOME", "");
    Serial.println("RETIRO PASO 6: Haciendo homing...");
    hardware->hacerHoming();

    hardware->lcdPrintLine("En HOME", "Sistema listo");
    delay(2500);

    hardware->lcdPrintLine("Sistema reiniciado", "");
    delay(3000);

    hardware->lcdPrintLine("Todos parkings", "libres ahora");
    delay(3500);

    mostrarMenuPrincipal();
}
```

## Sincronización y Concurrencia

### Problemas de Concurrencia Resueltos

#### Problema 1: Race Condition en Estado

**Escenario**: taskKeypadHandler y taskWebServer intentan cambiar estado simultáneamente.

**Solución**: Mutex en StateManager

```cpp
// Sin mutex (PELIGROSO):
void setEstado(EstadoSistema nuevo) {
    estadoActual = nuevo;  // ← Puede corromperse si 2 tareas escriben a la vez
}

// Con mutex (SEGURO):
void setEstado(EstadoSistema nuevo) {
    xSemaphoreTake(mutex, portMAX_DELAY);  // Espera turno
    estadoActual = nuevo;                   // Escritura atómica
    xSemaphoreGive(mutex);                  // Libera
}
```

#### Problema 2: Watchdog Timer Timeout

**Escenario**: Procesos largos (>10s) causaban resets del ESP32.

**Solución**: Configuración global de watchdog a 60 segundos.

**Archivo**: `main.cpp`

```cpp
void setup() {
    // ============ CONFIGURAR WATCHDOG TIMER ============
    // Los procesos pueden tardar hasta 40 segundos
    esp_task_wdt_init(60, true);  // 60 segundos, panic enabled
    Serial.println("Watchdog configurado: 60 segundos timeout");

    // ... resto de inicialización
}
```

**Arquitectura anterior (problemática)**:
- KEYPAD llamaba `procesoIngreso()` directamente desde `taskKeypadHandler`
- Bloqueaba la tarea por 30+ segundos con `delay()`
- Watchdog detectaba task no respondiendo → RESET

**Arquitectura actual (correcta)**:
- KEYPAD cambia estado a `ESPERANDO_VEHICULO_INGRESO`
- `taskProcessExecutor` detecta el estado y ejecuta `procesoIngreso()`
- Todas las tareas responden periódicamente al watchdog

#### Problema 3: Bloqueo Mutuo de Interfaces

**Escenario**: Usuario usa KEYPAD y WEB simultáneamente, causando operaciones superpuestas.

**Solución**: Flags de bloqueo en StateManager

```cpp
void ProcessManager::procesoIngreso() {
    state->bloquearInterfaz();  // Bloquea WEB y KEYPAD

    // ... ejecutar proceso completo ...

    state->liberarInterfaz();   // Desbloquea al terminar
}

// En taskKeypadHandler:
if(state->interfazKeypadBloqueada()) {
    // Ignorar pulsaciones
    return;
}

// En taskWebServer:
if(state->interfazWebBloqueada()) {
    server.send(423, "application/json", "{\"error\":\"Sistema ocupado\"}");
    return;
}
```

## Persistencia de Datos

### Biblioteca Preferences (EEPROM Emulada)

ESP32 no tiene EEPROM real, pero usa **NVS** (Non-Volatile Storage) en flash.

**Archivo**: `ParkingManager.cpp`

```cpp
void ParkingManager::guardarEstado() {
    preferences.begin("parking", false);  // false = read/write

    // Guardar array de ocupación como string compacto
    String estadoOcupacion = "";
    for(int i = 0; i < NUM_ESPACIOS; i++) {
        estadoOcupacion += parkingOcupado[i] ? "1" : "0";
    }
    preferences.putString("ocupacion", estadoOcupacion);

    // Guardar cada código individualmente
    for(int i = 0; i < NUM_ESPACIOS; i++) {
        String key = "codigo_" + String(i);
        preferences.putString(key.c_str(), codigosParking[i]);
    }

    preferences.end();
    Serial.println("Estado guardado en Preferences");
}

void ParkingManager::cargarEstado() {
    preferences.begin("parking", true);  // true = read-only

    // Cargar ocupación
    String estadoOcupacion = preferences.getString("ocupacion", "000000");
    for(int i = 0; i < NUM_ESPACIOS && i < estadoOcupacion.length(); i++) {
        parkingOcupado[i] = (estadoOcupacion.charAt(i) == '1');
    }

    // Cargar códigos
    for(int i = 0; i < NUM_ESPACIOS; i++) {
        String key = "codigo_" + String(i);
        codigosParking[i] = preferences.getString(key.c_str(), "");
    }

    preferences.end();
    Serial.println("Estado cargado desde Preferences");
}
```

### Formato de Almacenamiento

```
NVS Partition "parking":
─────────────────────────────────
Key: "ocupacion"     → Value: "101001"   (6 chars, 1=ocupado, 0=libre)
Key: "codigo_0"      → Value: "1234"
Key: "codigo_1"      → Value: ""
Key: "codigo_2"      → Value: "5678"
Key: "codigo_3"      → Value: ""
Key: "codigo_4"      → Value: "9012"
Key: "codigo_5"      → Value: ""
```

### Persistencia tras Reset

```
1. ESP32 power-on o reset
2. setup() ejecuta: parking->cargarEstado()
3. Sistema recupera espacios ocupados y códigos
4. Usuario puede retirar vehículos con códigos anteriores
```

## Configuración

### Archivo Config.h

**Archivo**: `Config.h`

```cpp
// ============ CONFIGURACIÓN DE RED ============
#define WIFI_SSID "TU_RED_WIFI"
#define WIFI_PASSWORD "TU_CONTRASEÑA"
#define WIFI_TIMEOUT 20000  // 20 segundos

// ============ PINES GPIO ============
// Motor paso a paso
#define PIN_MOTOR_STEP 18
#define PIN_MOTOR_DIR 19
#define PIN_MOTOR_ENABLE 5

// Servo
#define PIN_SERVO 23

// Sensores IR
#define PIN_IR_HOME 25
#define PIN_IR_MIN 27
#define PIN_IR_BARRERA 26        // Entrada/salida
#define PIN_IR_PLATAFORMA 32     // Sobre plataforma

// LCD I2C
#define PIN_LCD_SDA 21
#define PIN_LCD_SCL 22
#define LCD_ADDRESS 0x27         // O 0x3F si no funciona

// Teclado 4x4
#define KEYPAD_ROWS 4
#define KEYPAD_COLS 4
byte KEYPAD_ROW_PINS[KEYPAD_ROWS] = {12, 14, 33, 15};
byte KEYPAD_COL_PINS[KEYPAD_COLS] = {4, 16, 17, 2};

// LED WiFi
#define PIN_LED_WIFI 13

// ============ MOTOR ============
#define TARGET_RPM 5.0            // Velocidad: 5 RPM
#define ACCEL_RAD_S2 1.5          // Aceleración: 1.5 rad/s²
#define HOMING_TIMEOUT 60000      // Timeout homing: 60s

#define STEPS_PER_REV 200         // Motor estándar
#define MICROSTEPS 16             // Driver configurado 1/16
#define EFFECTIVE_STEPS (STEPS_PER_REV * MICROSTEPS)  // 3200

// Distancia entre plataformas (en pasos)
#define STEPS_ENTRE_POSICIONES 5000

// ============ PARKING ============
#define NUM_ESPACIOS 6            // 6 plataformas

// Códigos administrativos
#define CODIGO_ADMIN "5678"
#define CODIGO_RESET "1234"

// ============ TIMEOUTS ============
#define IR_DETECTION_TIMEOUT 30000     // 30s para detectar vehículo
#define PROCESS_MAX_TIMEOUT 120000     // 2 minutos por proceso

// ============ DELAYS ============
#define LCD_REFRESH_RATE 100           // 100ms
#define KEYPAD_SCAN_RATE 50            // 50ms
#define PROCESS_POLL_RATE 200          // 200ms
```

---

**Revisión**: v1.0
**Última actualización**: Enero 2026
