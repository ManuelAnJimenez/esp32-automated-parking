#include "WebServerManager.h"

WebServerManager::WebServerManager(HardwareManager* hw, ParkingManager* pm, StateManager* st)
    : server(80), hardware(hw), parking(pm), state(st) {
}

void WebServerManager::init() {
    state->setMensajeDisplay("Iniciando WiFi", "AP Mode...");

    WiFi.mode(WIFI_AP);
    WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);

    IPAddress IP = WiFi.softAPIP();
    Serial.print("IP del AP: ");
    Serial.println(IP);

    // Re-inicializar hardware después de WiFi
    hardware->reinitAfterWiFi();

    state->setMensajeDisplay("WiFi: " + String(WIFI_SSID), "IP:" + IP.toString());
    vTaskDelay(pdMS_TO_TICKS(3000));

    // Configurar rutas del servidor usando lambdas
    server.on("/", [this]() { this->handleRoot(); });
    server.on("/status", [this]() { this->handleStatus(); });
    server.on("/action", [this]() { this->handleAction(); });
    server.on("/lock", [this]() { this->handleLock(); });
    server.on("/unlock", [this]() { this->handleUnlock(); });
    server.on("/test", [this]() { this->handleTest(); });

    server.begin();
    Serial.println("Servidor HTTP iniciado");

    if(MDNS.begin("parking")) {
        Serial.println("mDNS iniciado: parking.local");
    }
}

void WebServerManager::handleClient() {
    server.handleClient();
}

