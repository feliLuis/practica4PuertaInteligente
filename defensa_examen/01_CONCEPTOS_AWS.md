# 01 — Conceptos AWS aplicados a la chapa inteligente

> Los nombres son los del código/plantillas. Lo que depende del despliegue real se marca **(no verificado en consola AWS)**.

## 1. Thing y Client ID

- Un **Thing** es la representación lógica del dispositivo en IoT Core. Aquí el Thing y el Client ID MQTT son el mismo valor: `chapa-inteligente-01` (`aws/configuracion/configuracion_recursos_aws.h`, `parametros.ejemplo.json`).
- El firmware fija el Client ID con `ConfiguracionAWS::NOMBRE_OBJETO` y valida que el canal ESP-NOW coincida con `RecursosAWS::CANAL_ESP_NOW` (`TelemetriaAWS.cpp:130-150`).
- **Certificado ≠ política ≠ rol IAM**. No confundirlos:
  - **Certificado X.509**: identifica criptográficamente al dispositivo en el handshake TLS mutuo (puerto 8883). No concede permisos por sí solo.
  - **Política IoT**: permisos de *qué puede hacer* ese cliente en IoT Core (connect/publish/subscribe sobre recursos ARN).
  - **Política/Rol IAM**: permisos de los servicios AWS entre sí (una Lambda escribiendo en DynamoDB, IoT Core invocando una Lambda).
- **Regla de mínimum privilege**: la política del dispositivo concede `iot:Connect` al client exacto y `iot:Publish` a tópicos exactos; nada de `*`.

## 2. MQTT sobre TLS

- MQTT es el protocolo de mensajería publicación/suscripción; aquí va sobre **TLS en el puerto 8883** con certificado de cliente (mTLS).
- Calidades de servicio: el firmware publica con **QoS 1** ("al menos una vez"), lo que puede duplicar mensajes. Por eso la nube **deduplica** (ver §6).
- **QoS 1 no significa entrega a DynamoDB**: solo confirma el intercambio con el broker/Shadow. `PUBACK` no es una escritura en la base de datos (`documentacion/estabilidad-firmware.md:87`).
- Tópicos usados: `chapa/chapa-inteligente-01/eventos`, `.../rfid/solicitud`, `.../rfid/respuesta`, `$aws/things/chapa-inteligente-01/shadow/update`, `.../shadow/get`, `.../shadow/update/delta`.
- **ESP-NOW ≠ MQTT**: ESP-NOW es radio punto a punto entre los dos ESP32 (sin IP, sin nube); MQTT es la salida a Internet desde el control. No son intercambiables ni redundantes.

## 3. Política IoT (plantilla `politica-iot.propuesta.json`)

Permisos que la plantilla concede al cliente `chapa-inteligente-01` (region `us-east-2`, cuenta parametrizada):

| Acción | Recurso(s) |
|---|---|
| `iot:Connect` | `client/chapa-inteligente-01` |
| `iot:Publish` | `topic/chapa/chapa-inteligente-01/eventos`, `.../rfid/solicitud`, `.../rfid/respuesta`, `$aws/things/chapa-inteligente-01/shadow/update`, `.../shadow/get` |
| `iot:Subscribe` | `topicfilter/.../rfid/respuesta`, `$aws/things/.../shadow/get/accepted`, `get/rejected`, `update/accepted`, `update/rejected`, `update/delta` |
| `iot:Receive` | los mismos tópicos de suscripción |

- La variante `politica-iot.solo-telemetria.propuesta.json` es **mínima** (solo Connect + Publish a eventos y shadow/update) y se usa para el **dispositivo físico** en la auditoría; la política con suscripciones es del **laboratorio aislado** (`documentacion/revision-shadow.md:25-27`).
- Una política **no** crea el recurso: si el Thing o el certificado no existen, `Connect` falla aunque la política sea correcta.
- **No verificado en consola AWS**: ARN de cuenta, versión desplegada y asociación certificado↔política.

## 4. Device Shadow (estado deseado vs reportado)

El Shadow es un documento JSON por Thing con tres secciones:

