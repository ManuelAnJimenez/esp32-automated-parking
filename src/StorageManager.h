#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>
#include "Config.h"

class StorageManager {
private:
    Preferences preferences;
    bool nvsDisponible;

public:
    StorageManager();

    void init();
    bool isNVSDisponible() const { return nvsDisponible; }

    void guardarEstado(int posicionActual, bool parkingOcupado[], String codigosParking[]);
    void cargarEstado(int& posicionActual, bool parkingOcupado[], String codigosParking[]);
    void limpiar();
};

#endif
