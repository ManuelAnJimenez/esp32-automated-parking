#include "HardwareManager.h"

// Configuración del teclado
char keys[KEYPAD_ROWS][KEYPAD_COLS] = {
  {'1','2','3'},
  {'4','5','6'},
  {'7','8','9'},
  {'*','0','#'}
};
byte rowPins[KEYPAD_ROWS] = {23, 19, 18, 5};
byte colPins[KEYPAD_COLS] = {17, 16, 4};

HardwareManager::HardwareManager()
    : lcd(0x27, 16, 2),
      keypad(makeKeymap(keys), rowPins, colPins, KEYPAD_ROWS, KEYPAD_COLS),
      stepper(AccelStepper::DRIVER, STEP, DIR),
      servoPos(0) {
}

void HardwareManager::configurarPerfilTrapezoidal() {
    // Conversión de RPM a Pasos/segundo (Velocidad Máxima)
    float maxSpeedSteps = (TARGET_RPM * STEPS_PER_REV) / 60.0;

    // Conversión de Rad/s² a Pasos/s² (Aceleración)
    float stepsPerRadian = STEPS_PER_REV / (2.0 * PI);
    float accelerationSteps = ACCEL_RAD_S2 * stepsPerRadian;

    // Configuración del perfil trapezoidal
    stepper.setMaxSpeed(maxSpeedSteps);
    stepper.setAcceleration(accelerationSteps);

    Serial.println("=== PERFIL TRAPEZOIDAL CONFIGURADO ===");
    Serial.printf("Velocidad máxima: %.2f pasos/s (%.2f RPM)\n", maxSpeedSteps, TARGET_RPM);
    Serial.printf("Aceleración: %.2f pasos/s² (%.2f rad/s²)\n", accelerationSteps, ACCEL_RAD_S2);
}

void HardwareManager::init() {
    // Inicializar LCD
    Wire.begin(22, 21);  // SDA=22, SCL=21
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.print("Iniciando...");
    lcd.setCursor(0, 1);
    lcd.print("Sistema Parking");

    // Configurar pines motor
    pinMode(STEP, OUTPUT);
    pinMode(DIR, OUTPUT);

    // Configurar pines sensores IR (INPUT_PULLUP para evitar lecturas flotantes)
    pinMode(IR_BARRERA_PIN, INPUT_PULLUP);           // IR1 - GPIO26
    pinMode(IR_VEHICULO_COMPLETO_PIN, INPUT_PULLUP); // IR2 - GPIO32
    pinMode(IR_HOME_PIN, INPUT_PULLUP);              // IR3 - GPIO25
    pinMode(IR_POSICION_MINIMA_PIN, INPUT_PULLUP);   // IR4 - GPIO33

    Serial.println("=== SENSORES IR CONFIGURADOS ===");
    Serial.printf("IR1 Barrera (GPIO26): %s\n", digitalRead(IR_BARRERA_PIN) == LOW ? "DETECTA" : "NO DETECTA");
    Serial.printf("IR2 Vehículo Completo (GPIO32): %s\n", digitalRead(IR_VEHICULO_COMPLETO_PIN) == LOW ? "DETECTA" : "NO DETECTA");
    Serial.printf("IR3 HOME (GPIO25): %s\n", digitalRead(IR_HOME_PIN) == LOW ? "DETECTA" : "NO DETECTA");
    Serial.printf("IR4 Posición Mínima (GPIO33): %s\n", digitalRead(IR_POSICION_MINIMA_PIN) == LOW ? "DETECTA" : "NO DETECTA");

    // Configurar pin ENABLE del A4988 si existe
    if(ENABLE_PIN >= 0) {
        pinMode(ENABLE_PIN, OUTPUT);
        digitalWrite(ENABLE_PIN, HIGH); // Deshabilitado por defecto
    }

    // Configurar pines del Keypad EXPLÍCITAMENTE (IMPORTANTE para FreeRTOS)
    Serial.println("Configurando Keypad...");
    for(int i = 0; i < KEYPAD_ROWS; i++) {
        pinMode(rowPins[i], INPUT_PULLUP);
        Serial.printf("Keypad Row %d (GPIO%d): Configurado como INPUT_PULLUP\n", i, rowPins[i]);
    }
    for(int i = 0; i < KEYPAD_COLS; i++) {
        pinMode(colPins[i], INPUT_PULLUP);
        Serial.printf("Keypad Col %d (GPIO%d): Configurado como INPUT_PULLUP\n", i, colPins[i]);
    }
    Serial.println("Keypad configurado correctamente");

    Serial.println("Hardware inicializado");

    // Configurar motor stepper con AccelStepper
    configurarPerfilTrapezoidal();

    // Asegurar que el servo esté en posición 0 al inicio
    lcd.clear();
    lcd.print("Inicializando");
    lcd.setCursor(0, 1);
    lcd.print("servo...");
    servo.attach(SERVO_PIN);
    servo.write(0);
    delay(1000);
    servo.detach();
    servoPos = 0;
    Serial.println("Servo inicializado en posicion 0");
}

