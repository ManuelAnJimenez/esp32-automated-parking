#ifndef WEBSERVER_MANAGER_H
#define WEBSERVER_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include "Config.h"
#include "HardwareManager.h"
#include "ParkingManager.h"
#include "StateManager.h"

class WebServerManager {
private:
    WebServer server;
    HardwareManager* hardware;
    ParkingManager* parking;
    StateManager* state;

    // Métodos privados para handlers
    void handleRoot();
    void handleStatus();
    void handleAction();
    void handleLock();
    void handleUnlock();
    void handleTest();

    String generarHTML();

public:
    WebServerManager(HardwareManager* hw, ParkingManager* pm, StateManager* st);

    void init();
    void handleClient();
};

#endif
