#ifndef CONFIG_H
#define CONFIG_H

// ============ PINES ============
#define STEP 14
#define DIR 27
#define SERVO_PIN 13
#define ENABLE_PIN -1  // Pin ENABLE del A4988 (usa -1 si no lo tienes conectado)

// ============ PINES SENSORES IR ============
#define IR_BARRERA_PIN 26        // IR1: Sensor de entrada/salida física (controla barrera)
#define IR_VEHICULO_COMPLETO_PIN 32  // IR2: Confirma que vehículo pasó completamente
#define IR_HOME_PIN 25           // IR3: Sensor para calibración HOME
#define IR_POSICION_MINIMA_PIN 33 // IR4: Detecta posición mínima de plataforma

// ============ CONSTANTES ============
#define NUM_PARKINGS 6

// ============ CONFIGURACIÓN MOTOR STEPPER (AccelStepper) ============
#define STEPS_PER_REV 4000.0        // 4000 pasos por vuelta completa (360°)
#define TARGET_RPM 5.0              // Velocidad objetivo: 5 RPM
#define ACCEL_RAD_S2 1.5            // Aceleración: 1.5 rad/s²
#define STEPS_PER_PARKING 667       // Pasos por parking (60° = 4000/6 ≈ 667)

// ============ HOMING CON SENSOR IR ============
#define HOMING_TIMEOUT 60000        // Timeout para homing (60 segundos)
#define HOMING_RPM 5.0              // Velocidad durante homing: 5 RPM

// ============ TIEMPOS DE DETECCIÓN IR ============
#define IR_BARRERA_TIEMPO_DETECCION 2000      // 2 segundos antes de mover servo (IR1 - GPIO26)
#define IR_VEHICULO_INGRESO_TIEMPO 3000       // 3 segundos de detección para ingreso (IR2 - GPIO32)
#define IR_DEBOUNCE_TIME 50                   // Tiempo de debounce para sensores IR (ms)

// ============ CONFIGURACIÓN WIFI ============
extern const char* WIFI_SSID;
extern const char* WIFI_PASSWORD;

// ============ CÓDIGOS DE ACCESO ============
extern const char* CODIGO_ADMIN;
extern const char* CODIGO_EMERGENCIA;

// ============ CONFIGURACIÓN KEYPAD ============
#define KEYPAD_ROWS 4
#define KEYPAD_COLS 3

// ============ TIMEOUT INTERFAZ ============
#define TIMEOUT_INTERFAZ 60000 // 60 segundos de timeout

#endif
