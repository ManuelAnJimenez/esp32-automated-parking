#include "StateManager.h"

StateManager::StateManager() {
    mutex = NULL;
}

void StateManager::init() {
    mutex = xSemaphoreCreateMutex();

    if(mutex != NULL) {
        xSemaphoreTake(mutex, portMAX_DELAY);

        estado.estado = MENU_PRINCIPAL;
        estado.estadoAnterior = MENU_PRINCIPAL;
        estado.interfaz = NINGUNA;
        estado.mensajeDisplay[0] = "1:Ingr 2:Retir";
        estado.mensajeDisplay[1] = "3:Reset 4:Admin";
        estado.mensajeWeb = "";
        estado.tiempoUltimaActividad = millis();
        estado.procesoActivo = false;

        resetearVariablesTemporales();

        xSemaphoreGive(mutex);
        Serial.println("StateManager inicializado con mutex");
    } else {
        Serial.println("ERROR: No se pudo crear mutex en StateManager");
    }
}

EstadoSistema StateManager::getEstado() {
    EstadoSistema ret = MENU_PRINCIPAL;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.estado;
        xSemaphoreGive(mutex);
    }
    return ret;
}

InterfazActiva StateManager::getInterfaz() {
    InterfazActiva ret = NINGUNA;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.interfaz;
        xSemaphoreGive(mutex);
    }
    return ret;
}

String StateManager::getMensajeDisplay(int linea) {
    String ret = "";
    if(linea >= 0 && linea <= 1) {
        if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            ret = estado.mensajeDisplay[linea];
            xSemaphoreGive(mutex);
        }
    }
    return ret;
}

String StateManager::getMensajeWeb() {
    String ret = "";
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.mensajeWeb;
        xSemaphoreGive(mutex);
    }
    return ret;
}

bool StateManager::isProcesoActivo() {
    bool ret = false;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.procesoActivo;
        xSemaphoreGive(mutex);
    }
    return ret;
}

String StateManager::getCodigoTemporal() {
    String ret = "";
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.codigoTemporal;
        xSemaphoreGive(mutex);
    }
    return ret;
}

int StateManager::getParkingTemporal() {
    int ret = -1;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.parkingTemporal;
        xSemaphoreGive(mutex);
    }
    return ret;
}

unsigned long StateManager::getTiempoUltimaActividad() {
    unsigned long ret = 0;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ret = estado.tiempoUltimaActividad;
        xSemaphoreGive(mutex);
    }
    return ret;
}

void StateManager::setEstado(EstadoSistema nuevoEstado) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.estadoAnterior = estado.estado;
        estado.estado = nuevoEstado;
        Serial.print("Estado cambiado a: ");
        Serial.println(getEstadoNombre());
        xSemaphoreGive(mutex);
    }
}

void StateManager::setInterfaz(InterfazActiva nuevaInterfaz) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.interfaz = nuevaInterfaz;
        xSemaphoreGive(mutex);
    }
}

void StateManager::setMensajeDisplay(const String& linea1, const String& linea2) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.mensajeDisplay[0] = linea1;
        estado.mensajeDisplay[1] = linea2;
        xSemaphoreGive(mutex);
    }
}

void StateManager::setMensajeWeb(const String& mensaje) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.mensajeWeb = mensaje;
        xSemaphoreGive(mutex);
    }
}

void StateManager::setProcesoActivo(bool activo) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.procesoActivo = activo;
        xSemaphoreGive(mutex);
    }
}

void StateManager::setCodigoTemporal(const String& codigo) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.codigoTemporal = codigo;
        xSemaphoreGive(mutex);
    }
}

void StateManager::setParkingTemporal(int parking) {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.parkingTemporal = parking;
        xSemaphoreGive(mutex);
    }
}

void StateManager::actualizarTiempoActividad() {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.tiempoUltimaActividad = millis();
        xSemaphoreGive(mutex);
    }
}