void HardwareManager::reinitAfterWiFi() {
    // Re-inicializar I2C después de WiFi (crítico)
    Wire.begin(22, 21);
    delay(100);

    // Re-inicializar LCD
    lcd.init();
    lcd.backlight();
    delay(100);

    // Re-configurar pines del keypad después de WiFi (crítico)
    for(int i = 0; i < KEYPAD_ROWS; i++) {
        pinMode(rowPins[i], INPUT_PULLUP);
    }
    for(int i = 0; i < KEYPAD_COLS; i++) {
        pinMode(colPins[i], INPUT_PULLUP);
    }
    Serial.println("Keypad re-inicializado");
}

void HardwareManager::lcdClear() {
    lcd.clear();
}

void HardwareManager::lcdPrint(const String& text, int row, int col) {
    lcd.setCursor(col, row);
    lcd.print(text);
}

void HardwareManager::lcdPrintLine(const String& line1, const String& line2) {
    lcd.clear();
    lcd.print(line1);
    lcd.setCursor(0, 1);
    lcd.print(line2);
}

// ============ SENSORES INFRARROJOS ============

// IR1 - GPIO26: Barrera (entrada/salida física)
bool HardwareManager::leerIRBarrera() {
    // LOW = detecta (LED IR encendido), HIGH = no detecta
    return digitalRead(IR_BARRERA_PIN) == LOW;
}

bool HardwareManager::detectarYEsperarIRBarrera() {
    Serial.println("IR1 (Barrera): Esperando detección...");

    // Esperar a que detecte
    while(!leerIRBarrera()) {
        delay(50);
    }

    Serial.println("IR1 (Barrera): Vehículo detectado! Esperando 2 segundos...");

    unsigned long tiempoInicio = millis();
    // Esperar 2 segundos de detección continua
    while(millis() - tiempoInicio < IR_BARRERA_TIEMPO_DETECCION) {
        if(!leerIRBarrera()) {
            // Si deja de detectar, reiniciar contador
            Serial.println("IR1 (Barrera): Perdió detección, reiniciando...");
            return detectarYEsperarIRBarrera();  // Recursivo
        }
        delay(50);
    }

    Serial.println("IR1 (Barrera): 2 segundos completados!");
    return true;
}

// IR2 - GPIO32: Vehículo completo (detectar → dejar de detectar)
bool HardwareManager::leerIRVehiculoCompleto() {
    // LOW = detecta, HIGH = no detecta
    return digitalRead(IR_VEHICULO_COMPLETO_PIN) == LOW;
}

