# Documentación de API Web

## Índice

- [Visión General](#visión-general)
- [Endpoints](#endpoints)
- [Formato de Datos](#formato-de-datos)
- [Códigos de Estado HTTP](#códigos-de-estado-http)
- [Ejemplos de Uso](#ejemplos-de-uso)
- [Interfaz Web](#interfaz-web)

## Visión General

El sistema expone una **API REST** a través de un servidor HTTP asíncrono (ESPAsyncWebServer) ejecutándose en el puerto **80**. La interfaz web es responsive y funciona en navegadores modernos.

### URL Base

```
http://<IP_DEL_ESP32>/
```

La IP se muestra en:
- Monitor serial al iniciar
- Pantalla LCD (línea 2)
- LED WiFi encendido indica conexión exitosa

### Tecnología

- **Servidor**: ESPAsyncWebServer
- **Puerto**: 80 (HTTP estándar)
- **Formato respuestas**: JSON y HTML
- **CORS**: Habilitado para desarrollo
- **Método async**: No bloquea ejecución de tareas

## Endpoints

### 1. GET `/` - Página Principal

Devuelve la interfaz web HTML completa.

**Request:**
```http
GET / HTTP/1.1
Host: 192.168.1.100
```

**Response:**
```http
HTTP/1.1 200 OK
Content-Type: text/html
Content-Length: ~5000

<!DOCTYPE html>
<html>
...
</html>
```

**Descripción**:
Página HTML responsive con:
- Estado en tiempo real de los 6 espacios
- Botones para Ingresar, Retirar y Admin
- Actualización automática cada 2 segundos
- Estilos CSS integrados
- JavaScript para interactividad

---

### 2. GET `/status` - Estado del Sistema

Obtiene el estado actual de todos los espacios de estacionamiento.

**Request:**
```http
GET /status HTTP/1.1
Host: 192.168.1.100
Accept: application/json
```

**Response:**
```http
HTTP/1.1 200 OK
Content-Type: application/json

{
  "espacios": [
    {
      "id": 1,
      "ocupado": true,
      "codigo": "****"
    },
    {
      "id": 2,
      "ocupado": false,
      "codigo": ""
    },
    {
      "id": 3,
      "ocupado": true,
      "codigo": "****"
    },
    {
      "id": 4,
      "ocupado": false,
      "codigo": ""
    },
    {
      "id": 5,
      "ocupado": true,
      "codigo": "****"
    },
    {
      "id": 6,
      "ocupado": false,
      "codigo": ""
    }
  ],
  "ocupados": 3,
  "libres": 3,
  "bloqueado": false,
  "estado": "MENU_PRINCIPAL"
}
```

**Campos:**

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `espacios` | Array | Lista de 6 espacios |
| `espacios[n].id` | Number | ID del espacio (1-6) |
| `espacios[n].ocupado` | Boolean | `true` si está ocupado |
| `espacios[n].codigo` | String | Código enmascarado (`****`) o vacío |
| `ocupados` | Number | Cantidad de espacios ocupados |
| `libres` | Number | Cantidad de espacios libres |
| `bloqueado` | Boolean | `true` si sistema está procesando |
| `estado` | String | Estado actual del sistema |

**Códigos de respuesta:**
- `200 OK`: Estado obtenido correctamente

---

### 3. POST `/ingresar` - Iniciar Proceso de Ingreso

Inicia el proceso de ingreso de un vehículo.

**Request:**
```http
POST /ingresar HTTP/1.1
Host: 192.168.1.100
Content-Type: application/json

{}
```

**Response (Éxito):**
```http
HTTP/1.1 200 OK
Content-Type: application/json

{
  "success": true,
  "mensaje": "Proceso de ingreso iniciado"
}
```

**Response (Sistema ocupado):**
```http
HTTP/1.1 423 Locked
Content-Type: application/json

{
  "success": false,
  "error": "Sistema ocupado, intente más tarde"
}
```

**Response (Sin espacios):**
```http
HTTP/1.1 503 Service Unavailable
Content-Type: application/json

{
  "success": false,
  "error": "No hay espacios disponibles"
}
```

**Comportamiento:**
1. Verifica que sistema no esté bloqueado
2. Verifica espacios disponibles
3. Cambia estado a `ESPERANDO_VEHICULO_INGRESO`
4. `taskProcessExecutor` detecta y ejecuta `procesoIngreso()`
5. Al finalizar, genera código y lo muestra en LCD

**Códigos de respuesta:**
- `200 OK`: Proceso iniciado correctamente
- `423 Locked`: Sistema ocupado con otro proceso
- `503 Service Unavailable`: Parking lleno

---

### 4. POST `/retirar` - Iniciar Proceso de Retiro

Inicia el proceso de retiro de un vehículo mediante código.

**Request:**
```http
POST /retirar HTTP/1.1
Host: 192.168.1.100
Content-Type: application/json

{
  "codigo": "1234"
}
```

**Response (Código válido):**
```http
HTTP/1.1 200 OK
Content-Type: application/json

{
  "success": true,
  "mensaje": "Proceso de retiro iniciado",
  "parking": 3
}
```

**Response (Código inválido):**
```http
HTTP/1.1 404 Not Found
Content-Type: application/json

{
  "success": false,
  "error": "Código inválido"
}
```

**Response (Sistema ocupado):**
```http
HTTP/1.1 423 Locked
Content-Type: application/json

{
  "success": false,
  "error": "Sistema ocupado, intente más tarde"
}
```

**Campos request:**

| Campo | Tipo | Requerido | Descripción |
|-------|------|-----------|-------------|
| `codigo` | String | Sí | Código de 4 dígitos |

**Campos response:**

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `success` | Boolean | `true` si el proceso inició |
| `mensaje` | String | Mensaje descriptivo |
| `parking` | Number | Número de parking (1-6) |
| `error` | String | Mensaje de error (si aplica) |

**Comportamiento:**
1. Valida formato de código (4 dígitos)
2. Busca código en sistema
3. Si es válido, cambia estado a `ESPERANDO_CODIGO_RETIRO`
4. `taskProcessExecutor` ejecuta `procesoRetiro(codigo)`
5. Mueve plataforma, abre barrera, espera salida
6. Libera espacio y elimina código

**Códigos de respuesta:**
- `200 OK`: Proceso iniciado correctamente
- `404 Not Found`: Código no encontrado
- `423 Locked`: Sistema ocupado

---

### 5. POST `/admin` - Consulta Administrativa

Muestra estadísticas del sistema (requiere código de administrador).

**Request:**
```http
POST /admin HTTP/1.1
Host: 192.168.1.100
Content-Type: application/json

{
  "codigo": "5678"
}
```

**Response (Código correcto):**
```http
HTTP/1.1 200 OK
Content-Type: application/json

{
  "success": true,
  "estadisticas": {
    "ocupados": 3,
    "libres": 3,
    "total": 6,
    "detalles": [
      {
        "parking": 1,
        "ocupado": true,
        "codigo": "1234"
      },
      {
        "parking": 2,
        "ocupado": false,
        "codigo": ""
      },
      ...
    ]
  }
}
```

**Response (Código incorrecto):**
```http
HTTP/1.1 401 Unauthorized
Content-Type: application/json

{
  "success": false,
  "error": "Código de administrador incorrecto"
}
```

**Campos request:**

| Campo | Tipo | Requerido | Descripción |
|-------|------|-----------|-------------|
| `codigo` | String | Sí | Código admin: `5678` |

**Códigos de respuesta:**
- `200 OK`: Autenticación exitosa, datos devueltos
- `401 Unauthorized`: Código incorrecto

---

## Formato de Datos

### JSON Schema - Estado del Sistema

```json
{
  "$schema": "http://json-schema.org/draft-07/schema#",
  "type": "object",
  "properties": {
    "espacios": {
      "type": "array",
      "minItems": 6,
      "maxItems": 6,
      "items": {
        "type": "object",
        "properties": {
          "id": { "type": "integer", "minimum": 1, "maximum": 6 },
          "ocupado": { "type": "boolean" },
          "codigo": { "type": "string", "pattern": "^(\\*{4}|)$" }
        },
        "required": ["id", "ocupado", "codigo"]
      }
    },
    "ocupados": { "type": "integer", "minimum": 0, "maximum": 6 },
    "libres": { "type": "integer", "minimum": 0, "maximum": 6 },
    "bloqueado": { "type": "boolean" },
    "estado": { "type": "string" }
  },
  "required": ["espacios", "ocupados", "libres", "bloqueado", "estado"]
}
```

### Estados del Sistema

| Estado | Descripción |
|--------|-------------|
| `MENU_PRINCIPAL` | Sistema en reposo, esperando comando |
| `SISTEMA_OCUPADO` | Procesando operación |
| `ESPERANDO_VEHICULO_INGRESO` | Esperando detección de vehículo |
| `VEHICULO_INGRESANDO` | Vehículo ingresando |
| `ESPERANDO_CODIGO_RETIRO` | Esperando input de código |
| `VALIDANDO_CODIGO` | Verificando código ingresado |
| `VEHICULO_RETIRANDO` | Vehículo saliendo |
| `RESET_EMERGENCIA_CODIGO` | Solicitando código reset |
| `MENU_ADMIN_CODIGO` | Solicitando código admin |
| `ERROR_SISTEMA` | Error crítico |
| `HOMING` | Calibrando posición HOME |

## Códigos de Estado HTTP

| Código | Significado | Uso en API |
|--------|-------------|------------|
| `200 OK` | Éxito | Operación completada |
| `401 Unauthorized` | No autorizado | Código admin incorrecto |
| `404 Not Found` | No encontrado | Código de retiro inválido |
| `423 Locked` | Recurso bloqueado | Sistema ocupado |
| `503 Service Unavailable` | Servicio no disponible | Parking lleno |

## Ejemplos de Uso

### Ejemplo 1: Consultar Estado (cURL)

```bash
curl -X GET http://192.168.1.100/status
```

**Respuesta:**
```json
{
  "espacios": [
    {"id": 1, "ocupado": false, "codigo": ""},
    {"id": 2, "ocupado": false, "codigo": ""},
    {"id": 3, "ocupado": false, "codigo": ""},
    {"id": 4, "ocupado": false, "codigo": ""},
    {"id": 5, "ocupado": false, "codigo": ""},
    {"id": 6, "ocupado": false, "codigo": ""}
  ],
  "ocupados": 0,
  "libres": 6,
  "bloqueado": false,
  "estado": "MENU_PRINCIPAL"
}
```

---

### Ejemplo 2: Ingresar Vehículo (cURL)

```bash
curl -X POST http://192.168.1.100/ingresar \
  -H "Content-Type: application/json" \
  -d '{}'
```

**Respuesta:**
```json
{
  "success": true,
  "mensaje": "Proceso de ingreso iniciado"
}
```

---

### Ejemplo 3: Retirar Vehículo (JavaScript/Fetch)

```javascript
async function retirarVehiculo(codigo) {
  try {
    const response = await fetch('http://192.168.1.100/retirar', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json'
      },
      body: JSON.stringify({ codigo: codigo })
    });

    const data = await response.json();

    if (response.ok) {
      console.log('Retiro iniciado:', data.mensaje);
      console.log('Parking:', data.parking);
    } else {
      console.error('Error:', data.error);
    }
  } catch (error) {
    console.error('Error de conexión:', error);
  }
}

// Uso:
retirarVehiculo("1234");
```

---

### Ejemplo 4: Consulta Admin (Python)

```python
import requests
import json

def consultar_admin(ip, codigo_admin):
    url = f"http://{ip}/admin"
    payload = {"codigo": codigo_admin}
    headers = {"Content-Type": "application/json"}

    response = requests.post(url, json=payload, headers=headers)

    if response.status_code == 200:
        data = response.json()
        print(f"Ocupados: {data['estadisticas']['ocupados']}")
        print(f"Libres: {data['estadisticas']['libres']}")

        for detalle in data['estadisticas']['detalles']:
            estado = "OCUPADO" if detalle['ocupado'] else "LIBRE"
            print(f"Parking {detalle['parking']}: {estado}")
    else:
        print(f"Error: {response.json()['error']}")

# Uso:
consultar_admin("192.168.1.100", "5678")
```

---

### Ejemplo 5: Monitoreo en Tiempo Real (JavaScript)

```javascript
// Actualizar estado cada 2 segundos
setInterval(async () => {
  try {
    const response = await fetch('http://192.168.1.100/status');
    const data = await response.json();

    // Actualizar UI
    document.getElementById('ocupados').textContent = data.ocupados;
    document.getElementById('libres').textContent = data.libres;

    // Actualizar cada espacio
    data.espacios.forEach(espacio => {
      const elemento = document.getElementById(`parking-${espacio.id}`);
      elemento.className = espacio.ocupado ? 'ocupado' : 'libre';
      elemento.textContent = `P${espacio.id}\n${espacio.ocupado ? 'OCUPADO' : 'LIBRE'}`;
    });

  } catch (error) {
    console.error('Error al actualizar estado:', error);
  }
}, 2000);
```

## Interfaz Web

### Estructura HTML

```html
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Sistema de Parking</title>
    <style>
        /* CSS responsive integrado */
        body { font-family: Arial; margin: 20px; }
        .container { max-width: 600px; margin: 0 auto; }
        .parking-grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; }
        .parking-slot { padding: 20px; text-align: center; border-radius: 5px; }
        .libre { background-color: #4CAF50; color: white; }
        .ocupado { background-color: #f44336; color: white; }
        .btn-group { margin: 20px 0; }
        .btn { padding: 15px 30px; margin: 5px; border-radius: 5px; cursor: pointer; }
        .btn-success { background-color: #4CAF50; color: white; }
        .btn-primary { background-color: #2196F3; color: white; }
        .btn-warning { background-color: #ff9800; color: white; }
    </style>
</head>
<body>
    <div class="container">
        <h1>Sistema de Parking</h1>
        <div id="info">
            Ocupados: <span id="ocupados">0</span> |
            Libres: <span id="libres">6</span>
        </div>

        <div class="parking-grid">
            <!-- 6 espacios generados dinámicamente -->
        </div>

        <div class="btn-group">
            <button class="btn btn-success" onclick="ingresar()">Ingresar Vehículo</button>
            <button class="btn btn-primary" onclick="retirar()">Retirar Vehículo</button>
            <button class="btn btn-warning" onclick="admin()">Admin</button>
        </div>
    </div>

    <script>
        // JavaScript para interactividad y actualización automática
        function actualizarEstado() { /* ... */ }
        function ingresar() { /* ... */ }
        function retirar() { /* ... */ }
        function admin() { /* ... */ }

        setInterval(actualizarEstado, 2000);  // Actualizar cada 2s
    </script>
</body>
</html>
```

### Características de la Interfaz

✅ **Responsive**: Funciona en móviles, tablets y desktop
✅ **Actualización automática**: Estado cada 2 segundos
✅ **Colores intuitivos**: Verde = libre, Rojo = ocupado
✅ **Prompts interactivos**: Solicita códigos con `prompt()`
✅ **Feedback visual**: Alertas de éxito/error
✅ **Sin dependencias**: No requiere bibliotecas externas

### Flujo de Usuario - Ingreso Web

1. Usuario abre navegador → `http://192.168.1.100`
2. Ve estado de 6 espacios en tiempo real
3. Presiona botón **"Ingresar Vehículo"**
4. Sistema verifica espacios disponibles
5. Respuesta: "Proceso iniciado - Acerque vehículo"
6. Usuario acerca vehículo al sensor IR BARRERA (3 segundos)
7. Barrera se abre automáticamente
8. Vehículo ingresa
9. Barrera se cierra
10. **Código se muestra en LCD** (no en web por seguridad)
11. Usuario anota código de LCD
12. Web se actualiza mostrando 1 espacio menos disponible

### Flujo de Usuario - Retiro Web

1. Usuario abre navegador → `http://192.168.1.100`
2. Presiona botón **"Retirar Vehículo"**
3. Aparece prompt: "Ingrese código de 4 dígitos"
4. Usuario ingresa código (ej: `1234`)
5. Sistema valida código
6. Si es válido: plataforma baja, barrera abre
7. Usuario retira vehículo
8. Sistema libera espacio
9. Web se actualiza mostrando 1 espacio más disponible

---

## Seguridad

### Consideraciones de Seguridad

⚠️ **Advertencias:**

1. **No usar en producción sin HTTPS**: La API transmite códigos en texto plano
2. **Códigos enmascarados en `/status`**: Los códigos reales NO se exponen vía web
3. **Código admin hardcodeado**: Cambiar `CODIGO_ADMIN` en `Config.h` antes de deploy
4. **Sin rate limiting**: Vulnerable a ataques de fuerza bruta
5. **Sin autenticación**: Cualquiera en la red WiFi puede usar el sistema

### Mejoras Recomendadas para Producción

```cpp
// TODO: Implementar para producción
- [ ] HTTPS con certificado autofirmado
- [ ] Autenticación con JWT o sesiones
- [ ] Rate limiting (máximo 5 intentos/minuto)
- [ ] Logging de accesos
- [ ] Encriptación de códigos en NVS
- [ ] WebSockets para actualización en tiempo real
- [ ] Modo AP captive portal para configuración inicial
```

---

**Revisión**: v1.0
**Última actualización**: Enero 2026
