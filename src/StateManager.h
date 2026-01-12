#ifndef STATE_MANAGER_H
#define STATE_MANAGER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "Config.h"

// ============ ENUMERACIONES ============

enum EstadoSistema {
    MENU_PRINCIPAL,
    ESPERANDO_VEHICULO_INGRESO,
    DETECTANDO_VEHICULO_INGRESO,
    PLUMA_ABIERTA_INGRESO,
    CERRANDO_PLUMA_INGRESO,
    ASIGNANDO_CODIGO,
    MOVIENDO_POSICION_LIBRE,
    ESPERANDO_CODIGO_RETIRO,
    VALIDANDO_CODIGO_RETIRO,
    ROTANDO_A_VEHICULO,
    PLUMA_ABIERTA_RETIRO,
    ESPERANDO_SALIDA_VEHICULO,
    CERRANDO_PLUMA_RETIRO,
    LIBERANDO_PARKING,
    MENU_ADMIN_CODIGO,
    MENU_ADMIN_ACTIVO,
    RESET_EMERGENCIA_CODIGO,
    RESET_EMERGENCIA_CONFIRMACION,
    RESET_EMERGENCIA_EJECUTANDO,
    CALIBRANDO_HOMING,
    SISTEMA_OCUPADO
};

enum InterfazActiva {
    NINGUNA,
    KEYPAD,
    WEB
};

// ============ ESTRUCTURA DE ESTADO GLOBAL ============

struct EstadoGlobal {
    EstadoSistema estado;
    EstadoSistema estadoAnterior;
    InterfazActiva interfaz;
    String mensajeDisplay[2];  // Línea 1 y Línea 2 del LCD
    String mensajeWeb;
    unsigned long tiempoUltimaActividad;
    bool procesoActivo;

    // Variables de proceso temporal
    String codigoTemporal;
    int parkingTemporal;
    float distanciaTemporal;
    unsigned long tiempoDeteccion;
    bool deteccionIniciada;
};

// ============ CLASE STATE MANAGER ============

class StateManager {
private:
    EstadoGlobal estado;
    SemaphoreHandle_t mutex;

public:
    StateManager();

    void init();

    // Getters thread-safe
    EstadoSistema getEstado();
    InterfazActiva getInterfaz();
    String getMensajeDisplay(int linea);
    String getMensajeWeb();
    bool isProcesoActivo();
    String getCodigoTemporal();
    int getParkingTemporal();
    unsigned long getTiempoUltimaActividad();

    // Setters thread-safe
    void setEstado(EstadoSistema nuevoEstado);
    void setInterfaz(InterfazActiva nuevaInterfaz);
    void setMensajeDisplay(const String& linea1, const String& linea2);
    void setMensajeWeb(const String& mensaje);
    void setProcesoActivo(bool activo);
    void setCodigoTemporal(const String& codigo);
    void setParkingTemporal(int parking);
    void actualizarTiempoActividad();

    // Control de acceso
    bool intentarBloquearInterfaz(InterfazActiva interfaz);
    void liberarInterfaz();
    bool verificarTimeout();

    // Helpers
    void resetearVariablesTemporales();
    String getEstadoNombre();
};

#endif