bool HardwareManager::detectarVehiculoPor3Segundos() {
    Serial.println("IR2 (Ingreso): Esperando vehículo por 3 segundos...");
    lcd.clear();
    lcd.print("Acerque vehiculo");
    lcd.setCursor(0, 1);
    lcd.print("* = Cancelar");

    unsigned long tiempoInicio = 0;
    bool deteccionIniciada = false;

    while(true) {
        // Verificar si se presiona * para cancelar
        char key = leerTecla();
        if(key == '*') {
            Serial.println("IR2: Ingreso cancelado por usuario");
            return false;
        }

        bool detectado = leerIRVehiculoCompleto();

        if(detectado) {
            if(!deteccionIniciada) {
                tiempoInicio = millis();
                deteccionIniciada = true;
                Serial.println("IR2: Vehículo detectado - Iniciando conteo de 3 segundos");

                lcd.clear();
                lcd.print("Detectando...");
            }

            // Verificar si han pasado 3 segundos continuos
            unsigned long tiempoTranscurrido = millis() - tiempoInicio;
            if(tiempoTranscurrido >= IR_VEHICULO_INGRESO_TIEMPO) {
                Serial.println("IR2: 3 segundos completados - Subiendo pluma");
                return true;
            }

            // Mostrar tiempo restante en LCD
            int segsRestantes = (IR_VEHICULO_INGRESO_TIEMPO - tiempoTranscurrido) / 1000;
            lcd.setCursor(0, 1);
            lcd.print("Espere ");
            lcd.print(segsRestantes + 1);
            lcd.print(" seg    ");

        } else {
            // Se perdió la detección
            if(deteccionIniciada) {
                Serial.println("IR2: Detección perdida - Reiniciando contador");
                deteccionIniciada = false;

                lcd.clear();
                lcd.print("Acerque vehiculo");
                lcd.setCursor(0, 1);
                lcd.print("* = Cancelar");
            }
        }

        delay(100);
    }
}

bool HardwareManager::esperarCicloIRVehiculoCompleto() {
    Serial.println("IR2 (Vehículo Completo): Esperando ciclo completo...");

    // Fase 1: Esperar a que DETECTE
    Serial.println("IR2: Esperando detección...");
    while(!leerIRVehiculoCompleto()) {
        delay(50);
    }
    Serial.println("IR2: Vehículo detectado!");

    // Fase 2: Esperar a que DEJE DE DETECTAR
    Serial.println("IR2: Esperando que vehículo pase completamente...");
    while(leerIRVehiculoCompleto()) {
        delay(50);
    }
    Serial.println("IR2: Vehículo pasó completamente! Ciclo completado.");

    return true;
}

// IR3 - GPIO25: HOME (calibración)
bool HardwareManager::leerIRHome() {
    // LOW = detecta HOME, HIGH = no detecta
    return digitalRead(IR_HOME_PIN) == LOW;
}

// IR4 - GPIO33: Posición mínima de plataforma
bool HardwareManager::leerIRPosicionMinima() {
    // LOW = en posición mínima, HIGH = no está en posición
    return digitalRead(IR_POSICION_MINIMA_PIN) == LOW;
}

// ============ SERVO ============

void HardwareManager::moverServo(int angulo) {
    servo.attach(SERVO_PIN);
    delay(100);

    int anguloReal;

    if (angulo == 90) {
        anguloReal = 90;     // cerrado (posición de reposo)
    } else {
        anguloReal = 0;      // abierto (giro antihorario 90°)
    }

    servo.write(anguloReal);

    servoPos = angulo; // lógica intacta
    delay(600);

    if (angulo == 0) {
        servo.detach();
    }

    Serial.print("Servo movido a: ");
    Serial.print(angulo);
    Serial.print(" -> real: ");
    Serial.println(anguloReal);
}


// ============ MOTOR STEPPER CON ACCELSTEPPER ============

void HardwareManager::actualizarMotor() {
    // Esta función DEBE llamarse continuamente en el loop o task
    stepper.run();
}

void HardwareManager::rotarPlataforma(int posiciones, bool mostrarMensaje) {
    if (mostrarMensaje) {
        lcd.clear();
        lcd.print("Rotando...");
    }

    Serial.print("Rotando ");
    Serial.print(posiciones);
    Serial.println(" posiciones (60° cada una)");

    // Habilitar motor si hay pin ENABLE
    if(ENABLE_PIN >= 0) {
        digitalWrite(ENABLE_PIN, LOW);
    }

    // Calcular pasos totales
    long pasosTotales = STEPS_PER_PARKING * posiciones;
    Serial.print("Pasos totales: ");
    Serial.println(pasosTotales);

    // Configurar destino relativo
    stepper.move(pasosTotales);

    // Esperar a que complete el movimiento
    while(stepper.distanceToGo() != 0) {
        stepper.run();
        yield();  // Permitir que otras tareas se ejecuten
    }

    Serial.println("Rotación completada!");

    // Deshabilitar motor si hay pin ENABLE
    if(ENABLE_PIN >= 0) {
        digitalWrite(ENABLE_PIN, HIGH);
    }
}

