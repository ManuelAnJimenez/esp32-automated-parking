#include "ParkingManager.h"

ParkingManager::ParkingManager(HardwareManager* hw, StorageManager* st)
    : hardware(hw), storage(st), posicionActual(1) {
    for(int i = 0; i < NUM_PARKINGS; i++) {
        parkingOcupado[i] = false;
        codigosParking[i] = "";
    }
}

void ParkingManager::init() {
    storage->cargarEstado(posicionActual, parkingOcupado, codigosParking);
}

void ParkingManager::calibrarPosicionInicial() {
    hardware->lcdPrintLine("Calibrando...", "Sistema inicio");
    vTaskDelay(pdMS_TO_TICKS(1500));

    // Usar el nuevo método de homing con sensor ultrasónico
    hardware->rotarHastaHome();
    posicionActual = 1;

    hardware->lcdPrintLine("Evaluando pos 1", "en memoria...");
    vTaskDelay(pdMS_TO_TICKS(1000));

    int indiceMemoria = posicionActual - 1;

    Serial.print("Verificando memoria: posicion ");
    Serial.print(posicionActual);
    Serial.print(" (indice ");
    Serial.print(indiceMemoria);
    Serial.print(") - Estado: ");
    Serial.println(parkingOcupado[indiceMemoria] ? "OCUPADO" : "LIBRE");

    if(parkingOcupado[indiceMemoria]) {
        hardware->lcdPrintLine("Pos 1 ocupada", "Buscando libre..");
        vTaskDelay(pdMS_TO_TICKS(1500));
        moverAPosicionLibre();
    } else {
        hardware->lcdPrintLine("Pos 1 libre", "Listo!");
        vTaskDelay(pdMS_TO_TICKS(1500));
        Serial.println("Posicion 1 esta libre - Sistema listo");
    }
}

void ParkingManager::rotarPlataforma(int posiciones, bool mostrarMensaje) {
    hardware->rotarPlataforma(posiciones, mostrarMensaje);
    posicionActual = ((posicionActual - 1 + posiciones) % NUM_PARKINGS) + 1;
    Serial.print("Nueva posicion: ");
    Serial.println(posicionActual);
    guardarEstado();
}

void ParkingManager::guardarEstado() {
    storage->guardarEstado(posicionActual, parkingOcupado, codigosParking);
}

void ParkingManager::limpiarEstado() {
    storage->limpiar();

    posicionActual = 1;
    for(int i = 0; i < NUM_PARKINGS; i++) {
        parkingOcupado[i] = false;
        codigosParking[i] = "";
    }

    hardware->lcdPrintLine("Sistema", "Reseteado");
    delay(2000);
}

int ParkingManager::contarEspaciosLibres() {
    int libres = 0;
    for(int i = 0; i < NUM_PARKINGS; i++) {
        if(!parkingOcupado[i]) libres++;
    }
    return libres;
}

int ParkingManager::contarEspaciosOcupados() {
    return NUM_PARKINGS - contarEspaciosLibres();
}

int ParkingManager::buscarPrimerEspacioLibre() {
    for(int i = 0; i < NUM_PARKINGS; i++) {
        if(!parkingOcupado[i]) return i;
    }
    return -1;
}

int ParkingManager::buscarSiguientePosicionLibre() {
    for(int i = 1; i <= NUM_PARKINGS; i++) {
        int posicionARevisar = ((posicionActual - 1) + i) % NUM_PARKINGS;
        if(!parkingOcupado[posicionARevisar]) {
            return posicionARevisar + 1;
        }
    }
    return -1;
}

int ParkingManager::buscarParkingPorCodigo(const String& codigo) {
    for(int i = 0; i < NUM_PARKINGS; i++) {
        if(parkingOcupado[i] && codigosParking[i] == codigo) {
            return i;
        }
    }
    return -1;
}

void ParkingManager::moverAPosicionLibre() {
    int siguienteLibre = buscarSiguientePosicionLibre();

    if(siguienteLibre == -1) {
        hardware->lcdClear();
        hardware->lcdPrint("Sistema lleno");
        hardware->lcdPrint("Permanece en " + String(posicionActual), 1);
        delay(2000);
        Serial.println("Sistema lleno, no hay posiciones libres");
        return;
    }

    if(siguienteLibre != posicionActual) {
        Serial.printf("Moviendo de posición %d a posición libre %d\n", posicionActual, siguienteLibre);

        // Usar contador IR4 (SIEMPRE sentido antihorario)
        moverAPosicionPorContador(siguienteLibre);

        hardware->lcdClear();
        hardware->lcdPrint("En posicion " + String(posicionActual));
        hardware->lcdPrint("(Libre)", 1);
        delay(1500);
    } else {
        Serial.println("Ya estamos en una posicion libre");
    }
}

