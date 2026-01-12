#ifndef PARKING_MANAGER_H
#define PARKING_MANAGER_H

#include <Arduino.h>
#include "Config.h"
#include "HardwareManager.h"
#include "StorageManager.h"

class ParkingManager {
private:
    HardwareManager* hardware;
    StorageManager* storage;

    int posicionActual;
    bool parkingOcupado[NUM_PARKINGS];
    String codigosParking[NUM_PARKINGS];

public:
    ParkingManager(HardwareManager* hw, StorageManager* st);

    void init();
    void calibrarPosicionInicial();

    // Getters
    int getPosicionActual() const { return posicionActual; }
    bool isParkingOcupado(int indice) const { return parkingOcupado[indice]; }
    String getCodigoParking(int indice) const { return codigosParking[indice]; }

    // Setters
    void setParkingOcupado(int indice, bool ocupado) { parkingOcupado[indice] = ocupado; }
    void setCodigoParking(int indice, const String& codigo) { codigosParking[indice] = codigo; }

    // Operaciones
    void rotarPlataforma(int posiciones, bool mostrarMensaje = true);
    void moverAPosicionPorContador(int plataformaDestino);  // Mueve usando contador IR4
    void guardarEstado();
    void limpiarEstado();

    // Búsqueda y utilidades
    int contarEspaciosLibres();
    int contarEspaciosOcupados();
    int buscarPrimerEspacioLibre();
    int buscarSiguientePosicionLibre();
    int buscarParkingPorCodigo(const String& codigo);
    void moverAPosicionLibre();
    String generarCodigoAleatorio();
};

#endif
