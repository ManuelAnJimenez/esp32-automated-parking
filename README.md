# Sistema Automatizado de Estacionamiento con ESP32

Sistema inteligente de estacionamiento multi-nivel basado en ESP32 con arquitectura FreeRTOS, capaz de gestionar 6 plataformas de estacionamiento mediante un sistema mecánico de catenarias y cadenas.

![ESP32](https://img.shields.io/badge/ESP32-Dual--Core-blue)
![FreeRTOS](https://img.shields.io/badge/FreeRTOS-Multitasking-green)
![PlatformIO](https://img.shields.io/badge/PlatformIO-Build-orange)
![License](https://img.shields.io/badge/License-MIT-yellow)

## 📋 Tabla de Contenidos

- [Características Principales](#características-principales)
- [Arquitectura del Sistema](#arquitectura-del-sistema)
- [Hardware](#hardware)
- [Software](#software)
- [Instalación](#instalación)
- [Uso](#uso)
- [Documentación Técnica](#documentación-técnica)
- [Solución de Problemas](#solución-de-problemas)
- [Contribuciones](#contribuciones)
- [Licencia](#licencia)

## ✨ Características Principales

- **Control Dual**: Interfaz web WiFi + teclado matricial físico 3x4
- **Capacidad**: 6 espacios de estacionamiento independientes
- **Sistema Mecánico**: 4 catenarias y 2 cadenas para movimiento vertical
- **Autenticación**: Sistema de códigos aleatorios de 4 dígitos
- **Tiempo Real**: Arquitectura FreeRTOS con múltiples tareas concurrentes
- **Seguridad**: Mutex para sincronización, watchdog de 60 segundos
- **Feedback Visual**: LCD I2C 16x2 (muestra menú principal y acciones en tiempo real para usuarios cercanos) + interfaz web responsive
- **Sensores IR**: 4 sensores infrarrojos para detección y posicionamiento
- **Persistencia**: Almacenamiento en Preferences (EEPROM)

## 🏗️ Arquitectura del Sistema

### Arquitectura de Hardware

El sistema utiliza un mecanismo de transporte vertical basado en **2 cadenas con 4 catenarias** (2 por cadena):

```
          Motor Paso a Paso
                │
         ┌──────▼──────┐
         │ Eje con 2   │
         │ Catenarias  │ ◄─ Transmite movimiento
         └──────┬──────┘
                │
       ┌────────┴────────┐
       │                 │
   Cadena 1          Cadena 2
   (2 catenarias)    (2 catenarias)
       │                 │
   ┌───┴─────────────────┴───┐
   │  Eslabones superiores   │ ◄─ Plataformas pegadas
   │  Plataformas 1-6        │
   └─────────────────────────┘

   Sensores IR: HOME | MIN | BARRERA | PLATAFORMA
```

#### Componentes Principales

**Alimentación:**
- Batería LiPo 3S 11.1V
- Buck converter para regulación de voltaje
- Protección contra brownout

**Actuadores:**
- Motor paso a paso NEMA (5 RPM, aceleración 1.5 rad/s²) conectado al eje inferior
- Servomotor como pluma/barrera para permitir el paso de vehículos (90° cerrado, 0° abierto)

**Sensores (Todos IR):**
1. **IR HOME (GPIO 25)**: Detecta posición de referencia (home)
2. **IR MIN (GPIO 27)**: Detecta posición mínima del sistema
3. **IR BARRERA (GPIO 26)**: Detecta vehículo en entrada
4. **IR PLATAFORMA (GPIO 32)**: Detecta vehículo sobre plataforma

**Interfaz Humana:**
- LCD I2C 16x2 (dirección 0x27) - Muestra menú principal y feedback de todas las acciones en tiempo real
- Teclado matricial 3x4 - Control local del sistema
- LED indicador WiFi (GPIO 13) - Estado de conexión

### Arquitectura de Software

Sistema multitarea basado en FreeRTOS con 4 tareas principales ejecutándose en dual-core:

```
CORE 0 (WiFi/Network)          CORE 1 (Hardware/Process)
─────────────────────          ──────────────────────────
┌─────────────────┐            ┌──────────────────┐
│ taskWebServer   │            │ taskProcessExec  │
│  (Prioridad 1)  │            │  (Prioridad 3)   │
│  Puerto 80      │            │  Ejecuta Procesos│
└─────────────────┘            └──────────────────┘
                                ┌──────────────────┐
                                │ taskLCDDisplay   │
                                │  (Prioridad 2)   │
                                │  Actualiza LCD   │
                                └──────────────────┘
                                ┌──────────────────┐
                                │ taskKeypadHandler│
                                │  (Prioridad 2)   │
                                │  Lee Teclado     │
                                └──────────────────┘
```

**Managers Principales:**

- **StateManager**: Máquina de estados thread-safe con mutex
- **ProcessManager**: Lógica de ingreso, retiro, reset y admin
- **HardwareManager**: Abstracción de sensores y actuadores
- **ParkingManager**: Control de espacios y códigos
- **TaskManager**: Coordinador de tareas FreeRTOS
- **WebServerManager**: Servidor HTTP asíncrono

## 🔧 Hardware

### Lista de Componentes

| Componente | Modelo/Especificación | Cantidad |
|------------|----------------------|----------|
| Microcontrolador | ESP32 DevKit v1 (Dual-Core) | 1 |
| Motor Paso a Paso | NEMA 17 con driver | 1 |
| Servomotor | SG90 o similar (180°) | 1 |
| Sensor IR | Módulos IR digitales | 4 |
| LCD | 16x2 I2C (PCF8574) | 1 |
| Teclado | Matricial 3x4 | 1 |
| LED | Indicador WiFi | 1 |
| Batería | LiPo 3S 11.1V | 1 |
| Buck Converter | Ajustable a 5V/3.3V | 1 |
| Capacitor | 1000µF (estabilización) | 1 |
| Sistema Mecánico | 4 catenarias + 2 cadenas | 1 set |
| Plataformas | Base para vehículos | 6 |

### Pinout ESP32

```
┌─────────────────────────────────────┐
│         ESP32 Feather DevKit        │
├─────────────────────────────────────┤
│ GPIO 14  → STEP (Motor)             │
│ GPIO 27  → DIR (Motor)              │
│ ENABLE   → No conectado (-1)        │
│                                     │
│ GPIO 13  → Servo PWM                │
│                                     │
│ GPIO 25  → IR HOME                  │
│ GPIO 33  → IR MIN                   │
│ GPIO 26  → IR BARRERA               │
│ GPIO 32  → IR PLATAFORMA            │
│                                     │
│ GPIO 21  → SDA (LCD I2C)            │
│ GPIO 22  → SCL (LCD I2C)            │
│                                     │
│ GPIO 12,14,33,15 → Keypad Filas     │
│ GPIO 4,16,17     → Keypad Columnas  │
└─────────────────────────────────────┘
```

### Esquema de Conexión

Ver archivo detallado: [HARDWARE.md](docs/HARDWARE.md)

## 💻 Software

### Tecnologías Utilizadas

- **Framework**: Arduino (Espressif32)
- **RTOS**: FreeRTOS (dual-core task management)
- **Build System**: PlatformIO
- **Board**: Adafruit ESP32 Feather
- **Control Motor**: AccelStepper v1.64 (perfil trapezoidal)
- **Servo**: ESP32Servo v3.0.9
- **LCD**: LiquidCrystal_I2C v1.1.4
- **Teclado**: Keypad library

### Dependencias (platformio.ini)

```ini
platform = espressif32
board = featheresp32
framework = arduino
monitor_speed = 115200

lib_deps =
    marcoschwartz/LiquidCrystal_I2C@^1.1.4
    Keypad
    madhephaestus/ESP32Servo@^3.0.9
    waspinator/AccelStepper@^1.64
```

### Estructura del Proyecto

```
AVANCE1/
├── src/
│   ├── main.cpp                    # Inicialización y setup
│   ├── Config.cpp/h                # Configuración y constantes
│   ├── StateManager.cpp/h          # Máquina de estados
│   ├── ProcessManager.cpp/h        # Procesos principales
│   ├── HardwareManager.cpp/h       # Control de hardware
│   ├── ParkingManager.cpp/h        # Gestión de espacios
│   ├── StorageManager.cpp/h        # Persistencia NVS
│   ├── TaskManager.cpp/h           # Tareas FreeRTOS
│   └── WebServerManager.cpp/h      # Servidor web
├── docs/
│   ├── HARDWARE.md                 # Documentación hardware
│   ├── SOFTWARE.md                 # Arquitectura software
│   ├── API.md                      # API web y endpoints
│   └── TROUBLESHOOTING.md          # Solución de problemas
├── platformio.ini                  # Configuración PlatformIO
├── LICENSE                         # Licencia MIT
└── README.md                       # Este archivo
```

### Flujo de Operación

#### Proceso de Ingreso

1. Usuario inicia desde Web o Keypad
2. Sistema verifica espacios disponibles
3. Mueve plataforma libre a posición de entrada (si necesario)
4. Espera detección de vehículo (IR BARRERA, 3 segundos)
5. Abre barrera (servo 0°)
6. Detecta entrada completa del vehículo (IR PLATAFORMA)
7. Cierra barrera (servo 90°)
8. Genera código aleatorio 4 dígitos
9. Muestra código en LCD y Web
10. Mueve plataforma a posición de almacenamiento
11. Guarda estado en memoria

#### Proceso de Retiro

1. Usuario ingresa código de 4 dígitos
2. Sistema valida código y busca espacio
3. Mueve plataforma a posición de salida
4. Espera detección de vehículo (IR BARRERA)
5. Abre barrera (servo 0°)
6. Detecta salida completa (IR PLATAFORMA)
7. Cierra barrera (servo 90°)
8. Libera espacio y elimina código
9. Retorna a posición HOME
10. Actualiza estado

Ver detalles completos: [SOFTWARE.md](docs/SOFTWARE.md)

## 🚀 Instalación

### Requisitos Previos

- [PlatformIO](https://platformio.org/install) instalado
- Python 3.7+
- Cable USB para programar ESP32
- Driver CP2102 o CH340 (según tu ESP32)

### Pasos de Instalación

1. **Clonar el repositorio:**
```bash
git clone https://github.com/tu-usuario/sistema-estacionamiento-esp32.git
cd sistema-estacionamiento-esp32
```

2. **Configurar WiFi:**

Edita `src/Config.cpp` y actualiza tus credenciales:

```cpp
const char* WIFI_SSID = "TU_RED_WIFI";
const char* WIFI_PASSWORD = "TU_CONTRASEÑA";
```

**IMPORTANTE**: Por defecto el sistema usa:
- SSID: `Parking_System`
- Password: `parking123`

3. **Compilar y cargar:**

```bash
pio run -t upload
```

4. **Monitor serial (opcional):**

```bash
pio device monitor -b 115200
```

### Verificación

1. El LED WiFi debe encenderse cuando se conecte
2. LCD muestra menú principal
3. Accede a la IP que aparece en el monitor serial
4. Prueba el teclado presionando teclas

## 📱 Uso

### Interfaz Web

1. Conecta a la red WiFi
2. Abre navegador y ve a la IP del ESP32 (se muestra en LCD)
3. Usa los botones:
   - **Ingresar Vehículo**: Inicia proceso de ingreso
   - **Retirar Vehículo**: Solicita código para retiro
   - **Admin**: Consulta estado del sistema

### Interfaz Keypad (3x4)

**Menú Principal:**
```
1 = Ingresar vehículo
2 = Retirar vehículo
3 = Reset emergencia (requiere código)
* = Cancelar operación actual
# = Menú admin (requiere código)
```

**Códigos de Administrador:**
- Reset emergencia: `1111`
- Menú admin: `0000`

### Pantalla LCD (16x2)

La LCD cumple dos funciones principales:

**1. Menú Principal** (para usuarios cercanos al sistema):
```
┌────────────────┐
│1:Ingr 2:Retir  │  ← Opciones disponibles
│3:Reset 4:Admin │  ← Funciones administrativas
└────────────────┘
```

**2. Feedback en Tiempo Real** (durante operaciones):
```
┌────────────────┐
│Abriendo pluma  │  ← Acción actual
│                │  ← Estado/Info adicional
└────────────────┘

┌────────────────┐
│Codigo: 1234    │  ← Muestra código generado
│Parking 2       │  ← Ubicación asignada
└────────────────┘

┌────────────────┐
│Moviendo a P3   │  ← Movimiento del motor
│Por favor espere│  ← Instrucción al usuario
└────────────────┘
```

**Ejemplos de mensajes en tiempo real:**
- "Esperando vehiculo" → Al iniciar ingreso
- "Abriendo pluma" → Servo activándose
- "Ingrese vehiculo" → Listo para entrar
- "Codigo: XXXX" → Código asignado
- "Moviendo a P#" → Motor en operación
- "Ingreso completo" → Operación finalizada

## 📚 Documentación Técnica

- [Arquitectura de Hardware](docs/HARDWARE.md)
- [Arquitectura de Software](docs/SOFTWARE.md)
- [API Web y Endpoints](docs/API.md)
- [Solución de Problemas](docs/TROUBLESHOOTING.md)

## 🐛 Solución de Problemas

### Sistema se reinicia constantemente

**Causa**: Watchdog timer timeout (procesos >60s)
**Solución**: Verificar sensores IR y tiempos en `Config.h`

### Motor no se mueve

**Causa**: Driver no habilitado o pin ENABLE incorrecto
**Solución**: Verificar conexión GPIO 5 y voltaje de alimentación

### LCD no muestra nada

**Causa**: Dirección I2C incorrecta
**Solución**: Ejecutar I2C scanner, ajustar en `Config.h` (0x27 o 0x3F)

### WiFi no conecta

**Causa**: Credenciales incorrectas o señal débil
**Solución**: Verificar SSID/password en `Config.h`, acercar ESP32 al router

Ver más: [TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)

## 🤝 Contribuciones

Las contribuciones son bienvenidas. Por favor:

1. Fork el proyecto
2. Crea una rama para tu feature (`git checkout -b feature/AmazingFeature`)
3. Commit tus cambios (`git commit -m 'Add: AmazingFeature'`)
4. Push a la rama (`git push origin feature/AmazingFeature`)
5. Abre un Pull Request

## 📄 Licencia

Este proyecto está bajo la Licencia MIT. Ver archivo `LICENSE` para más detalles.

## 👨‍💻 Autores

**Manuel Jiménez & George Giler** - Proyecto de Sistema de Estacionamiento Automatizado

Universidad: ESPOL
Curso: SISTEMAS EMBEBIDOS
Año: 2026

## 🙏 Agradecimientos

- Comunidad ESP32
- Biblioteca AccelStepper por Mike McCauley
- ESPAsyncWebServer por me-no-dev
- Contribuidores de FreeRTOS

---

**Versión**: 1.0.0
**Última actualización**: Enero 2026
**Estado**: Producción ✅
