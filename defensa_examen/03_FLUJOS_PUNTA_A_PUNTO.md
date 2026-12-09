# 03 — Flujos punta a punta

> Cada flujo indica el origen, el transporte y el punto exacto donde puede perderse información. Los tramos nube se marcan **(no verificado en consola AWS)** cuando dependen del despliegue.

## Flujo A — Tarjeta validada localmente (`esp32dev` / `telemetria_aws`)

1. **RC522** detecta tarjeta y `LectorRFID::leer` acepta UID de 4/7/10 bytes; copia el UID antes de `PICC_HaltA()` (`LectorRFID.cpp:66-93`).
2. Sensores envía `RFID_PRESENTADO` por ESP-NOW con el UID y el último estado Reed (`esp32_sensores/src/main.cpp:73-80`).
3. El control recibe y llama `procesarUID` (`GestorEnlaceControl.cpp:117-125`).
4. `ListaCredenciales::buscar` compara UID y longitud contra `tarjeta-1` / `llavero-1` (`ListaCredenciales.cpp:33-44`).
5. Si coincide → `ejecutarAccion(DESBLOQUEAR)`; si no → `uid_desconocido`.
6. `ejecutarAccion` valida modo (no `BLOQUEADO`), mueve el servo a **90°** y emite `ACCESO` + `DESBLOQUEO` (`ControladorCerradura.cpp:113-143,153-165`).
7. Consola: `[RFID] ... credencial_autorizada` / `uid_desconocido`.
8. **No hay AWS en este flujo.** Es el comportamiento base del firmware.

**Puntos de fallo:** UID fuera de 4/7/10 (se descarta antes de enviar), tarjeta repetida en <1500 ms (suprimida), enlace ESP-NOW caído (sin ACK → reintentos → vencimiento), modo `BLOQUEADO` (rechaza).

## Flujo B — Tarjeta validada en la nube (`demo_integral` / `demo_integral_banco`)

1. Sensores → ESP-NOW `RFID_PRESENTADO` (igual que A).
2. El control **no usa la lista local**: `ControladorCerradura simulador(true, false)` no carga credenciales (`DiagnosticoIntegracion.cpp:51`).
3. `consultarTarjeta` compara el UID con `TARJETA_LAB_1`/`TARJETA_LAB_2` de `tarjetas_laboratorio.local.h` y obtiene el alias `tarjeta-1`/`tarjeta-2` (`DiagnosticoIntegracion.cpp:241-250`).
   - Sin coincidencia → `credencial_desconocida` (no se consulta la nube).
   - Ya hay una consulta pendiente → `consulta_ocupada`.
4. Si hay alias, genera `idSolicitud = esp_random()` y `telemetria.solicitarRFID(id, alias)` (cola de 1) (`:255-261`).
5. `TelemetriaAWS` publica en `chapa/chapa-inteligente-01/rfid/solicitud`:
   ```json
   {"idSolicitud":123456789,"idCredencial":"tarjeta-1"}
   ```
   (`TelemetriaAWS.cpp:410-415`). Se descarta si la solicitud tiene más de **4000 ms** o no hay MQTT.
6. Una **regla IoT** (no versionada en el repo) añade `origenIoT=chapa-inteligente-01` e invoca `chapa-validar-credenciales` **(no verificado en consola AWS)**.
7. La Lambda exige exactamente `{idCredencial, idSolicitud, origenIoT}`, `origenIoT == "chapa-inteligente-01"` e `idSolicitud` entero 0..2³²−1 (`chapa-validar-credenciales/funcion_lambda.py:82-88`).
8. Busca en `CredencialesChapa` la clave `{nombreObjeto: "chapa-inteligente-9000", idCredencial: alias}` con lectura consistente (`:44-47`). Ojo: **partición de laboratorio distinta del Thing**.
9. Motivos: `credencial_activa` (autoriza), `credencial_revocada`, `credencial_inexistente`, `credencial_vencida`, `permiso_denegado`, `servicio_no_disponible`, `error_conexion`, `credencial_no_ficticia`, `solicitud_invalida`, `registro_invalido`.
10. Publica en `chapa/chapa-inteligente-01/rfid/respuesta` el payload ASCII:
    `"<idSolicitud> <motivo>"` con **QoS 1** (`:90-92`).