void ParkingManager::moverAPosicionPorContador(int plataformaDestino) {
    Serial.printf("=== MOVIENDO A POSICION %d USANDO CONTADOR IR4 ===\n", plataformaDestino);

    // Si ya estamos en la posición destino, no hacer nada
    if(posicionActual == plataformaDestino) {
        Serial.printf("Ya estamos en posición %d\n", plataformaDestino);
        return;
    }

    Serial.printf("Posición actual: %d, Destino: %d\n", posicionActual, plataformaDestino);

    hardware->lcdClear();
    hardware->lcdPrint("Moviendo a P" + String(plataformaDestino), 0, 0);

    // Configurar velocidad normal (10 RPM)
    float maxSpeedSteps = (TARGET_RPM / 60.0) * STEPS_PER_REV;
    float stepsPerRadian = STEPS_PER_REV / (2.0 * PI);
    float accelerationSteps = ACCEL_RAD_S2 * stepsPerRadian;

    hardware->getStepper().setMaxSpeed(maxSpeedSteps);
    hardware->getStepper().setAcceleration(accelerationSteps);

    Serial.printf("Velocidad: %.2f RPM (%.2f pasos/s)\n", TARGET_RPM, maxSpeedSteps);

    // Iniciar movimiento continuo (como en rotarHastaHome)
    hardware->getStepper().moveTo(-2000000000);

    bool estadoAnteriorIR4 = false;
    bool haSalidoDePosicionInicial = false;  // Flag para saber si ya salió de la posición inicial
    unsigned long tiempoInicio = millis();
    unsigned long ultimaLectura = 0;

    Serial.printf("Iniciando rotación: %d → %d\n", posicionActual, plataformaDestino);

    // Leer estado inicial de IR4
    bool estadoInicialIR4 = hardware->leerIRPosicionMinima();
    if(estadoInicialIR4) {
        Serial.println("IR4 detectando en posición inicial - esperando salir...");
        haSalidoDePosicionInicial = false;  // Necesita salir primero
    } else {
        haSalidoDePosicionInicial = true;  // Ya está fuera, puede contar
    }

    // Rotar hasta llegar a la posición destino
    while(posicionActual != plataformaDestino) {
        // Reiniciar movimiento si llega al destino (poco probable)
        if(hardware->getStepper().distanceToGo() == 0) {
            hardware->getStepper().setCurrentPosition(0);
            hardware->getStepper().moveTo(-2000000000);
        }

        // Llamar stepper.run() continuamente para fluidez
        hardware->getStepper().run();

        // Pequeño delay para reducir consumo y evitar reinicios
        delayMicroseconds(500);  // Micro-delay para reducir carga de CPU
        yield();

        // Leer sensor IR4 cada 150ms para detectar flancos (aumentado para reducir consumo)
        if(millis() - ultimaLectura >= 150) {
            ultimaLectura = millis();

            bool estadoActualIR4 = hardware->leerIRPosicionMinima();
            bool estadoIR3 = hardware->leerIRHome();

            // Primero verificar si ha salido de la posición inicial
            if(!haSalidoDePosicionInicial) {
                if(!estadoActualIR4) {
                    // Ya salió de la posición inicial
                    haSalidoDePosicionInicial = true;
                    Serial.println("Salió de posición inicial - ahora puede contar detecciones");
                }
                estadoAnteriorIR4 = estadoActualIR4;
                continue;  // No contar esta detección, seguir girando
            }

            // CRÍTICO: Si IR3 (HOME) e IR4 detectan simultáneamente = Posición HOME (1)
            if(estadoIR3 && estadoActualIR4 && !estadoAnteriorIR4) {
                // Estamos en HOME (posición 1)
                posicionActual = 1;
                Serial.printf("¡HOME DETECTADO! IR3+IR4 → Posición actual = %d\n", posicionActual);

                // Actualizar LCD
                hardware->lcdPrint("HOME (P1)", 1, 0);

                // Si el destino es HOME (1), ya llegamos
                if(plataformaDestino == 1) {
                    hardware->getStepper().stop();
                    Serial.println("¡Destino alcanzado! Deteniendo motor...");
                    break;
                }
            }
            // Detectar flanco de subida NORMAL de IR4 (sin IR3)
            else if(estadoActualIR4 && !estadoAnteriorIR4 && !estadoIR3) {
                // Avanzar a siguiente posición (circular 1→2→3→4→5→6→1)
                posicionActual++;
                if(posicionActual > NUM_PARKINGS) {
                    posicionActual = 1;  // Volver a 1 después de 6
                }

                Serial.printf("IR4 detectó! → Posición actual = %d (destino: %d)\n",
                              posicionActual, plataformaDestino);

                // Actualizar LCD
                hardware->lcdPrint("Pos: " + String(posicionActual), 1, 0);

                // Si ya llegamos a la posición destino, detener
                if(posicionActual == plataformaDestino) {
                    hardware->getStepper().stop();
                    Serial.println("¡Destino alcanzado! Deteniendo motor...");
                    break;
                }
            }

            estadoAnteriorIR4 = estadoActualIR4;
        }

        // Timeout de seguridad (60 segundos)
        if(millis() - tiempoInicio > 60000) {
            Serial.println("TIMEOUT: Movimiento por contador excedió 60 segundos");
            hardware->getStepper().stop();
            hardware->lcdClear();
            hardware->lcdPrint("ERROR: TIMEOUT", 0, 0);
            delay(2000);
            break;
        }
    }

    // Esperar a que se detenga completamente
    while(hardware->getStepper().isRunning()) {
        hardware->getStepper().run();
        yield();  // Evitar watchdog timer
    }

    Serial.printf("=== MOVIMIENTO COMPLETADO - Posición actual: %d ===\n", posicionActual);

    hardware->lcdClear();
    hardware->lcdPrint("En posicion " + String(posicionActual), 0, 0);
    delay(1000);

    // Guardar estado
    guardarEstado();
}

String ParkingManager::generarCodigoAleatorio() {
    String codigo = "";

    do {
        codigo = "";
        for(int i = 0; i < 4; i++) {
            codigo += String(random(0, 10));
        }

        if(codigo == CODIGO_EMERGENCIA) {
            continue;
        }

        bool existe = false;
        for(int i = 0; i < NUM_PARKINGS; i++) {
            if(parkingOcupado[i] && codigosParking[i] == codigo) {
                existe = true;
                break;
            }
        }

        if(!existe) {
            break;
        }
    } while(true);

    return codigo;
}
