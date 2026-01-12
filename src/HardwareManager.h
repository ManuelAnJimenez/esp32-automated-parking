#ifndef HARDWARE_MANAGER_H
#define HARDWARE_MANAGER_H

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <ESP32Servo.h>
#include <AccelStepper.h>
#include "Config.h"

class HardwareManager {
private:
    LiquidCrystal_I2C lcd;
    Servo servo;
    Keypad keypad;
    AccelStepper stepper;
    int servoPos;

    // Helpers privados
    void configurarPerfilTrapezoidal();

public:
    HardwareManager();

    // Inicialización
    void init();
    void reinitAfterWiFi();

    // LCD
    void lcdClear();
    void lcdPrint(const String& text, int row = 0, int col = 0);
    void lcdPrintLine(const String& line1, const String& line2);

    // Servo
    void moverServo(int angulo);
    int getServoPos() const { return servoPos; }

    // Motor paso a paso (AccelStepper)
    void rotarPlataforma(int posiciones, bool mostrarMensaje = true);
    void rotarHastaHome();  // Rota hasta encontrar HOME con IR3 (GPIO25)
    void actualizarMotor();  // Debe llamarse en loop o task

    // ============ SENSORES INFRARROJOS ============
    // IR1 - GPIO26: Barrera (entrada/salida física)
    bool leerIRBarrera();
    bool detectarYEsperarIRBarrera();  // Detecta + espera 2s → controla servo

    // IR2 - GPIO32: Vehículo completo (detectar → dejar de detectar)
    bool leerIRVehiculoCompleto();
    bool detectarVehiculoPor3Segundos();     // Detecta vehículo por 3s antes de subir pluma
    bool esperarCicloIRVehiculoCompleto();   // Espera: detecta → deja de detectar

    // IR3 - GPIO25: HOME (calibración)
    bool leerIRHome();

    // IR4 - GPIO33: Posición mínima de plataforma
    bool leerIRPosicionMinima();

    // Keypad
    char leerTecla();
    String leerCodigoKeypad();

    // Acceso directo a objetos
    LiquidCrystal_I2C& getLCD() { return lcd; }
    AccelStepper& getStepper() { return stepper; }
};

#endif