String WebServerManager::generarHTML() {
    String html = R"rawliteral(
<!DOCTYPE html>
<html lang='es'>
<head>
  <meta charset='UTF-8'>
  <meta name='viewport' content='width=device-width, initial-scale=1.0'>
  <title>Sistema de Parking</title>
  <style>
    * { margin: 0; padding: 0; box-sizing: border-box; }
    body {
      font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
      background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
      min-height: 100vh;
      display: flex;
      justify-content: center;
      align-items: center;
      padding: 20px;
    }
    .container {
      background: white;
      border-radius: 20px;
      box-shadow: 0 20px 60px rgba(0,0,0,0.3);
      max-width: 500px;
      width: 100%;
      padding: 30px;
    }
    h1 {
      color: #667eea;
      text-align: center;
      margin-bottom: 10px;
      font-size: 28px;
    }
    .status {
      background: #f8f9fa;
      padding: 15px;
      border-radius: 10px;
      margin-bottom: 20px;
      text-align: center;
    }
    .status-locked {
      background: #ffe5e5;
      border: 2px solid #ff6b6b;
    }
    .status-text {
      font-size: 14px;
      color: #666;
      margin-bottom: 5px;
    }
    .status-main {
      font-size: 18px;
      font-weight: bold;
      color: #333;
    }
    .lcd-display {
      background: #1a472a;
      color: #4af626;
      font-family: monospace;
      font-size: 18px;
      padding: 15px;
      border-radius: 10px;
      margin-bottom: 20px;
      box-shadow: inset 0 2px 10px rgba(0,0,0,0.5);
    }
    .lcd-line {
      min-height: 24px;
    }
    .parking-grid {
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      gap: 10px;
      margin-bottom: 20px;
    }
    .parking-slot {
      padding: 15px;
      border-radius: 10px;
      text-align: center;
      font-weight: bold;
    }
    .parking-libre {
      background: #d4edda;
      color: #155724;
    }
    .parking-ocupado {
      background: #f8d7da;
      color: #721c24;
    }
    .btn-group {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
      margin-bottom: 15px;
    }
    .btn {
      padding: 15px;
      border: none;
      border-radius: 10px;
      font-size: 16px;
      font-weight: bold;
      cursor: pointer;
      transition: all 0.3s;
      color: white;
    }
    .btn:hover { transform: translateY(-2px); box-shadow: 0 5px 15px rgba(0,0,0,0.2); }
    .btn:active { transform: translateY(0); }
    .btn-primary { background: #667eea; }
    .btn-success { background: #28a745; }
    .btn-danger { background: #dc3545; }
    .btn-warning { background: #ffc107; color: #333; }
    .btn:disabled {
      background: #ccc;
      cursor: not-allowed;
      transform: none;
    }
    .message {
      padding: 12px;
      border-radius: 8px;
      margin-bottom: 15px;
      text-align: center;
      font-weight: bold;
    }
    .message-success { background: #d4edda; color: #155724; }
    .message-error { background: #f8d7da; color: #721c24; }
    .message-info { background: #d1ecf1; color: #0c5460; }
  </style>
</head>
<body>
  <div class='container'>
    <h1>🚗 Parking Rotatorio</h1>
    <div class='status' id='status'>
      <div class='status-text'>Estado del Sistema</div>
      <div class='status-main' id='statusText'>Cargando...</div>
    </div>
    <div class='lcd-display'>
      <div class='lcd-line' id='lcd1'>Cargando...</div>
      <div class='lcd-line' id='lcd2'></div>
    </div>
    <div id='message'></div>
    <div class='parking-grid' id='parkingGrid'></div>
    <div class='btn-group'>
      <button class='btn btn-success' onclick='accion("ingresar")' id='btnIngresar'>Ingresar Vehículo</button>
      <button class='btn btn-primary' onclick='accion("retirar")' id='btnRetirar'>Retirar Vehículo</button>
      <button class='btn btn-warning' onclick='accion("admin")' id='btnAdmin'>Admin</button>
    </div>
    <button class='btn btn-danger' onclick='cancelar()' id='btnCancelar' style='width:100%; display:none;'>Cancelar Operación</button>
  </div>

  <script>
    let estadoActual = '';
    let updateInterval;

    function actualizarEstado() {
      fetch('/status')
        .then(res => res.json())
        .then(data => {
          estadoActual = data.estado;
          document.getElementById('statusText').textContent = data.estado;
          document.getElementById('lcd1').textContent = data.lcd1;
          document.getElementById('lcd2').textContent = data.lcd2;

          const statusDiv = document.getElementById('status');
          if(data.bloqueado && data.interfaz !== 'WEB') {
            statusDiv.className = 'status status-locked';
            document.getElementById('statusText').textContent = 'Sistema en uso desde ' + data.interfaz;
            deshabilitarBotones(true);
          } else {
            statusDiv.className = 'status';
            deshabilitarBotones(false);
          }

          if(data.mensaje) {
            mostrarMensaje(data.mensaje, 'info');
          }

          actualizarGrid(data.parkings);
        });
    }

    function actualizarGrid(parkings) {
      const grid = document.getElementById('parkingGrid');
      grid.innerHTML = '';
      parkings.forEach((ocupado, i) => {
        const slot = document.createElement('div');
        slot.className = ocupado ? 'parking-slot parking-ocupado' : 'parking-slot parking-libre';
        slot.innerHTML = 'P' + (i+1) + '<br>' + (ocupado ? 'OCUPADO' : 'LIBRE');
        grid.appendChild(slot);
      });
    }

    function deshabilitarBotones(deshabilitar) {
      ['btnIngresar', 'btnRetirar', 'btnAdmin'].forEach(id => {
        document.getElementById(id).disabled = deshabilitar;
      });
      document.getElementById('btnCancelar').style.display = deshabilitar && estadoActual !== 'Menu Principal' ? 'block' : 'none';
    }

    function mostrarMensaje(texto, tipo) {
      const msgDiv = document.getElementById('message');
      msgDiv.className = 'message message-' + tipo;
      msgDiv.textContent = texto;
      setTimeout(() => msgDiv.textContent = '', 5000);
    }

    function accion(tipo) {
      let codigo = '';
      if(tipo === 'retirar') {
        codigo = prompt('Ingrese código de 4 dígitos:');
        if(!codigo || codigo.length !== 4) {
          mostrarMensaje('Código inválido', 'error');
          return;
        }
      } else if(tipo === 'reset') {
        codigo = prompt('Código de reset (1111):');
        if(codigo !== '1111') {
          mostrarMensaje('Código incorrecto', 'error');
          return;
        }
        if(!confirm('¿Está seguro de resetear el sistema?')) return;
      } else if(tipo === 'admin') {
        codigo = prompt('Código de administrador (0000):');
        if(codigo !== '0000') {
          mostrarMensaje('Código incorrecto', 'error');
          return;
        }
      }

      fetch('/action?tipo=' + tipo + '&codigo=' + codigo)
        .then(res => res.json())
        .then(data => {
          if(data.success) {
            mostrarMensaje(data.mensaje, 'success');
            if(data.codigoGenerado) {
              alert('Código generado: ' + data.codigoGenerado + '\n¡Guárdelo!');
            }
          } else {
            mostrarMensaje(data.mensaje, 'error');
          }
          actualizarEstado();
        });
    }

    function cancelar() {
      fetch('/unlock').then(() => {
        mostrarMensaje('Operación cancelada', 'info');
        actualizarEstado();
      });
    }

    actualizarEstado();
    updateInterval = setInterval(actualizarEstado, 1000);
  </script>
</body>
</html>
)rawliteral";
    return html;
}

void WebServerManager::handleRoot() {
    server.send(200, "text/html", generarHTML());
}

void WebServerManager::handleStatus() {
    String json = "{";
    json += "\"estado\":\"" + state->getEstadoNombre() + "\",";
    json += "\"bloqueado\":" + String(state->getInterfaz() != NINGUNA ? "true" : "false") + ",";
    json += "\"interfaz\":\"" + String(state->getInterfaz() == KEYPAD ? "KEYPAD" : state->getInterfaz() == WEB ? "WEB" : "NINGUNA") + "\",";
    json += "\"lcd1\":\"" + state->getMensajeDisplay(0) + "\",";
    json += "\"lcd2\":\"" + state->getMensajeDisplay(1) + "\",";
    json += "\"mensaje\":\"" + state->getMensajeWeb() + "\",";
    json += "\"parkings\":[";
    for(int i = 0; i < NUM_PARKINGS; i++) {
        json += parking->isParkingOcupado(i) ? "true" : "false";
        if(i < NUM_PARKINGS - 1) json += ",";
    }
    json += "]}";
    server.send(200, "application/json", json);
}

void WebServerManager::handleAction() {
    if(!state->intentarBloquearInterfaz(WEB)) {
        server.send(200, "application/json", "{\"success\":false,\"mensaje\":\"Sistema en uso desde KEYPAD\"}");
        return;
    }

    String tipo = server.arg("tipo");
    String codigo = server.arg("codigo");

    String response = "{\"success\":false,\"mensaje\":\"Acción no implementada\"}";

    if(tipo == "ingresar") {
        if(parking->contarEspaciosLibres() == 0) {
            state->liberarInterfaz();
            response = "{\"success\":false,\"mensaje\":\"No hay espacios disponibles\"}";
        } else {
            // IMPORTANTE: Marcar que hay un proceso pendiente desde WEB
            state->setEstado(ESPERANDO_VEHICULO_INGRESO);
            state->setMensajeDisplay("Proceso ingreso", "iniciado desde WEB");
            response = "{\"success\":true,\"mensaje\":\"Proceso de ingreso iniciado. El sistema ejecutará el proceso completo.\"}";
        }
    }
    else if(tipo == "retirar") {
        if(codigo.length() != 4) {
            state->liberarInterfaz();
            response = "{\"success\":false,\"mensaje\":\"Código debe tener 4 dígitos\"}";
        } else {
            // Buscar el parking con este código
            int indiceParking = parking->buscarParkingPorCodigo(codigo);

            if(indiceParking == -1) {
                state->liberarInterfaz();
                response = "{\"success\":false,\"mensaje\":\"Código no encontrado\"}";
            } else {
                // Guardar código en StateManager para que TaskManager ejecute el retiro
                state->setCodigoTemporal(codigo);
                state->setParkingTemporal(indiceParking);
                state->setEstado(VALIDANDO_CODIGO_RETIRO);  // Estado existente
                state->setMensajeDisplay("Retirando P" + String(indiceParking + 1), "Codigo: " + codigo);
                response = "{\"success\":true,\"mensaje\":\"Retirando vehículo de parking " + String(indiceParking + 1) + "\"}";
            }
        }
    }
    else if(tipo == "admin") {
        String info = "Códigos: ";
        for(int i = 0; i < NUM_PARKINGS; i++) {
            info += "P" + String(i+1) + ":";
            info += parking->isParkingOcupado(i) ? parking->getCodigoParking(i) : "LIBRE";
            if(i < NUM_PARKINGS - 1) info += ", ";
        }
        response = "{\"success\":true,\"mensaje\":\"" + info + "\"}";
        state->liberarInterfaz();
    }

    server.send(200, "application/json", response);
}

void WebServerManager::handleLock() {
    if(state->intentarBloquearInterfaz(WEB)) {
        server.send(200, "application/json", "{\"success\":true}");
    } else {
        server.send(200, "application/json", "{\"success\":false}");
    }
}

void WebServerManager::handleUnlock() {
    state->liberarInterfaz();
    state->setEstado(MENU_PRINCIPAL);
    Serial.println("WEB: Interfaz liberada - Sistema disponible");
    server.send(200, "application/json", "{\"success\":true,\"mensaje\":\"Sistema liberado - Puede usar Keypad o Web\"}");
}

void WebServerManager::handleTest() {
    String tipo = server.arg("tipo");
    String response = "";

    if(tipo == "servo") {
        int angulo = server.arg("angulo").toInt();
        hardware->moverServo(angulo);
        response = "{\"success\":true,\"mensaje\":\"Servo movido a " + String(angulo) + " grados\"}";
    }
    else if(tipo == "sensor") {
        // Leer sensores IR
        bool ir1 = hardware->leerIRBarrera();
        bool ir2 = hardware->leerIRVehiculoCompleto();
        bool ir3 = hardware->leerIRHome();
        bool ir4 = hardware->leerIRPosicionMinima();

        response = "{\"success\":true,";
        response += "\"IR1_Barrera\":" + String(ir1 ? "true" : "false") + ",";
        response += "\"IR2_VehiculoCompleto\":" + String(ir2 ? "true" : "false") + ",";
        response += "\"IR3_HOME\":" + String(ir3 ? "true" : "false") + ",";
        response += "\"IR4_PosicionMinima\":" + String(ir4 ? "true" : "false") + ",";
        response += "\"mensaje\":\"Sensores IR leidos\"}";
    }
    else {
        response = "{\"success\":false,\"mensaje\":\"Tipo desconocido\"}";
    }

    server.send(200, "application/json", response);
}