void HardwareManager::rotarHastaHome() {
    lcd.clear();
    lcd.print("Buscando HOME");
    lcd.setCursor(0, 1);
    lcd.print("con sensor IR");

    Serial.println("\n=== INICIANDO HOMING CON SENSOR IR (GPIO25) ===");

    // Habilitar motor
    if(ENABLE_PIN >= 0) {
        digitalWrite(ENABLE_PIN, LOW);
    }

    // CONFIGURAR VELOCIDAD REDUCIDA PARA HOMING (5 RPM)
    float maxSpeedSteps = (HOMING_RPM * STEPS_PER_REV) / 60.0;
    float stepsPerRadian = STEPS_PER_REV / (2.0 * PI);
    float accelerationSteps = ACCEL_RAD_S2 * stepsPerRadian;

    stepper.setMaxSpeed(maxSpeedSteps);
    stepper.setAcceleration(accelerationSteps);

    Serial.printf("Velocidad HOMING: %.2f RPM (%.2f pasos/s)\n", HOMING_RPM, maxSpeedSteps);

    // MOVIMIENTO CONTINUO (igual que código de referencia)
    stepper.moveTo(-2000000000);

    unsigned long tiempoInicio = millis();
    unsigned long ultimaLectura = 0;
    bool homeEncontrado = false;

    // Rotar continuamente mientras leemos sensor IR3 (GPIO25)
    while(!homeEncontrado) {
        // Reiniciar movimiento si llega al destino (poco probable)
        if(stepper.distanceToGo() == 0) {
            stepper.setCurrentPosition(0);
            stepper.moveTo(-2000000000);
        }

        // LLAMAR stepper.run() CADA ITERACIÓN (máxima fluidez)
        stepper.run();

        // Leer sensor IR cada 50ms
        if(millis() - ultimaLectura >= 50) {
            ultimaLectura = millis();

            if(leerIRHome()) {
                homeEncontrado = true;
                stepper.stop();  // Detener suavemente con desaceleración
                Serial.println("¡HOME ENCONTRADO! (IR3 detectó)");
                break;
            }
        }

        // Verificar timeout
        if(millis() - tiempoInicio > HOMING_TIMEOUT) {
            Serial.println("TIMEOUT: No se encontró posición HOME");
            stepper.stop();
            break;
        }
    }

    // Esperar a que se detenga completamente
    while(stepper.isRunning()) {
        stepper.run();
        yield();  // Evitar watchdog timer
    }

    // Deshabilitar motor
    if(ENABLE_PIN >= 0) {
        digitalWrite(ENABLE_PIN, HIGH);
    }

    if(homeEncontrado) {
        lcd.clear();
        lcd.print("HOME encontrado!");
        lcd.setCursor(0, 1);
        lcd.print("Pos: 1 (HOME)");
        delay(2000);
        Serial.println("Homing completado exitosamente");

        // Resetear posición actual a 0
        stepper.setCurrentPosition(0);
    } else {
        lcd.clear();
        lcd.print("ERROR: HOME");
        lcd.setCursor(0, 1);
        lcd.print("no encontrado");
        delay(3000);
        Serial.println("ERROR: No se pudo completar homing");
    }
}


// ============ KEYPAD ============

char HardwareManager::leerTecla() {
    return keypad.getKey();
}

String HardwareManager::leerCodigoKeypad() {
    String codigo = "";
    lcd.clear();
    lcd.print("Ingrese codigo:");
    lcd.setCursor(0, 1);

    while(codigo.length() < 4) {
        char key = keypad.getKey();
        if(key) {
            if(key >= '0' && key <= '9') {
                codigo += key;
                lcd.print("*");
            } else if(key == '#') {
                return "";
            }
        }
    }

    delay(500);
    return codigo;
}