- `state.reported`: lo que el **dispositivo reporta** (última instantánea).
- `state.desired`: lo que la **nube quiere** que el dispositivo haga.
- `state.delta`: diferencia calculada por IoT Core (`desired` menos `reported`); se publica en `.../shadow/update/delta`.

Reglas para la defensa:

- `reported` **no** es una confirmación física: `estadoCerrojo` es la última orden PWM estimada; el Reed solo confirma puerta abierta/cerrada (`CONTRATO_DATOS.md`, `documentacion/revision-shadow.md:62-66`).
- `desired` es una **solicitud**, no una ejecución.
- `update/accepted` significa que el Shadow **almacenó** el documento, no que el servo se movió.
- El firmware del dispositivo **no consume** `update/accepted`/`update/rejected`; solo `demo_integral_banco` consume `update/delta` para la orden de apertura del SG90 (`documentacion/estabilidad-firmware.md:35`).
- La Lambda de Alexa usa **concurrencia optimista**: lee `version` y la envía en `update_thing_shadow`; si otro cambió el documento, IoT Core responde `ConflictException` y la Lambda pide reintentar (`chapa-skill-alexa/funcion_lambda.py:119-131`).

Shadow inicial propuesto (`shadow-inicial.propuesto.json`):

```json
"reported": {
  "estadoPuerta": "desconocido",
  "estadoCerrojo": "desconocido",
  "modoOperacion": "automatico",
  "segundosAutocierre": 10,
  "sensoresDisponibles": false
}
```

## 5. DynamoDB

- **`HistorialChapa`**: historial de eventos. Clave de partición `nombreObjeto` (HASH) y de ordenación `claveEvento` (RANGE). Modo `PAY_PER_REQUEST`. Atributo TTL `caducidad`.
  - `claveEvento = "<marcaTiempoISO>#<32hex>"`, derivada del `idEvento`.
  - `caducidad = marcaTiempoIngreso/1000 + retención` (retención por defecto 30 días = 2592000 s) (`chapa-almacenar-eventos/funcion_lambda.py:100-123`).
  - TTL **no** borra al instante: DynamoDB elimina de forma diferida; la fila puede seguir visible un tiempo.
- **`VinculacionesAlexa`**: mapea `idUsuario` de Alexa → `nombreObjeto`. Clave de partición `idUsuario`.
- **`CredencialesChapa`**: usada por la Lambda de validación. Clave `nombreObjeto` + `idCredencial`; atributos `estadoCredencial` (`activa`/`revocada`) y opcional `venceEn` (epoch en ms). **No está en la plantilla `tablas-dynamodb.propuestas.json`** → crearla/documentarla es un pendiente.
- Por qué DynamoDB y no una tabla SQL: esquema flexible, TTL nativo, escala y costo por petición; no hay consultas relacionales complejas en este caso.

## 6. Lambda

### 6.1 `chapa-almacenar-eventos` (historial)

- Se invoca desde la **regla IoT** al llegar un evento al tópico de eventos.
- Valida contrato y **deduplica** con `ConditionExpression="attribute_not_exists(claveEvento)"` (`funcion_lambda.py:129`). Un duplicado devuelve `statusCode 200` con `"duplicado": true`.
- Valida: `idEvento` = `13 dígitos # 32 hex` (`ID_EVENTO`), coherencia entre `marcaTiempo` y el prefijo del `idEvento`, `marcaTiempoIngreso` razonable, enums por campo, campos obligatorios por tipo, longitudes de texto y rangos numéricos (`funcion_lambda.py:50-97`).
- `TOLERANCIA_RELOJ_MS = 5000` y `marcaTiempo` no puede superar el ingreso en más de 5 s; `MARCA_TIEMPO_MAXIMA_MS = 4102444800000` (año 2100).
- Rechaza `simulado: true` (`funcion_lambda.py:60-61`): el histórico no guarda simulaciones.
- Si falla la escritura con otro error, **relanza** para que Lambda reintente (`funcion_lambda.py:130-133`).
- Variables de entorno: `NOMBRE_OBJETO`, `TABLA_HISTORIAL=HistorialChapa`, `RETENCION_DIAS=30` (`funciones-lambda.propuestas.json`).

