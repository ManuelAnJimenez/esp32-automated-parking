#include "StorageManager.h"

StorageManager::StorageManager() : nvsDisponible(false) {
}

void StorageManager::init() {
    // Este método se llama desde cargarEstado
}

void StorageManager::guardarEstado(int posicionActual, bool parkingOcupado[], String codigosParking[]) {
    if(!nvsDisponible) {
        Serial.println("NVS no disponible, saltando guardado");
        return;
    }

    if(!preferences.begin("parking", false)) {
        Serial.println("Error al abrir Preferences para guardar");
        return;
    }

    preferences.putInt("posicion", posicionActual);

    for(int i = 0; i < NUM_PARKINGS; i++) {
        String keyOcupado = "ocu" + String(i);
        String keyCodigo = "cod" + String(i);
        preferences.putBool(keyOcupado.c_str(), parkingOcupado[i]);
        if(parkingOcupado[i]) {
            preferences.putString(keyCodigo.c_str(), codigosParking[i]);
        }
    }
    preferences.end();
    Serial.println("Estado guardado en EEPROM");
}

void StorageManager::cargarEstado(int& posicionActual, bool parkingOcupado[], String codigosParking[]) {
    if(!preferences.begin("parking", true)) {
        Serial.println("Primera vez - Inicializando NVS...");

        posicionActual = 1;
        for(int i = 0; i < NUM_PARKINGS; i++) {
            parkingOcupado[i] = false;
            codigosParking[i] = "";
        }

        if(preferences.begin("parking", false)) {
            nvsDisponible = true;
            preferences.putInt("posicion", 1);
            preferences.putBool("init", true);
            preferences.end();
            Serial.println("NVS inicializado correctamente");
        } else {
            Serial.println("ERROR: No se pudo inicializar NVS");
            nvsDisponible = false;
        }
        return;
    }

    nvsDisponible = true;
    posicionActual = preferences.getInt("posicion", 1);

    for(int i = 0; i < NUM_PARKINGS; i++) {
        String keyOcupado = "ocu" + String(i);
        String keyCodigo = "cod" + String(i);
        parkingOcupado[i] = preferences.getBool(keyOcupado.c_str(), false);
        if(parkingOcupado[i]) {
            codigosParking[i] = preferences.getString(keyCodigo.c_str(), "0000");
        } else {
            codigosParking[i] = "";
        }
    }
    preferences.end();
    Serial.println("Estado cargado desde EEPROM");
}

void StorageManager::limpiar() {
    if(!nvsDisponible) {
        Serial.println("NVS no disponible");
        return;
    }

    if(preferences.begin("parking", false)) {
        preferences.clear();
        preferences.end();
    }

    Serial.println("EEPROM limpiada");
}