11. El control recibe la respuesta, valida que el `idSolicitud` coincida y que no hayan pasado más de **16 s** (`PLAZO_RFID_MS`, `DiagnosticoIntegracion.cpp:211-218`).
12. Si `motivo == "credencial_activa"` → `procesarAccion(DESBLOQUEAR, Origen::RFID)`; si el cerrojo ya estaba desbloqueado (`sin_cambio`) igualmente se emite la orden de 90° al SG90 de banco (`:227-237`).
13. Se registra el evento `ACCESO` con alias y resultado; en banco también `SOLICITUD`/`orden_sg90_90_emitida`.
14. Si vence el plazo sin respuesta → `tiempo_agotado` (`:436-439`).

**Puntos de fallo:** regla no desplegada, tabla `CredencialesChapa` inexistente, partición equivocada, `origenIoT` ausente, MQTT caído, respuesta con otro `idSolicitud`, respuesta después de 16 s.

## Flujo C — Lectura de puerta y autocierre

1. Reed con `INPUT_PULLUP`; `LOW` = cerrada (`REED_CERRADO_ES_BAJO=true`).
2. `SensorPuerta::actualizar` exige **100 ms** estable para aceptar el cambio (`SensorPuerta.cpp:32`).
3. Sensores envía `ESTADO_REED` al cambiar y **latido cada 1000 ms** (`esp32_sensores/src/main.cpp:64-68,82-85`).
4. Control: `actualizarPuerta` renueva la vigencia del Reed y emite `SENSOR` al recuperar y `PUERTA` al cambiar (`ControladorCerradura.cpp:84-99`).
5. Si no llega lectura en **3000 ms**: `estadoPuerta=DESCONOCIDO`, se cancela autocierre y se emite `SENSOR=false/sensor_sin_conexion` (`:52-63`).
6. **Autocierre**: si modo `AUTOMATICO`, cerrojo `DESBLOQUEADO`, Reed vigente y puerta `CERRADA` → arranca temporizador de `segundosAutocierre` (por defecto 10 s) (`:70-82`).
7. Al vencer, `actualizar()` cancela el temporizador y solicita bloqueo (`:201-205`).
8. `GestorEnlaceControl::solicitarBloqueo` envía `SOLICITUD_ESTADO` y espera **750 ms** una `RESPUESTA_ESTADO` correlacionada (`GestorEnlaceControl.cpp:78-99`).
9. Solo si la respuesta llega a tiempo y dice `CERRADA` → `actualizarPuerta(CERRADA)` + `procesarAccion(BLOQUEAR)` (`:139-157`). Si dice `ABIERTA`, vence o no correlaciona → **no bloquea**.
10. El servo va a **0°**; **la posición física no se confirma**.

**Por qué se pide confirmación:** entre el momento en que el control cree que la puerta está cerrada y el instante del bloqueo, alguien pudo abrirla. El Reed es la única medida; no hay sensor de pestillo.

## Flujo D — Telemetría a Device Shadow

1. `main.cpp` llama `telemetriaAWS.observar({estadoPuerta, estadoCerrojo, modo, segundosAutocierre})` en cada `loop()` (`esp32_control/src/main.cpp:245-248`).
2. La instantánea es **sobrescribible** (capacidad 1) y solo se considera vigente **1000 ms** (`TelemetriaAWS.cpp:141-142,418`).
3. Se publica `state.reported` cuando cambia o cada **30 s** (`:421-422`) en `$aws/things/chapa-inteligente-01/shadow/update`.
4. Antes de publicar se exige hora UTC válida (≥ 2024-01-01) (`:24`).
5. `update/accepted` **no se procesa**; el firmware no sabe si Shadow aceptó (`documentacion/estabilidad-firmware.md:35`).
6. Alexa y el consumidor virtual leen ese `reported`; el delta lo usa solo `demo_integral_banco`.

## Flujo E — Evento a historial (regla + Lambda + DynamoDB)

1. `ControladorCerradura::emitir` crea un `Evento` y lo entrega a `TelemetriaAWS::registrar` (`esp32_control/src/main.cpp:93-108`).
2. Se encola en RAM (24) y se publica en `chapa/chapa-inteligente-01/eventos` con **QoS 1**.
3. La regla `ReglaEventosChapa` selecciona campos y añade `topic(2) AS nombreObjeto` y `timestamp() AS marcaTiempoIngreso` (`regla-iot.propuesta.json`).
4. Invoca `chapa-almacenar-eventos` (invocación síncrona configurada en la plantilla) **(no verificado en consola AWS)**.
5. La Lambda valida contrato y **deduplica**: `ConditionExpression="attribute_not_exists(claveEvento)"` (`funcion_lambda.py:129`). Duplicado → 200 con `"duplicado": true`.
6. Calcula `claveEvento = "<marcaTiempoISO>#<32hex>"` y `caducidad = marcaTiempoIngreso/1000 + 30 días` (`:100-123`).
7. Inserta en `HistorialChapa` (PK `nombreObjeto`, SK `claveEvento`). El TTL es diferido, no inmediato.
8. Si la escritura falla por otro motivo, **relanza** para que Lambda reintente (`:130-133`).

