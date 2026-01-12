# Documentación de Hardware

## Índice

- [Visión General](#visión-general)
- [Sistema Mecánico](#sistema-mecánico)
- [Componentes Electrónicos](#componentes-electrónicos)
- [Esquemas de Conexión](#esquemas-de-conexión)
- [Especificaciones Técnicas](#especificaciones-técnicas)
- [Alimentación](#alimentación)
- [Ensamblaje](#ensamblaje)

## Visión General

El sistema de estacionamiento automatizado utiliza una arquitectura mecánica basada en **2 cadenas con 4 catenarias** (2 catenarias por cadena) para el transporte vertical de 6 plataformas independientes. El motor paso a paso se conecta a un eje inferior donde están montadas 2 catenarias que transmiten el movimiento a través de las cadenas. Las plataformas se fijan mediante eslabones superiores de las cadenas. El control electrónico se realiza mediante un ESP32 que coordina sensores, actuadores e interfaces de usuario.

## Sistema Mecánico

### Estructura de Catenarias y Cadenas

```
Vista Frontal del Sistema:

           Motor Paso a Paso (NEMA 17)
                    │
         ┌──────────▼──────────┐
         │   Eje Inferior      │
         │   ┌──────────────┐  │
         │   │ Catenaria 1  │  │  } Montadas en el eje
         │   │ Catenaria 2  │  │  } Transmiten movimiento
         │   └──────────────┘  │
         └──────────┬──────────┘
                    │
         ┌──────────┴──────────┐
         │                     │
    ┌────▼────┐          ┌────▼────┐
    │ CADENA 1│          │ CADENA 2│
    │         │          │         │
    │ ┌─────┐ │          │ ┌─────┐ │
    │ │Cat 1│ │          │ │Cat 3│ │  } 2 Catenarias
    │ │Cat 2│ │          │ │Cat 4│ │  } por cadena
    │ └─────┘ │          │ └─────┘ │
    │         │          │         │
    │ Eslabón │          │ Eslabón │  ← Plataformas pegadas
    │ ┌─────┐ │          │ ┌─────┐ │     aquí (superiores)
    │ │  P1 │ │          │ │  P4 │ │
    │ ├─────┤ │          │ ├─────┤ │
    │ │  P2 │ │          │ │  P5 │ │
    │ ├─────┤ │          │ ├─────┤ │
    │ │  P3 │ │          │ │  P6 │ │
    │ └─────┘ │          │ └─────┘ │
    └─────────┘          └─────────┘

   ┌────────────────────────────────┐
   │ IR HOME  (GPIO 25)             │ ← Posición referencia
   └────────────────────────────────┘
   ┌────────────────────────────────┐
   │ IR MIN   (GPIO 33)             │ ← Límite inferior
   └────────────────────────────────┘
```

### Características Mecánicas

- **Plataformas**: 6 niveles independientes (3 por cadena)
- **Sistema de tracción**: 2 cadenas, cada una con 2 catenarias (4 catenarias en total)
- **Eje motor**: Montado en la parte inferior con 2 catenarias que transmiten movimiento
- **Montaje de plataformas**: Fijadas a eslabones superiores de las cadenas
- **Motor**: Paso a paso NEMA 17 (200 pasos/revolución) conectado al eje inferior
- **Velocidad**: 5 RPM (configurable)
- **Aceleración**: 1.5 rad/s² (perfil trapezoidal)
- **Rango de movimiento**: HOME → Posición 1-6 → MIN

### Posicionamiento

El sistema utiliza un algoritmo de control de posición basado en:

1. **Homing al inicio**: El motor retrocede hasta detectar IR HOME
2. **Pasos calculados**: Cada plataforma está a una distancia conocida en pasos
3. **Verificación**: Sensores IR confirman posiciones críticas

## Componentes Electrónicos

### 1. Microcontrolador Principal

**ESP32 DevKit v1**
- CPU: Xtensa Dual-Core 32-bit LX6 @ 240 MHz
- RAM: 520 KB SRAM
- Flash: 4 MB
- WiFi: 802.11 b/g/n
- Bluetooth: v4.2 BR/EDR y BLE
- GPIOs: 34 pines (28 utilizables)
- ADC: 12-bit (18 canales)
- PWM: 16 canales
- I2C: 2 interfaces
- Voltaje: 3.3V lógica, 5V alimentación USB

### 2. Motor Paso a Paso

**NEMA 17 (o similar)**

| Especificación | Valor |
|----------------|-------|
| Pasos por revolución | 200 (1.8° por paso) |
| Voltaje nominal | 12V |
| Corriente por fase | 1.5A - 2A |
| Torque | 0.4 Nm mínimo |
| Driver | A4988, DRV8825 o TMC2208 |

**Conexiones Driver:**
```
ESP32        Driver        Motor
─────────────────────────────────
GPIO 14  →   STEP
GPIO 27  →   DIR
N/C      →   ENABLE (no conectado, driver siempre habilitado)
             MS1/MS2/MS3   (Microstepping)
             VMOT      →   12V (Batería)
             GND       →   GND común
             A1/A2     →   Bobina A
             B1/B2     →   Bobina B
```

**Configuración Microstepping:**
- Recomendado: 1/16 microstepping para suavidad
- Pasos efectivos: 200 × 16 = 3200 pasos/revolución

### 3. Servomotor (Pluma/Barrera)

**Función**: Actúa como pluma elevable para permitir el paso de vehículos

**SG90 o MG996R**

| Especificación | SG90 | MG996R |
|----------------|------|--------|
| Voltaje | 4.8V - 6V | 4.8V - 7.2V |
| Torque | 1.8 kg·cm | 11 kg·cm |
| Velocidad | 0.1s/60° | 0.17s/60° |
| Ángulo | 180° | 180° |
| Control | PWM 50Hz | PWM 50Hz |

**Conexión:**
```
Servo        ESP32
─────────────────
VCC (Rojo)   → 5V (Buck converter)
GND (Marrón) → GND
Signal (Naranja) → GPIO 13
```

**Posiciones:**
- **90°** = Barrera CERRADA (posición de reposo)
- **0°** = Barrera ABIERTA (giro 90° antihorario)

### 4. Sensores Infrarrojos (4 unidades)

**Módulos IR Digitales (FC-51 o similar)**

| Especificación | Valor |
|----------------|-------|
| Voltaje | 3.3V - 5V |
| Salida | Digital (HIGH/LOW) |
| Rango detección | 2-30 cm (ajustable) |
| LED indicador | Sí (rojo) |
| Ajuste sensibilidad | Potenciómetro |

**Conexiones:**

| Sensor | GPIO ESP32 | Función |
|--------|------------|---------|
| IR HOME | GPIO 25 | Detecta posición de referencia (HOME) |
| IR MIN | GPIO 33 | Detecta límite inferior del sistema |
| IR BARRERA | GPIO 26 | Detecta vehículo en entrada/salida |
| IR PLATAFORMA | GPIO 32 | Detecta vehículo sobre plataforma |

**Lógica de Operación:**
```
Estado Normal: HIGH (no detecta)
Estado Activo: LOW  (detecta objeto)
```

### 5. Pantalla LCD I2C

**LCD 16x2 con módulo I2C (PCF8574)**

| Especificación | Valor |
|----------------|-------|
| Tamaño | 16 caracteres × 2 líneas |
| Voltaje | 5V |
| Interfaz | I2C (2 cables) |
| Dirección I2C | 0x27 o 0x3F |
| Backlight | LED azul/verde |
| Contraste | Ajustable (potenciómetro) |

**Conexión I2C:**
```
LCD I2C      ESP32
─────────────────
VCC      →   5V
GND      →   GND
SDA      →   GPIO 21
SCL      →   GPIO 22
```

### 6. Teclado Matricial 3x4

**12 teclas (0-9, *, #)**

```
┌───┬───┬───┐
│ 1 │ 2 │ 3 │
├───┼───┼───┤
│ 4 │ 5 │ 6 │
├───┼───┼───┤
│ 7 │ 8 │ 9 │
├───┼───┼───┤
│ * │ 0 │ # │
└───┴───┴───┘
```

**Conexiones:**

| Pin Keypad | ESP32 | Función |
|------------|-------|---------|
| Fila 1 | GPIO 12 | Teclas 1, 2, 3 |
| Fila 2 | GPIO 14 | Teclas 4, 5, 6 |
| Fila 3 | GPIO 33 | Teclas 7, 8, 9 |
| Fila 4 | GPIO 15 | Teclas *, 0, # |
| Col 1 | GPIO 4 | Columna izquierda |
| Col 2 | GPIO 16 | Columna centro |
| Col 3 | GPIO 17 | Columna derecha |

### 7. LED Indicador WiFi

**LED de 5mm**

| Color | Estado |
|-------|--------|
| Apagado | WiFi desconectado |
| Encendido | WiFi conectado |
| Parpadeando | Intentando conectar |

**Conexión:**
```
GPIO 13 → Resistencia 220Ω → LED Ánodo → GND
```

## Esquemas de Conexión

### Diagrama de Conexión Completo

```
                           ┌─────────────────────┐
                           │      ESP32 DevKit   │
                           │                     │
    ┌──────────────────────┤ GPIO 14 (STEP)      │
    │  ┌───────────────────┤ GPIO 27 (DIR)       │
    │  │                   │                     │
    │  │                   │ GPIO 13 (Servo PWM) ├────→ Servo
    │  │                   │                     │
    │  │                   │ GPIO 25 (IR HOME)   ├────→ Sensor IR HOME
    │  │                   │ GPIO 33 (IR MIN)    ├────→ Sensor IR MIN
    │  │                   │ GPIO 26 (IR BARRERA)├────→ Sensor IR BARRERA
    │  │                   │ GPIO 32 (IR PLAT)   ├────→ Sensor IR PLATAFORMA
    │  │                   │                     │
    │  │                   │ GPIO 21 (SDA)       ├────→ LCD I2C
    │  │                   │ GPIO 22 (SCL)       ├────→ LCD I2C
    │  │                   │                     │
    │  │                   │ GPIO 12,14,33,15    ├────→ Keypad (Filas)
    │  │                   │ GPIO 4,16,17        ├────→ Keypad (Columnas)
    │  │                   │                     │
    │  │                   │ 5V                  ├────→ Buck Converter OUT
    │  │                   │ GND                 ├────→ GND común
    │  │                   └─────────────────────┘
    │  │
    │  └─────────→ Driver Motor
    │             ├─ STEP (GPIO 14)
    │             ├─ DIR (GPIO 27)
    │             ├─ VMOT (12V desde Buck/Batería)
    │             ├─ GND
    │             └─ A1, A2, B1, B2 → Motor NEMA
    │
    └─────────────→ Motor Paso a Paso NEMA 17


    ┌─────────────────┐
    │ Batería LiPo 3S │
    │     11.1V       │
    └────────┬────────┘
             │
    ┌────────▼────────┐
    │ Buck Converter  │
    │ OUT: 5V / 3A    │
    └────────┬────────┘
             │
             ├─→ ESP32 (5V)
             ├─→ LCD (5V)
             ├─→ Servo (5V)
             ├─→ Sensores IR (5V)
             └─→ LED (5V)

    Driver Motor recibe 12V directo de batería o buck separado
```

## Especificaciones Técnicas

### Alimentación

| Componente | Voltaje | Corriente | Potencia |
|------------|---------|-----------|----------|
| ESP32 | 5V → 3.3V | 500mA | 2.5W |
| Motor NEMA | 12V | 1.5A | 18W |
| Servo SG90 | 5V | 500mA | 2.5W |
| Servo MG996R | 6V | 2A | 12W |
| LCD I2C | 5V | 80mA | 0.4W |
| 4× Sensores IR | 5V | 80mA | 0.4W |
| LED WiFi | 5V | 20mA | 0.1W |
| **TOTAL (SG90)** | - | **~2.7A** | **~24W** |
| **TOTAL (MG996R)** | - | **~4.2A** | **~36W** |

### Consumo por Estado

| Estado del Sistema | Corriente Estimada |
|--------------------|--------------------|
| Reposo (WiFi activo) | ~600mA |
| Motor en movimiento | ~2.5A |
| Servo operando | +500mA (SG90) / +2A (MG996R) |
| **Pico máximo** | **~4.5A** |

## Alimentación

### Batería LiPo 3S

**Especificaciones Recomendadas:**

| Parámetro | Valor | Notas |
|-----------|-------|-------|
| Configuración | 3S (3 celdas en serie) | 3.7V × 3 = 11.1V nominal |
| Voltaje nominal | 11.1V | Rango: 9V (descargada) - 12.6V (cargada) |
| Capacidad | 2200mAh - 5000mAh | Mayor capacidad = mayor autonomía |
| Descarga | 25C - 50C | Suficiente para picos de corriente |
| Conector | XT60 o Dean's | Conector robusto |

**Autonomía Estimada:**

```
Batería 2200mAh:
- Reposo continuo: ~3.6 horas
- Uso mixto: ~1.5-2 horas

Batería 5000mAh:
- Reposo continuo: ~8 horas
- Uso mixto: ~4-5 horas
```

### Buck Converter (Step-Down)

**Configuración Recomendada:**

| Parámetro | Especificación |
|-----------|----------------|
| Entrada | 9V - 12.6V (3S LiPo) |
| Salida | 5V regulado |
| Corriente | 3A mínimo (5A recomendado) |
| Eficiencia | >90% |
| Protecciones | Sobrecorriente, cortocircuito |

**Modelos Sugeridos:**
- LM2596 (básico, 3A)
- XL4015 (5A, alta eficiencia)
- MP1584EN (compacto, 3A)

### Diagrama de Alimentación

```
┌──────────────────┐
│  Batería LiPo 3S │
│      11.1V       │
│    2200-5000mAh  │
└────────┬─────────┘
         │
         ├─────────────────────┐
         │                     │
         │              ┌──────▼──────┐
         │              │ Buck Conv.  │
         │              │ 11.1V → 5V  │
         │              │   3-5A      │
         │              └──────┬──────┘
         │                     │
         │                     ├─→ ESP32 (500mA)
         │                     ├─→ LCD (80mA)
         │                     ├─→ Servo (500mA-2A)
         │                     ├─→ 4× IR Sensors (80mA)
         │                     └─→ LED (20mA)
         │
         └─→ Driver Motor (VMOT)
             └─→ Motor NEMA (1.5A)

         Capacitor 1000µF entre batería y GND
         para estabilización de picos
```

### Capacitor de Estabilización

**1000µF / 25V**
- Ubicación: Entre batería (+) y GND
- Función: Absorber picos de corriente del motor
- Reduce resets por brownout
- Protege el ESP32 de caídas de voltaje

## Ensamblaje

### Lista de Verificación Pre-Ensamblaje

- [ ] Verificar voltaje de buck converter ANTES de conectar ESP32
- [ ] Probar sensores IR individualmente
- [ ] Configurar dirección I2C del LCD (scanner I2C)
- [ ] Verificar conexión correcta del motor (bobinas A y B)
- [ ] Probar servo con código simple antes de integrar
- [ ] Soldar capacitor 1000µF cerca de la batería

### Secuencia de Conexión Recomendada

1. **Alimentación primero:**
   - Conectar batería → Buck converter
   - Ajustar salida buck a 5V exactos
   - Soldar capacitor 1000µF

2. **ESP32 y periféricos de bajo consumo:**
   - LCD I2C
   - Sensores IR
   - LED WiFi
   - Teclado matricial

3. **Cargas de potencia:**
   - Driver motor (VMOT a batería/buck)
   - Motor paso a paso
   - Servo (5V del buck, con capacitor adicional opcional)

4. **Verificación por etapas:**
   - Probar ESP32 solo
   - Agregar LCD y sensores
   - Probar motor sin carga
   - Integrar servo
   - Prueba completa del sistema

### Consideraciones de Seguridad

⚠️ **ADVERTENCIAS:**

- Nunca conectar directamente batería LiPo a ESP32 (solo a través de buck)
- No invertir polaridad de batería (usar conector con llave)
- Monitorear temperatura del driver motor (agregar disipador si necesario)
- No cortocircuitar salidas del driver
- Usar fusible de 5A en línea de batería (recomendado)
- No descargar batería LiPo por debajo de 9V (3V por celda)

### Montaje Mecánico

1. **Motor paso a paso:**
   - Montar firmemente a estructura
   - Alinear eje con engranaje de transmisión
   - Verificar que no hay holgura

2. **Sensores IR:**
   - **IR HOME**: En posición superior de referencia
   - **IR MIN**: En límite inferior del recorrido
   - **IR BARRERA**: A altura de detección de vehículo en entrada
   - **IR PLATAFORMA**: Debajo de plataforma activa
   - Ajustar sensibilidad con potenciómetro hasta detección confiable

3. **Servo barrera:**
   - Montar en entrada/salida
   - Verificar rango de 0° a 90° sin obstrucciones
   - 90° = cerrado, 0° = abierto

4. **Cableado:**
   - Usar cable de calibre apropiado para motor (AWG 20-22)
   - Separar cables de potencia de señal cuando sea posible
   - Asegurar conexiones con conectores o soldadura + termoretráctil
   - Etiquetar cables para mantenimiento futuro

---

**Revisión**: v1.0
**Última actualización**: Enero 2026