bool StateManager::intentarBloquearInterfaz(InterfazActiva interfaz) {
    bool exito = false;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if(estado.interfaz == NINGUNA || estado.interfaz == interfaz) {
            estado.interfaz = interfaz;
            estado.tiempoUltimaActividad = millis();
            exito = true;
        }
        xSemaphoreGive(mutex);
    }
    return exito;
}

void StateManager::liberarInterfaz() {
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        estado.interfaz = NINGUNA;
        estado.procesoActivo = false;
        estado.estado = MENU_PRINCIPAL;
        estado.mensajeDisplay[0] = "1:Ingr 2:Retir";
        estado.mensajeDisplay[1] = "3:Reset 4:Admin";
        estado.mensajeWeb = "";
        resetearVariablesTemporales();
        xSemaphoreGive(mutex);
    }
}

bool StateManager::verificarTimeout() {
    bool timeout = false;
    if(xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if(estado.interfaz != NINGUNA &&
           (millis() - estado.tiempoUltimaActividad > TIMEOUT_INTERFAZ)) {
            timeout = true;
            Serial.println("Timeout detectado - Liberando interfaz");
        }
        xSemaphoreGive(mutex);
    }

    if(timeout) {
        liberarInterfaz();
    }

    return timeout;
}

void StateManager::resetearVariablesTemporales() {
    // No requiere mutex, se llama desde funciones que ya tienen el mutex
    estado.codigoTemporal = "";
    estado.parkingTemporal = -1;
    estado.distanciaTemporal = 0.0;
    estado.tiempoDeteccion = 0;
    estado.deteccionIniciada = false;
}

String StateManager::getEstadoNombre() {
    // No requiere mutex, solo para debug
    switch(estado.estado) {
        case MENU_PRINCIPAL: return "MENU_PRINCIPAL";
        case ESPERANDO_VEHICULO_INGRESO: return "ESPERANDO_VEHICULO_INGRESO";
        case DETECTANDO_VEHICULO_INGRESO: return "DETECTANDO_VEHICULO_INGRESO";
        case PLUMA_ABIERTA_INGRESO: return "PLUMA_ABIERTA_INGRESO";
        case CERRANDO_PLUMA_INGRESO: return "CERRANDO_PLUMA_INGRESO";
        case ASIGNANDO_CODIGO: return "ASIGNANDO_CODIGO";
        case MOVIENDO_POSICION_LIBRE: return "MOVIENDO_POSICION_LIBRE";
        case ESPERANDO_CODIGO_RETIRO: return "ESPERANDO_CODIGO_RETIRO";
        case VALIDANDO_CODIGO_RETIRO: return "VALIDANDO_CODIGO_RETIRO";
        case ROTANDO_A_VEHICULO: return "ROTANDO_A_VEHICULO";
        case PLUMA_ABIERTA_RETIRO: return "PLUMA_ABIERTA_RETIRO";
        case ESPERANDO_SALIDA_VEHICULO: return "ESPERANDO_SALIDA_VEHICULO";
        case CERRANDO_PLUMA_RETIRO: return "CERRANDO_PLUMA_RETIRO";
        case LIBERANDO_PARKING: return "LIBERANDO_PARKING";
        case MENU_ADMIN_CODIGO: return "MENU_ADMIN_CODIGO";
        case MENU_ADMIN_ACTIVO: return "MENU_ADMIN_ACTIVO";
        case RESET_EMERGENCIA_CODIGO: return "RESET_EMERGENCIA_CODIGO";
        case RESET_EMERGENCIA_CONFIRMACION: return "RESET_EMERGENCIA_CONFIRMACION";
        case RESET_EMERGENCIA_EJECUTANDO: return "RESET_EMERGENCIA_EJECUTANDO";
        case CALIBRANDO_HOMING: return "CALIBRANDO_HOMING";
        case SISTEMA_OCUPADO: return "SISTEMA_OCUPADO";
        default: return "DESCONOCIDO";
    }
}