**Por qué deduplicar:** QoS 1 puede duplicar; la regla/Lambda pueden reintentar. `idEvento` es único por evento (ms + 16 bytes aleatorios). `attribute_not_exists` hace la escritura idempotente **mientras la fila exista**.

## Flujo F — Voz: consulta y apertura experimental

1. Usuario: "Alexa, abre la chapa" (invocation name **"chapa inteligente"**).
2. Alexa invoca `chapa-skill-alexa` con `requestId`, `intent.name` y `context.System.user.userId`.
3. La Lambda identifica al usuario, comprueba `ALEXA_USUARIO_AUTORIZADO` (si está definido) y busca el vínculo en `VinculacionesAlexa` (`chapa-skill-alexa:280-292`).
4. Para consultas: lee el Shadow y responde según `reported`, exigiendo antigüedad ≤ **60 s** (`ANTIGUEDAD_MAXIMA_INSTANTANEA_MS`) (`:134-137`).
   - `ConsultarPuerta`: exige `sensoresDisponibles=true` y puerta `abierta/cerrada`; si no, lo dice.
   - `ConsultarCerrojo`: dice "última orden reportada", **no** posición física; añade si hay orden pendiente/vencida.
   - `ConsultarServo`: informa `posicionOrdenadaSG90` (0/90), **sin** confirmación mecánica.
   - `ConsultarTarjeta`, `ConsultarSensores`: leen `bancoRFID`/`sensoresDisponibles`.
5. Para apertura (`DesbloquearCerrojo`):
   - Exige instantánea vigente, `bancoRFID.activo=true`, modo distinto de `bloqueado`.
   - Si ya hay orden de 90°, no repite.
   - Si `requestId` ya fue usada, no duplica.
   - Escribe `desired.orden = {id: requestId, accion: "desbloquear", venceEn: ahora + 30000}` con `version` leída (concurrencia optimista) (`:224-246,119-131`).
   - Si hay `ConflictException`, pide reintentar.
6. IoT Core calcula el **delta** y publica en `.../shadow/update/delta`.
7. `demo_integral_banco` consume el delta (`TelemetriaAWS::procesarDelta` → cola de órdenes):
   - Ignora ids repetidos (`ultimoIdVoz`).
   - Si `venceEn <= ahora` → descarta, limpia la orden y registra "vencida" (`DiagnosticoIntegracion.cpp:172-180`).
   - Si no, `procesarAccion(DESBLOQUEAR, Origen::VOZ)`; si `sin_cambio`, igualmente ordena 90° al SG90 de banco (`:181-187`).
   - Emite evento `origen=voz`, limpia `desired` con la versión y reporta `bancoRFID` (`:186-189`).
8. Alexa puede volver a consultar `ConsultarServo`/`ConsultarCerrojo` para ver el resultado reportado. **Nunca** se afirma movimiento físico.

**Alcance real de voz:** 7 consultas + 1 apertura experimental. **No** cierra, no cambia modo/autocierre, no vincula por voz (`aws/alexa/LEEME.md`).

## Flujo G — Vinculación Alexa (fuera de la voz)

- La tabla `VinculacionesAlexa` mapea `idUsuario` → `nombreObjeto`.
- La Lambda solo atiende si el usuario tiene vínculo al objeto configurado (`:64-67`).
- En la demo la vinculación es un procedimiento manual/documentado; no hay intención de voz para crear el vínculo.
- **No verificado en consola AWS**: contenido real de la tabla y `ALEXA_USUARIO_AUTORIZADO`.

## Resumen de transportes y garantías

| Tramo | Transporte | Garantía | Puede perderse |
|---|---|---|---|
| Sensores → control | ESP-NOW + `CanalConfiable` | Reintentos 3×200 ms, vence 600 ms, ACK local | Sí, si vence o se llena la cola |
| Control → IoT Core | MQTT/TLS QoS 1 | Al menos una vez | Sí, sin WiFi/MQTT; cola RAM limitada |
| IoT Core → Lambda | Regla IoT | Según invocación (síncrona en plantilla) | Sí, si Lambda agota reintentos y no hay DLQ |
| Lambda → DynamoDB | AWS SDK | Reintentos + escritura condicional | Duplicados evitados; no es 100 % |
| Shadow | MQTT retained | Último estado | No reconstruye historial |
| Alexa → Shadow | API IoT Data | Concurrencia optimista (`version`) | Conflicto → reintentar |
