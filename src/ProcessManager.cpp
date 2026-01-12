#include "ProcessManager.h"

ProcessManager::ProcessManager(HardwareManager* hw, ParkingManager* pm)
    : hardware(hw), parking(pm) {
}

void ProcessManager::mostrarMenuPrincipal() {
    hardware->lcdPrintLine("1:Ingr 2:Retir", "3:Reset 4:Admin");
}

void ProcessManager::procesoIngreso() {
    if(parking->contarEspaciosLibres() == 0) {
        hardware->lcdPrintLine("Todos los", "espacios llenos");
        delay(3000);
        return;
    }

    // ============ PASO INICIAL: VERIFICAR Y MOVER A POSICIÓN LIBRE ============
    Serial.println("=== INGRESO: Verificando posición inicial ===");

    int posicionActual = parking->getPosicionActual();
    int indicePosicionActual = posicionActual - 1;

    // Verificar si la posición actual está ocupada
    if(parking->isParkingOcupado(indicePosicionActual)) {
        hardware->lcdPrintLine("Pos ocupada", "Moviendo...");
        Serial.printf("Posición actual %d ocupada - buscando posición libre\n", posicionActual);

        // Buscar siguiente posición libre
        int siguienteLibre = parking->buscarSiguientePosicionLibre();

        if(siguienteLibre == -1) {
            // No debería pasar porque ya verificamos que hay espacios libres
            hardware->lcdPrintLine("Error: sistema", "lleno");
            delay(2000);
            return;
        }

        // Mover a la siguiente posición libre
        Serial.printf("Moviendo a posición libre: %d\n", siguienteLibre);
        parking->moverAPosicionPorContador(siguienteLibre);

        hardware->lcdPrintLine("En pos libre", "P" + String(siguienteLibre));
        Serial.printf("Ahora en posición libre: %d\n", siguienteLibre);
        delay(2500);
    } else {
        hardware->lcdPrintLine("En pos libre", "Listo!");
        Serial.printf("Posición actual %d está libre - no es necesario moverse\n", posicionActual);
        delay(2000);
    }

    // ============ PASO 1: DETECTAR VEHÍCULO ============
    Serial.println("=== INGRESO: Esperando vehículo ===");
    hardware->moverServo(90);  // Barrera cerrada (posición de reposo)

    if(!hardware->detectarVehiculoPor3Segundos()) {
        // Usuario canceló con *
        hardware->lcdPrintLine("Cancelado", "");
        delay(1000);
        mostrarMenuPrincipal();  // Mostrar menú después de cancelar
        return;
    }

    // PASO 2: Subir pluma (barrera) - SE MANTIENE ARRIBA
    hardware->lcdPrintLine("Abriendo pluma", "");
    hardware->moverServo(0);  // Barrera abierta (gira a 0° para abrir)
    Serial.println("Pluma subida - Vehículo puede ingresar");
    delay(1000);

    // PASO 3: Esperar que IR1 (GPIO26 - BARRERA) DETECTE → DEJE DE DETECTAR
    hardware->lcdPrintLine("Ingrese vehiculo", "Pluma abierta");
    Serial.println("Esperando ciclo completo IR1: detecta → deja de detectar...");

    // Esperar a que DETECTE primero
    Serial.println("Esperando que IR1 (Barrera) detecte vehículo...");
    while(!hardware->leerIRBarrera()) {
        delay(50);
    }
    Serial.println("IR1: Vehículo detectado en barrera!");

    // Esperar a que DEJE DE DETECTAR
    Serial.println("Esperando que vehículo pase completamente la barrera...");
    while(hardware->leerIRBarrera()) {
        delay(50);
    }
    Serial.println("IR1: Vehículo pasó completamente la barrera");

    // PASO 4: Esperar 2 segundos adicionales antes de bajar pluma
    hardware->lcdPrintLine("Vehiculo paso", "Cerrando en 2s");
    Serial.println("Esperando 2 segundos antes de cerrar pluma...");
    delay(2000);

    // PASO 5: Bajar pluma
    hardware->lcdPrintLine("Cerrando pluma", "");
    hardware->moverServo(90);  // Barrera cerrada (regresa a posición de reposo)
    Serial.println("Pluma cerrada");
    delay(1000);

    // PASO 6: Generar código y asignar espacio
    int espacioLibre = parking->buscarPrimerEspacioLibre();
    String codigo = parking->generarCodigoAleatorio();
    parking->setParkingOcupado(espacioLibre, true);
    parking->setCodigoParking(espacioLibre, codigo);
    parking->guardarEstado();

    hardware->lcdClear();
    hardware->lcdPrint("Parking " + String(espacioLibre + 1));
    hardware->lcdPrint("Codigo: " + codigo, 1);
    Serial.printf("Asignado Parking %d - Código: %s\n", espacioLibre + 1, codigo.c_str());
    delay(5000);

    Serial.println("=== INGRESO COMPLETADO ===");
    mostrarMenuPrincipal();  // Mostrar menú principal después de completar
}