### 6.2 `chapa-skill-alexa` (voz)

- Consulta `reported`, calcula antigüedad y responde; para la apertura escribe `desired.orden`.
- Orden: `{id: requestId, accion: "desbloquear", venceEn: ahora + 30000}` (`funcion_lambda.py:236-238`).
- Identifica al usuario por `context.System.user.userId`, comprueba el vínculo en `VinculacionesAlexa` y opcionalmente `ALEXA_USUARIO_AUTORIZADO` (`funcion_lambda.py:280-292`).
- **No** afirma movimiento físico; distingue "orden registrada", "vencida" y "rechazada" (`funcion_lambda.py:143-158`).
- Si `ENDPOINT_DATOS_IOT` está vacío, lanza error (`funcion_lambda.py:45-48`).

### 6.3 `chapa-validar-credenciales` (RFID en demo)

- Recibe `{idCredencial, idSolicitud, origenIoT}` y valida `origenIoT == "chapa-inteligente-01"` e `idSolicitud` entero sin signo de 32 bits (`funcion_lambda.py:82-88`).
- Busca la credencial en `CredencialesChapa` bajo `chapa-inteligente-9000` (partición de laboratorio).
- Publica en `chapa/chapa-inteligente-01/rfid/respuesta` el payload ASCII `"<idSolicitud> <motivo>"` con QoS 1 (`funcion_lambda.py:90-92`).
- Motivos posibles: `solicitud_invalida`, `credencial_no_ficticia`, `permiso_denegado`, `servicio_no_disponible`, `error_conexion`, `credencial_inexistente`, `credencial_revocada`, `registro_invalido`, `credencial_vencida`, `credencial_activa`.

## 7. IoT Rule

Plantilla `regla-iot.propuesta.json`:

```sql
SELECT idEvento, marcaTiempo, tipoEvento, origen, resultado, estadoPuerta,
       estadoCerrojo, modoOperacion, segundosAutocierre, sensoresDisponibles,
       motivo, idCredencial, secuencia, diferido, simulado,
       topic(2) AS nombreObjeto, timestamp() AS marcaTiempoIngreso
FROM 'chapa/chapa-inteligente-01/eventos'
```

- `topic(2)` extrae `chapa-inteligente-01` del tópico → se convierte en `nombreObjeto`, que la Lambda valida contra su variable de entorno.
- `timestamp()` en la regla produce `marcaTiempoIngreso` (hora de ingreso en IoT), distinta de `marcaTiempo` (hora del evento en el dispositivo). Esa separación permite detectar reloj desfasado y ordenar/deduplicar.
- La regla **solo** enruta eventos; **no** es un consumidor de Shadow y **no** ejecuta el servo.
- **No verificado en consola AWS**: la regla que enruta `rfid/solicitud` a la Lambda de validación (y añade `origenIoT`) no está en el repo.

## 8. Alexa

- Modelo `es-MX` (`aws/alexa/modelo_interaccion/es-MX.json`), invocation name **"chapa inteligente"**.
- Intenciones: `DesbloquearCerrojo`, `ConsultarPuerta`, `ConsultarCerrojo`, `ConsultarModo`, `ConsultarAutocierre`, `ConsultarServo`, `ConsultarTarjeta`, `ConsultarSensores`, más las de sistema (`AMAZON.HelpIntent`, `Stop`, `Cancel`, `Fallback`, `NavigateHomeIntent`).
- Todas las intenciones tienen **ranuras vacías** (`RANURAS_POR_INTENCION`, `chapa-skill-alexa:17-21`): no aceptan parámetros.
- Alcance real: **7 consultas + 1 apertura experimental** del SG90. No cierra, no cambia modo ni autocierre por voz, no vincula por voz (`aws/alexa/LEEME.md`).
- La vinculación usuario↔objeto se hace fuera de la voz (tabla `VinculacionesAlexa`); en la demo se documenta el procedimiento manual.
- Respuestas honestas: "no confirma movimiento físico", "el Reed no tiene lectura reciente", etc.
