# Solución de Problemas

## Índice

- [Problemas de Alimentación](#problemas-de-alimentación)
- [Problemas de Conectividad WiFi](#problemas-de-conectividad-wifi)
- [Problemas con LCD](#problemas-con-lcd)
- [Problemas con Motor Paso a Paso](#problemas-con-motor-paso-a-paso)
- [Problemas con Sensores IR](#problemas-con-sensores-ir)
- [Problemas con Servo](#problemas-con-servo)
- [Problemas de Software](#problemas-de-software)
- [Resets y Watchdog](#resets-y-watchdog)
- [Problemas de Sincronización](#problemas-de-sincronización)
- [Debugging Avanzado](#debugging-avanzado)

---

## Problemas de Alimentación

### Síntoma: ESP32 se reinicia aleatoriamente

**Posibles causas:**

1. **Brownout (caída de voltaje)**
   - Batería descargada (<9V)
   - Capacitor de estabilización faltante
   - Buck converter mal configurado

**Diagnóstico:**
```cpp
// Habilitar debug de brownout en setup()
Serial.println("=== DIAGNÓSTICO DE ALIMENTACIÓN ===");
Serial.printf("Voltaje CPU: %.2fV\n", ESP.getVcc() / 1000.0);  // Solo en algunos ESP32

// Verificar brownout detector
esp_reset_reason_t reason = esp_reset_reason();
if (reason == ESP_RST_BROWNOUT) {
    Serial.println("⚠️ RESET POR BROWNOUT - Verificar alimentación");
}
```

**Soluciones:**

✅ **Solución 1: Verificar voltaje de batería**
```bash
# Usar multímetro
Batería 3S LiPo debe estar entre 9V - 12.6V
Si < 9V → Recargar batería
```

✅ **Solución 2: Verificar buck converter**
```bash
# Medir salida del buck con multímetro
Debe ser exactamente 5.0V ± 0.1V
Si no → Ajustar potenciómetro del buck
```

✅ **Solución 3: Instalar capacitor de estabilización**
```
Soldar capacitor electrolítico 1000µF/25V entre:
- Terminal positivo (+) → VCC batería
- Terminal negativo (-) → GND común

Ubicación: Lo más cerca posible de la batería
```

✅ **Solución 4: Deshabilitar brownout detector (temporal)**
```cpp
// En platformio.ini
board_build.arduino.memory_type = qio_qspi
board_build.f_flash = 80000000L
board_build.flash_mode = qio
build_flags =
    -DBOARD_HAS_PSRAM
    -D DISABLE_BROWNOUT_DETECTOR  ; ← Agregar esta línea
```

⚠️ **Advertencia**: Deshabilitar brownout es temporal, la causa raíz debe resolverse.

---

### Síntoma: Motor se mueve pero ESP32 se resetea

**Causa**: Pico de corriente del motor causa caída de voltaje.

**Soluciones:**

✅ **Alimentar motor de fuente separada**
```
Opción A (Recomendada):
┌─────────┐
│ Batería │──┬──→ Buck 1 (5V) → ESP32, LCD, sensores
│  11.1V  │  └──→ Buck 2 (12V) → Driver motor
└─────────┘
GND común entre todos

Opción B (Actual):
Capacitor 1000µF + verificar que buck soporte picos de 3A+
```

✅ **Reducir corriente del motor**
```cpp
// En Config.h - Reducir aceleración temporalmente
#define ACCEL_RAD_S2 1.0  // Era 1.5, reducir a 1.0

// Reducir velocidad
#define TARGET_RPM 3.0    // Era 5.0, reducir a 3.0
```

---

### Síntoma: LED WiFi parpadea pero ESP32 está apagado

**Causa**: Cortocircuito o conexión incorrecta.

**Diagnóstico:**
1. Desconectar TODO excepto ESP32
2. Conectar solo alimentación
3. Verificar que LED integrado del ESP32 enciende
4. Reconectar periféricos uno por uno

---

## Problemas de Conectividad WiFi

### Síntoma: No se conecta a WiFi

**Diagnóstico:**
```cpp
// Verificar en monitor serial:
// ✅ Correcto:
WiFi conectado
IP: 192.168.1.100
Servidor web iniciado

// ❌ Error:
WiFi conectado
IP: 0.0.0.0  ← Problema DHCP
```

**Soluciones:**

✅ **Solución 1: Verificar credenciales**
```cpp
// En Config.h
#define WIFI_SSID "TU_RED_WIFI"        // ← Verificar nombre exacto
#define WIFI_PASSWORD "TU_CONTRASEÑA"  // ← Case-sensitive

// SSID debe estar EXACTAMENTE como aparece en router
// No usar caracteres especiales (ñ, acentos, etc.)
```

✅ **Solución 2: Aumentar timeout**
```cpp
// En WebServerManager.cpp
WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

int timeout = 30;  // Aumentar de 20 a 30 segundos
while (WiFi.status() != WL_CONNECTED && timeout > 0) {
    delay(1000);
    Serial.print(".");
    timeout--;
}
```

✅ **Solución 3: Usar IP estática (si DHCP falla)**
```cpp
// En WebServerManager.cpp, después de WiFi.begin():
IPAddress local_IP(192, 168, 1, 100);      // IP deseada
IPAddress gateway(192, 168, 1, 1);         // IP del router
IPAddress subnet(255, 255, 255, 0);
IPAddress primaryDNS(8, 8, 8, 8);          // Google DNS

if (!WiFi.config(local_IP, gateway, subnet, primaryDNS)) {
    Serial.println("Falló configuración de IP estática");
}
```

✅ **Solución 4: Escanear redes disponibles**
```cpp
// Código de diagnóstico (agregar temporalmente en setup()):
int n = WiFi.scanNetworks();
Serial.println("Redes encontradas:");
for (int i = 0; i < n; ++i) {
    Serial.printf("%d: %s (%d dBm) %s\n",
        i + 1,
        WiFi.SSID(i).c_str(),
        WiFi.RSSI(i),
        WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "Abierta" : "Segura"
    );
}
```

✅ **Solución 5: Verificar canal WiFi**
```bash
# El ESP32 solo soporta WiFi 2.4GHz (canales 1-13)
# NO funciona con redes 5GHz

Configurar router en canal 1, 6 u 11 (menos interferencia)
Deshabilitar modo mixto, usar solo 802.11n
```

---

### Síntoma: WiFi se desconecta aleatoriamente

**Causa**: Interferencia, señal débil o power saving.

**Soluciones:**

✅ **Deshabilitar power saving**
```cpp
// En WebServerManager.cpp, después de WiFi.begin():
WiFi.setSleep(false);  // Deshabilitar modo sleep WiFi
```

✅ **Aumentar potencia de transmisión**
```cpp
WiFi.setTxPower(WIFI_POWER_19_5dBm);  // Potencia máxima
```

✅ **Acercar ESP32 al router**
```bash
Señal mínima recomendada: -70 dBm
Verificar con: WiFi.RSSI()
```

---

## Problemas con LCD

### Síntoma: LCD no muestra nada

**Diagnóstico paso a paso:**

1. **Verificar backlight (luz de fondo)**
   - Si hay luz azul/verde → Módulo I2C funciona, problema de contraste
   - Si no hay luz → Problema de alimentación o conexión

2. **Verificar dirección I2C**

```cpp
// Código I2C scanner (cargar temporalmente):
#include <Wire.h>

void setup() {
    Serial.begin(115200);
    Wire.begin(21, 22);  // SDA, SCL

    Serial.println("Escaneando bus I2C...");
    for(byte addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if(Wire.endTransmission() == 0) {
            Serial.printf("Dispositivo I2C encontrado en: 0x%02X\n", addr);
        }
    }
}

void loop() {}
```

**Direcciones comunes:**
- `0x27` (más común)
- `0x3F` (alternativa)

3. **Ajustar contraste**
   - Girar potenciómetro azul en módulo I2C con destornillador
   - Girar hasta que aparezcan caracteres

**Soluciones:**

✅ **Solución 1: Cambiar dirección I2C**
```cpp
// En Config.h
#define LCD_ADDRESS 0x3F  // Cambiar de 0x27 a 0x3F (o viceversa)
```

✅ **Solución 2: Verificar pines SDA/SCL**
```cpp
// Verificar en HardwareManager.cpp
Wire.begin(21, 22);  // GPIO 21 = SDA, GPIO 22 = SCL

// Si usas otros pines, actualizar también en Config.h
```

✅ **Solución 3: Reinicializar LCD**
```cpp
// En HardwareManager.cpp::inicializarHardware()
lcd->init();
delay(100);
lcd->backlight();
delay(100);
lcd->clear();
lcd->setCursor(0, 0);
lcd->print("Test");  // Si esto aparece, LCD funciona
```

---

### Síntoma: LCD muestra caracteres extraños

**Causa**: Problema de contraste o interferencia I2C.

**Soluciones:**

✅ **Ajustar contraste** (potenciómetro en módulo)

✅ **Reducir velocidad I2C**
```cpp
// En HardwareManager.cpp
Wire.setClock(100000);  // Reducir de 400kHz a 100kHz
```

✅ **Cables más cortos**
```bash
I2C no debe exceder 1 metro de cable
Usar cables blindados si hay interferencia
```

---

## Problemas con Motor Paso a Paso

### Síntoma: Motor no se mueve

**Diagnóstico:**

```cpp
// Verificar en monitor serial:
Serial.println("Motor moviéndose...");
// ¿Aparece este mensaje? → Código ejecuta, problema de hardware
// ¿No aparece? → Problema de software/lógica
```

**Verificaciones de hardware:**

1. **Verificar conexiones driver**
```
ESP32          Driver
─────────────────────
GPIO 18    →   STEP   ✓
GPIO 19    →   DIR    ✓
GPIO 5     →   ENABLE ✓ (debe estar LOW para habilitar)
GND        →   GND    ✓
```

2. **Verificar alimentación driver**
```
Driver         Fuente
─────────────────────
VMOT       →   12V (batería o buck)
GND        →   GND común
```

3. **Verificar conexión motor**
```
Driver     Motor NEMA
──────────────────────
A1/A2  →   Bobina A (un par de cables)
B1/B2  →   Bobina B (otro par de cables)

Si motor vibra pero no gira → Intercambiar A1/A2 o B1/B2
```

**Soluciones:**

✅ **Solución 1: Verificar pin ENABLE**
```cpp
// En HardwareManager.cpp::inicializarHardware()
pinMode(PIN_MOTOR_ENABLE, OUTPUT);
digitalWrite(PIN_MOTOR_ENABLE, LOW);  // LOW = habilitado
Serial.println("Motor ENABLE activado (LOW)");
```

✅ **Solución 2: Test manual del motor**
```cpp
// Código de prueba (cargar temporalmente):
void loop() {
    digitalWrite(PIN_MOTOR_ENABLE, LOW);

    // 200 pasos en una dirección
    for(int i = 0; i < 200; i++) {
        digitalWrite(PIN_MOTOR_STEP, HIGH);
        delayMicroseconds(1000);
        digitalWrite(PIN_MOTOR_STEP, LOW);
        delayMicroseconds(1000);
    }

    delay(1000);

    // Invertir dirección
    digitalWrite(PIN_MOTOR_DIR, !digitalRead(PIN_MOTOR_DIR));
}
```

✅ **Solución 3: Ajustar corriente del driver**
```bash
# Drivers A4988/DRV8825 tienen potenciómetro de corriente
# Girar LIGERAMENTE en sentido horario para aumentar corriente
# NO exceder especificación del motor (ej: 1.5A)

Vref = I_motor × 0.8
Para motor 1.5A: Vref = 1.5 × 0.8 = 1.2V

Medir Vref entre potenciómetro y GND con multímetro
```

---

### Síntoma: Motor se mueve pero vibra mucho

**Causa**: Configuración incorrecta de microstepping o velocidad muy alta.

**Soluciones:**

✅ **Configurar microstepping en driver**
```
Driver DRV8825/A4988:

MS1  MS2  MS3  Microstepping
───  ───  ───  ──────────────
LOW  LOW  LOW  Full step (ruidoso)
HIGH LOW  LOW  1/2 step
LOW  HIGH LOW  1/4 step
HIGH HIGH LOW  1/8 step
HIGH HIGH HIGH 1/16 step (recomendado)

Conectar MS1, MS2, MS3 a 3.3V para 1/16 microstepping
```

✅ **Reducir velocidad y aceleración**
```cpp
// En Config.h
#define TARGET_RPM 3.0       // Reducir de 5 a 3
#define ACCEL_RAD_S2 1.0     // Reducir de 1.5 a 1.0
```

---

### Síntoma: Motor pierde pasos

**Causa**: Carga mecánica excesiva, velocidad muy alta, o corriente insuficiente.

**Soluciones:**

✅ **Aumentar corriente del driver** (girar potenciómetro)

✅ **Reducir carga mecánica** (verificar fricción en catenarias)

✅ **Reducir velocidad**

✅ **Agregar delay después de movimientos**
```cpp
// En HardwareManager.cpp::moverAPosicion()
motor->runToPosition();
delay(500);  // Agregar estabilización
```

---

## Problemas con Sensores IR

### Síntoma: Sensor IR no detecta

**Diagnóstico:**

```cpp
// Test manual (cargar temporalmente):
void loop() {
    int valor = digitalRead(PIN_IR_HOME);
    Serial.printf("IR HOME: %d\n", valor);
    delay(200);

    // Sin objeto: debe mostrar HIGH (1)
    // Con objeto: debe mostrar LOW (0)
}
```

**Verificaciones:**

1. **LED indicador del sensor**
   - LED rojo encendido = sensor alimentado
   - LED rojo parpadea al detectar = funciona correctamente

2. **Ajustar sensibilidad**
   - Girar potenciómetro del sensor con destornillador
   - Girar hasta que LED parpadee al acercar objeto

3. **Distancia de detección**
```bash
Rango típico: 2-30 cm
Superficie reflectiva: mejor detección
Superficie negra mate: menor detección
```

**Soluciones:**

✅ **Verificar alimentación**
```
Sensor IR    ESP32
──────────────────
VCC      →   5V (o 3.3V según modelo)
GND      →   GND
OUT      →   GPIO correspondiente
```

✅ **Invertir lógica si es necesario**
```cpp
// Algunos sensores son lógica inversa:
bool detectado = !digitalRead(PIN_IR);  // Negar lectura
```

✅ **Reemplazar sensor defectuoso**
```bash
# Test con multímetro
Medir voltaje en pin OUT:
- Sin objeto: ~3.3V o ~5V
- Con objeto: ~0V

Si no cambia → Sensor defectuoso
```

---

### Síntoma: Detección intermitente

**Causa**: Vibración, iluminación ambiental, o superficie reflectiva irregular.

**Soluciones:**

✅ **Montar firmemente el sensor** (evitar vibración)

✅ **Agregar debounce en software**
```cpp
bool detectarConDebounce(int pin, int lecturas = 5) {
    int count = 0;
    for(int i = 0; i < lecturas; i++) {
        if(digitalRead(pin) == LOW) count++;
        delay(10);
    }
    return (count >= lecturas / 2);  // Mayoría debe detectar
}
```

✅ **Proteger de luz externa**
```bash
# Agregar tubo negro alrededor del sensor IR
# Evita luz solar directa o lámparas LED de alta frecuencia
```

---

## Problemas con Servo

### Síntoma: Servo no se mueve

**Diagnóstico:**

```cpp
// Test manual:
#include <ESP32Servo.h>
Servo servo;

void setup() {
    servo.attach(23);
    servo.write(0);
    delay(1000);
    servo.write(90);
    delay(1000);
    servo.write(180);
}
```

**Verificaciones:**

✅ **Alimentación adecuada**
```
Servo        Fuente
──────────────────
VCC (rojo)   → 5V (NO conectar a 3.3V)
GND (marrón) → GND
Signal (naranja) → GPIO 23

⚠️ Servos consumen hasta 2A en carga
   Conectar a buck converter, NO al pin 5V del ESP32
```

✅ **Capacitor en línea de alimentación**
```
Agregar capacitor 470µF entre VCC y GND del servo
Reduce picos de corriente
```

**Soluciones:**

✅ **Verificar configuración PWM**
```cpp
// En platformio.ini, verificar:
lib_deps = ESP32Servo

// En HardwareManager.cpp:
servo.setPeriodHertz(50);  // Frecuencia PWM 50Hz estándar
servo.attach(SERVO_PIN, 500, 2400);  // Min, Max microsegundos
```

✅ **Verificar ángulos en código actual**
Ver selección de código proporcionada:

```cpp
// En HardwareManager.cpp líneas 267-294
void HardwareManager::moverServo(int angulo) {
    servo.attach(SERVO_PIN);
    delay(100);

    int anguloReal;

    if (angulo == 90) {
        anguloReal = 90;     // centro (cerrado)
    } else {
        anguloReal = 180;    // extremo (abierto)
    }

    servo.write(anguloReal);
    // ...
}
```

⚠️ **Nota**: El código actual usa `180°` para abrir, pero según conversación debe ser `0°`.

**Corrección necesaria:**
```cpp
if (angulo == 90) {
    anguloReal = 90;     // centro (cerrado)
} else {
    anguloReal = 0;      // 0° (abierto) ← Cambiar de 180 a 0
}
```

---

## Problemas de Software

### Síntoma: Código no compila

**Errores comunes:**

❌ **Error: "WiFi.h: No such file"**
```bash
# Solución: Verificar platformio.ini
platform = espressif32
framework = arduino
```

❌ **Error: "Preferences.h not found"**
```bash
# Solución: Es parte del core ESP32, verificar:
platform = espressif32 @ ^6.0.0
```

❌ **Error: "multiple definition of..."**
```bash
# Causa: Archivos .cpp incluidos en lugar de .h

# Solución: En archivos .ino o main.cpp:
#include "Manager.h"      // ✓ Correcto
// #include "Manager.cpp"  // ✗ Incorrecto
```

---

### Síntoma: Monitor serial no muestra nada

**Soluciones:**

✅ **Verificar velocidad de baudios**
```bash
pio device monitor -b 115200

# Debe coincidir con:
Serial.begin(115200);
```

✅ **Verificar puerto COM correcto**
```bash
# Windows:
pio device list
# Buscar puerto COM (ej: COM3, COM5)

# Linux/Mac:
ls /dev/ttyUSB*
ls /dev/cu.*
```

✅ **Instalar driver USB**
```bash
# CP2102: https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers
# CH340: http://www.wch.cn/downloads/CH341SER_ZIP.html
```

---

## Resets y Watchdog

### Síntoma: Sistema se resetea durante procesos

**Diagnóstico:**

```cpp
void setup() {
    esp_reset_reason_t reason = esp_reset_reason();

    switch(reason) {
        case ESP_RST_POWERON:
            Serial.println("Reset: Power ON");
            break;
        case ESP_RST_SW:
            Serial.println("Reset: Software");
            break;
        case ESP_RST_PANIC:
            Serial.println("Reset: Exception/Panic");
            break;
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
            Serial.println("⚠️ Reset: WATCHDOG TIMEOUT");
            break;
        case ESP_RST_BROWNOUT:
            Serial.println("⚠️ Reset: BROWNOUT (voltaje bajo)");
            break;
        default:
            Serial.printf("Reset: Razón desconocida (%d)\n", reason);
    }
}
```

**Causa más común: Watchdog Timeout**

El sistema actual ya tiene configuración de watchdog a 60 segundos:

```cpp
// En main.cpp líneas 27-30
esp_task_wdt_init(60, true);  // 60 segundos timeout
```

**Si aún hay resets:**

✅ **Aumentar timeout a 90 segundos**
```cpp
esp_task_wdt_init(90, true);  // De 60 a 90 segundos
```

✅ **Verificar que tareas no bloqueen**
```cpp
// NUNCA hacer esto en una tarea:
while(true) {
    // código largo sin vTaskDelay
}  // ← Watchdog timeout

// Hacer esto:
while(true) {
    // código
    vTaskDelay(pdMS_TO_TICKS(100));  // ← Permite a watchdog revisar
}
```

---

## Problemas de Sincronización

### Síntoma: Interfaz no responde (bloqueada)

**Causa**: Flag de bloqueo no se liberó tras error en proceso.

**Diagnóstico:**
```cpp
// Agregar en StateManager::getEstado()
Serial.printf("Estado actual: %d, Web bloqueada: %d, Keypad bloqueada: %d\n",
    estadoActual, interfazWebBloqueada, interfazKeypadBloqueada);
```

**Soluciones:**

✅ **Agregar liberación en catch de errores**
```cpp
void ProcessManager::procesoIngreso() {
    state->bloquearInterfaz();

    try {
        // ... proceso ...
    } catch(...) {
        state->liberarInterfaz();  // ← Siempre liberar
        throw;
    }

    state->liberarInterfaz();
}
```

✅ **Reset manual del estado**
```cpp
// Agregar función de emergencia en StateManager:
void resetearSistema() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    estadoActual = MENU_PRINCIPAL;
    interfazWebBloqueada = false;
    interfazKeypadBloqueada = false;
    xSemaphoreGive(mutex);
}
```

---

## Debugging Avanzado

### Habilitar Logs Detallados

```cpp
// En platformio.ini
build_flags =
    -D CORE_DEBUG_LEVEL=5    ; 0=None, 5=Verbose
    -D LOG_LOCAL_LEVEL=ESP_LOG_VERBOSE
```

### Monitor Serial con Timestamps

```bash
pio device monitor --filter time
```

### Usar Core Dump en caso de panic

```cpp
// En platformio.ini
board_build.partitions = default.csv
monitor_filters = esp32_exception_decoder

# Al ocurrir crash, copiar stack trace y decodificar
```

### Monitorear uso de memoria

```cpp
void printMemoryStats() {
    Serial.printf("Heap libre: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("Heap mínimo: %d bytes\n", ESP.getMinFreeHeap());
    Serial.printf("PSRAM libre: %d bytes\n", ESP.getFreePsram());
}

// Llamar periódicamente en tareas críticas
```

### Verificar stack overflow de tareas

```cpp
// En cada tarea, al final del loop:
UBaseType_t stackHighWater = uxTaskGetStackHighWaterMark(NULL);
if(stackHighWater < 500) {
    Serial.printf("⚠️ Tarea %s: Stack casi lleno (%d bytes libres)\n",
        pcTaskGetName(NULL), stackHighWater);
}
```

---

## Contacto y Soporte

Para problemas no cubiertos en esta guía:

1. Revisar issues en GitHub del proyecto
2. Abrir nuevo issue con:
   - Descripción del problema
   - Output del monitor serial
   - Código relevante
   - Fotos de conexiones (si es hardware)

---

**Revisión**: v1.0
**Última actualización**: Enero 2026