void ProcessManager::procesoRetiro(String codigoDesdeWeb) {
    Serial.println("=== INICIANDO PROCESO RETIRO ===");

    if(parking->contarEspaciosOcupados() == 0) {
        hardware->lcdPrintLine("Todos los", "parkings libres");
        delay(3000);
        Serial.println("RETIRO: No hay parkings ocupados");
        mostrarMenuPrincipal();  // Mostrar menú después de error
        return;
    }

    String codigo = codigoDesdeWeb;  // Usar código de la web si se proporcionó
    bool esDesdeWeb = (codigo != "");

    Serial.printf("RETIRO: Iniciado desde %s\n", esDesdeWeb ? "WEB" : "KEYPAD");

    // Solo pedir confirmación y código si NO viene desde la web
    if(codigo == "") {
        hardware->lcdPrintLine("Retirar vehiculo", "1=Si  *=Volver");

        while(true) {
            char key = hardware->leerTecla();
            if(key == '1') {
                break;
            } else if(key == '*') {
                hardware->lcdPrintLine("Cancelado", "");
                delay(1000);
                mostrarMenuPrincipal();  // Mostrar menú después de cancelar
                return;
            }
        }

        codigo = hardware->leerCodigoKeypad();

        if(codigo == "") {
            hardware->lcdPrintLine("Cancelado", "");
            delay(1000);
            mostrarMenuPrincipal();  // Mostrar menú después de cancelar
            return;
        }
    } else {
        Serial.printf("Retiro desde WEB con código: %s\n", codigo.c_str());
    }

    int indiceParking = parking->buscarParkingPorCodigo(codigo);

    if(indiceParking == -1) {
        hardware->lcdPrintLine("Codigo invalido", "");
        delay(2000);
        Serial.println("RETIRO: Código inválido");
        mostrarMenuPrincipal();  // Mostrar menú después de error
        return;
    }

    Serial.printf("RETIRO: Código válido - Parking %d\n", indiceParking + 1);

    // PASO 1: Mover plataforma a posición del vehículo usando IR4 (GPIO33)
    int posicionDestino = indiceParking + 1;

    Serial.printf("RETIRO: Posición actual=%d, Destino=%d\n", parking->getPosicionActual(), posicionDestino);

    if(posicionDestino != parking->getPosicionActual()) {
        hardware->lcdPrintLine("Transportando", "su vehiculo...");
        Serial.printf("RETIRO: Moviendo plataforma a posición %d\n", posicionDestino);
        parking->moverAPosicionPorContador(posicionDestino);  // Usa contador IR4
        Serial.println("RETIRO: Plataforma en posición");
    } else {
        Serial.println("RETIRO: Ya estamos en la posición correcta");
    }

    hardware->lcdPrintLine("Vehiculo listo", "para retiro");
    Serial.println("RETIRO: Vehículo listo - esperando usuario...");
    delay(2000);

    // PASO 2: Esperar IR1 (GPIO26 - BARRERA) detectar → LEVANTAR PLUMA
    Serial.println("=== RETIRO PASO 2: Esperando IR1 (barrera) para levantar pluma ===");
    hardware->detectarYEsperarIRBarrera();  // IR1: Detecta + 2s
    Serial.println("RETIRO: IR1 detectó vehículo en barrera");

    hardware->lcdPrintLine("Abriendo pluma", "");
    hardware->moverServo(0);  // Barrera abierta (gira a 0° para abrir)
    Serial.println("RETIRO: Pluma levantada - Vehículo puede salir");
    delay(1000);

    // PASO 3: Esperar ciclo completo IR2 (GPIO32): DETECTA → DEJA DE DETECTAR
    Serial.println("=== RETIRO PASO 3: Esperando que vehículo salga (IR2) ===");
    hardware->lcdPrintLine("Retire vehiculo", "Pluma abierta");

    // Esperar a que IR2 DETECTE
    Serial.println("RETIRO: Esperando que IR2 detecte vehículo saliendo...");
    while(!hardware->leerIRVehiculoCompleto()) {
        delay(50);
    }
    Serial.println("RETIRO: IR2 detectó vehículo saliendo!");

    // Esperar a que IR2 DEJE DE DETECTAR
    Serial.println("RETIRO: Esperando que IR2 deje de detectar (vehículo pasó)...");
    while(hardware->leerIRVehiculoCompleto()) {
        delay(50);
    }
    Serial.println("RETIRO: IR2 dejó de detectar - Vehículo pasó completamente");

    // PASO 4: Esperar 2 segundos adicionales
    hardware->lcdPrintLine("Vehiculo salio", "Cerrando en 2s");
    Serial.println("RETIRO PASO 4: Esperando 2 segundos antes de cerrar pluma...");
    delay(2000);

    // PASO 5: Bajar pluma y liberar espacio
    hardware->lcdPrintLine("Cerrando pluma", "");
    hardware->moverServo(90);  // Barrera cerrada (regresa a posición de reposo)
    Serial.println("RETIRO PASO 5: Pluma bajada");
    delay(1000);

    parking->setParkingOcupado(indiceParking, false);
    parking->setCodigoParking(indiceParking, "");
    parking->guardarEstado();

    hardware->lcdClear();
    hardware->lcdPrint("Parking " + String(posicionDestino));
    hardware->lcdPrint("disponible", 1);
    delay(4000);

    Serial.println("=== RETIRO COMPLETADO ===");
    mostrarMenuPrincipal();  // Mostrar menú principal después de completar
}

