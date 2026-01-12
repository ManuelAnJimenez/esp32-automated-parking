#ifndef PROCESS_MANAGER_H
#define PROCESS_MANAGER_H

#include <Arduino.h>
#include "HardwareManager.h"
#include "ParkingManager.h"
#include "Config.h"

class ProcessManager {
private:
    HardwareManager* hardware;
    ParkingManager* parking;

public:
    ProcessManager(HardwareManager* hw, ParkingManager* pm);

    void mostrarMenuPrincipal();
    void procesoIngreso();
    void procesoRetiro(String codigoDesdeWeb = "");  // Parámetro opcional para web
    void procesoReinicioEmergencia();
    void procesoMenuAdministrador();
};

#endif