void ProcessManager::procesoReinicioEmergencia() {
    hardware->lcdPrintLine("REINICIO EMERG.", "1=Si  *=Volver");

    while(true) {
        char key = hardware->leerTecla();
        if(key == '1') {
            break;
        } else if(key == '*') {
            hardware->lcdPrintLine("Cancelado", "");
            delay(1000);
            mostrarMenuPrincipal();  // Mostrar menú después de cancelar
            return;
        }
    }

    String codigo = hardware->leerCodigoKeypad();

    if(codigo == "") {
        hardware->lcdPrintLine("Cancelado", "");
        delay(1000);
        mostrarMenuPrincipal();  // Mostrar menú después de cancelar
        return;
    }

    if(codigo == CODIGO_EMERGENCIA) {
        hardware->lcdPrintLine("ADVERTENCIA!", "Perdera datos");
        delay(2500);

        hardware->lcdPrintLine("Confirmar?", "1=Si  2=No");

        while(true) {
            char key = hardware->leerTecla();
            if(key == '1') {
                Serial.println("Reinicio de emergencia confirmado");

                parking->limpiarEstado();

                hardware->lcdPrintLine("Memoria limpiada", "");
                delay(2000);

                hardware->lcdPrintLine("Retornando a", "posicion HOME...");
                delay(1500);

                hardware->rotarHastaHome();

                hardware->lcdPrintLine("En posicion 1", "(HOME)");
                delay(2500);

                hardware->lcdPrintLine("Sistema", "reiniciado!");
                delay(3000);

                hardware->lcdPrintLine("Todos parkings", "libres");
                delay(3500);
                mostrarMenuPrincipal();  // Mostrar menú después de completar reset
                break;
            } else if(key == '2') {
                hardware->lcdPrintLine("Cancelado", "");
                delay(1000);
                mostrarMenuPrincipal();  // Mostrar menú después de cancelar
                break;
            }
        }
    } else {
        hardware->lcdPrintLine("Codigo", "incorrecto");
        delay(2000);
        mostrarMenuPrincipal();  // Mostrar menú después de código incorrecto
    }
}

void ProcessManager::procesoMenuAdministrador() {
    hardware->lcdPrintLine("Menu Admin", "1=Si  *=Volver");

    while(true) {
        char key = hardware->leerTecla();
        if(key == '1') {
            break;
        } else if(key == '*') {
            hardware->lcdPrintLine("Cancelado", "");
            delay(1000);
            mostrarMenuPrincipal();  // Mostrar menú después de cancelar
            return;
        }
    }

    String codigo = hardware->leerCodigoKeypad();

    if(codigo == "") {
        hardware->lcdPrintLine("Cancelado", "");
        delay(1000);
        mostrarMenuPrincipal();  // Mostrar menú después de cancelar
        return;
    }

    if(codigo != CODIGO_ADMIN) {
        hardware->lcdPrintLine("Codigo", "incorrecto");
        delay(2000);
        mostrarMenuPrincipal();  // Mostrar menú después de código incorrecto
        return;
    }

    while(true) {
        hardware->lcdPrintLine("Admin: 1-6=Ver", "codigo  *=Salir");

        char key = hardware->leerTecla();
        if(key) {
            if(key >= '1' && key <= '6') {
                int posicion = key - '0';
                int indice = posicion - 1;

                hardware->lcdClear();
                hardware->lcdPrint("Parking " + String(posicion) + ":");

                if(parking->isParkingOcupado(indice)) {
                    hardware->lcdPrint("Cod: " + parking->getCodigoParking(indice), 1);
                    Serial.print("Admin consultó parking ");
                    Serial.print(posicion);
                    Serial.print(" - Código: ");
                    Serial.println(parking->getCodigoParking(indice));
                } else {
                    hardware->lcdPrint("LIBRE", 1);
                    Serial.print("Admin consultó parking ");
                    Serial.print(posicion);
                    Serial.println(" - LIBRE");
                }

                delay(4000);

            } else if(key == '*') {
                hardware->lcdPrintLine("Saliendo...", "");
                delay(1000);
                Serial.println("Saliendo de menu administrador");
                mostrarMenuPrincipal();  // Mostrar menú después de salir
                return;
            }
        }
        delay(100);
    }
}
