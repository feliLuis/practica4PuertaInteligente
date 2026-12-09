# 02 — Firmware ESP32: ESP-NOW, protocolo, cerradura y telemetría

## 1. Reparto de responsabilidades

| Nodo | Archivo de entrada | Sensores/actuadores | Red |
|---|---|---|---|
| Sensores | `esp32_sensores/src/main.cpp` | RC522 (SPI) + Reed (GPIO 27) | ESP-NOW |
| Control | `esp32_control/src/main.cpp` | SG90 (GPIO 13) + consola serie | ESP-NOW + MQTT/TLS (si `telemetria_aws`) |

Pines (definitivos):

- Control: `PIN_SERVO=13`, `ANGULO_BLOQUEO=0`, `ANGULO_DESBLOQUEO=90`, `DESCONEXION_SERVO_MS=700`, serial `115200` (`esp32_control/include/configuracion.h:13-26`).
- Sensores: RC522 `SS=21, SCK=18, MOSI=23, MISO=19, RST=22`; Reed `27`; `REED_CERRADO_ES_BAJO=true`; serial `115200` (`esp32_sensores/include/configuracion.h:16-26`).

## 2. ESP-NOW

- Dos ESP32 se hablan **directamente por radio** usando la MAC del par. No hay IP ni broker.
- Configuración: `ESPNOW_MAC_PAR`, `ESPNOW_CANAL`, `ESPNOW_CIFRADO_HABILITADO` (`configuracion_esp_now.ejemplo.h`). La copia local está en `.gitignore`.
- MACs de esta práctica: control `{0x04,0xB2,0x47,0x84,0x13,0x8C}` y sensores `{0x30,0x76,0xF5,0xE5,0x17,0xE8}`, canal `5`, cifrado `0` en la copia local.
- **WiFi y ESP-NOW comparten radio**: si el AP cambia de canal, ESP-NOW puede fallar. `TelemetriaAWS` intenta fijar/restaurar el canal y reconecta WiFi cada 30 s (`documentacion/estabilidad-firmware.md:25,43-44`).
- `EnlaceEspNow` mantiene una **cola de recepción de 6 tramas** (`EnlaceEspNow.h:9`) y procesa como máximo 6 por ciclo para no bloquear (`estabilidad-firmware.md:21`).
- Se descartan tramas inválidas y de pares no autorizados; se cuentan `tramasInvalidas` y `noAutorizados` (`main.cpp` de ambos nodos, `enlace estado`).

## 3. Protocolo binario v2 (34 bytes)

Definido en `compartido/Protocolo/src/Protocolo.h` y `Protocolo.cpp:139-171`.

| Offset | Bytes | Campo | Notas |
|---|---|---|---|
| 0 | 1 | `version` | debe ser `2` |
| 1 | 1 | `tipo` | ver tabla de tipos |
| 2 | 4 | `idSesion` | u32 little-endian, identifica el arranque |
| 6 | 4 | `secuencia` | u32 LE, por mensaje (ACK también consume) |
| 10 | 1 | `estadoPuerta` | 0 desconocido, 1 abierta, 2 cerrada |
| 11 | 1 | `longitudUID` | 0, 4, 7 o 10 |
| 12 | 10 | `uid[10]` | resto en ceros |
| 22 | 4 | `sesionCorrelacionada` | u32 LE |
| 26 | 4 | `secuenciaCorrelacionada` | u32 LE |
| 30 | 4 | `tiempoActivoMs` | reloj del emisor (no se compara con el receptor) |

Tipos (`Protocolo.h`): `ESTADO_REED=1`, `RFID_PRESENTADO=2`, `LATIDO=3`, `ACK=4`, `SOLICITUD_ESTADO=5`, `RESPUESTA_ESTADO=6`.

Validaciones por tipo (`Protocolo.cpp`):

- `ESTADO_REED`: exige `estadoPuerta != DESCONOCIDO`, sin UID ni correlación.
- `LATIDO`: sin UID ni correlación; puede llevar `estadoPuerta` (posiblemente desconocido).
- `RFID_PRESENTADO`: exige UID de longitud válida; el UID se valida **antes** de copiarlo (`estabilidad-firmware.md:19`).
- `SOLICITUD_ESTADO`: sin UID ni correlación y `estadoPuerta = DESCONOCIDO`.
- `RESPUESTA_ESTADO`: lleva `sesionCorrelacionada` y `secuenciaCorrelacionada` de la solicitud.
- UID: solo se aceptan longitudes `4`, `7`, `10` (`Protocolo.cpp:72-74`).
- `idSesion` y `secuencia` no pueden ser `0`; la secuencia se compara de forma **modular** (admite desbordamiento UINT32_MAX→1).

## 4. Canal confiable (`CanalConfiable`)

No es un protocolo de transporte nuevo: añade **fiabilidad** sobre ESP-NOW.

- Ventana: **4 pendientes**, pero **FIFO con un solo envío en vuelo** (`CanalConfiable.h:7-8`; `estabilidad-firmware.md:70`).
- Hasta **3 intentos** separados por **200 ms**; un mensaje **vence a los 600 ms** desde que se crea, incluido el tiempo en cola (`CanalConfiable.h:7-10`).
- ACK: confirma **entrega al consumidor local**, no autorización ni persistencia en AWS (`estabilidad-firmware.md:70,87`).
- Duplicados: recuerda las últimas **8 secuencias entregadas** y **reconfirma sin reejecutar** el consumidor (`CanalConfiable.h:8`; `estabilidad-firmware.md:70`).
- Secuencia atrasada desconocida / sesión retirada / sin consumidor → **no ACK** (`estabilidad-firmware.md:70`).
- Cambio de sesión del par: cancela pendientes previos para no reproducir solicitudes de otro arranque (`GestorEnlaceControl.cpp:30-42`).
- Diagnóstico por consola: `pendientes`, `entregados`, `duplicados`, `obsoletos`, `rechazadosSinACK`, `canceladosSesion`, `reintentos`, `agotados`, `desbordamientos` (`main.cpp` de ambos nodos).

## 5. Nodo de sensores

### 5.1 Reed (`SensorPuerta.cpp`)

- `pinMode(INPUT_PULLUP)`. `REED_CERRADO_ES_BAJO=true` → `LOW` = cerrada, `HIGH` = abierta.
- Arranca en `DESCONOCIDO`; solo pasa a estado estable tras **100 ms** con la misma lectura (`ANTIRREBOTE_MS`, `SensorPuerta.cpp:32`).
- Cuando cambia, `main.cpp:64-68` envía `ESTADO_REED`. Además envía un **latido cada 1000 ms** (`main.cpp:82-85`).
- Un latido **sin lectura válida** no renueva la vigencia del Reed en el control (`ControladorCerradura.h:18-20`).

### 5.2 RC522 (`LectorRFID.cpp`)

- `PCD_Init()` es bloqueante; se ejecuta al arrancar y en reintentos cada **5000 ms** si el lector no responde (`LectorRFID.cpp:21-30`).
- Comprueba el registro `VersionReg`; `0x00`/`0xFF` se consideran fallo (`LectorRFID.cpp:23-24,43-48`).
- Sondeo cada **50 ms** (`SONDEO_RFID_MS`); reinicio tras fallo cada **5000 ms** (`REINTENTO_RFID_MS`); comprobación de salud cada **1000 ms** (`COMPROBACION_RFID_MS`).
- Solo acepta UID de **4/7/10 bytes**; copia el UID **antes** de `PICC_HaltA()` (`LectorRFID.cpp:66-93`).
- **Suprime repeticiones** del mismo UID durante **1500 ms** (`SUPRESION_REPETICIONES_RFID_MS`, `LectorRFID.cpp:84-86`): una tarjeta apoyada no genera un evento por cada sondeo.
- Al detectar una tarjeta envía `RFID_PRESENTADO` con el UID y el **último estado Reed** (`main.cpp:73-80`).

## 6. Nodo de control

### 6.1 Lista de credenciales (`ListaCredenciales.cpp`)

- Máximo **8** credenciales (`ListaCredenciales.h:20`).
- Solo se aceptan UID de 4/7/10 bytes y **solo acción `DESBLOQUEAR`** (`ListaCredenciales.cpp:13-17`): **una tarjeta no puede bloquear**.
- Credenciales de fábrica (`esp32_control/include/configuracion.h:13-16`): `tarjeta-1` = `{0x39,0x61,0xD7,0x06}`; `llavero-1` = `{0x9C,0x31,0x8B,0x06}`.
- En `esp32dev`/`telemetria_aws` la autorización RFID es **local** (no consulta AWS).

### 6.2 Reglas de la cerradura (`ControladorCerradura.cpp`)

Estados: `estadoCerrojo` (`BLOQUEADO`/`DESBLOQUEADO`, estimado), `estadoPuerta` (`ABIERTA`/`CERRADA`/`DESCONOCIDO`), `modoOperacion` (`MANUAL`/`AUTOMATICO`/`BLOQUEADO`).

Reglas que debes memorizar:

1. **Desbloquear** se rechaza si el modo es `BLOQUEADO` (`:118-119`).
2. **Bloquear** exige **Reed reciente (<3000 ms)** y **puerta cerrada** (`:120-124`). Si no, motivo `datos_sensor_no_disponibles` o `puerta_no_cerrada`.
3. Si el cerrojo ya está en el destino, devuelve `EJECUTADO` con motivo `sin_cambio` y **no mueve** el servo (`:128`).
4. Si no hay función de movimiento o falla el servo → `RECHAZADO` (`:129-130`).
5. Tras mover, `estadoCerrojo` se actualiza porque la **orden** se emitió; el comentario del código insiste en que **no hay sensor de posición del pestillo** (`:132-140`).
6. **Cada presentación RFID** emite un evento `ACCESO`; solo si la orden es nueva emite además `BLOQUEO`/`DESBLOQUEO` (`:160-163`).
7. Vigencia del sensor: si pasan **3000 ms** sin lectura, `estadoPuerta=DESCONOCIDO`, se cancela autocierre y se emite `SENSOR`/`sensor_sin_conexion` (`:52-63`).
8. `estadoPuerta()` devuelve `DESCONOCIDO` si el Reed no está vigente (`:210-212`).

### 6.3 Modos y autocierre

- `MANUAL`: no hay autocierre; las acciones se ejecutan por orden explícita.
- `AUTOMATICO`: si `estadoCerrojo=DESBLOQUEADO` **y** Reed vigente **y** puerta `CERRADA`, arranca/reinicia el temporizador (`:70-82`).
- `BLOQUEADO`: rechaza desbloqueos; es un modo de seguridad.
- El temporizador **no** corre con puerta abierta, sensor inválido, cerrojo ya bloqueado o modo no automático (`:72-75,196-200`).
- Al vencer (`segundosAutocierre`, 5–120 s), **cancela el temporizador primero** y **solicita confirmación de bloqueo** (`:201-205`). Motivo: no reintentar en cada ciclo si falla.
- `GestorEnlaceControl::solicitarBloqueo` envía `SOLICITUD_ESTADO` y espera hasta **750 ms** (`ESPERA_CONFIRMACION_ESTADO_MS`) una `RESPUESTA_ESTADO` correlacionada con **puerta cerrada** (`GestorEnlaceControl.cpp:78-99,139-157`).
- Si llega cerrada y a tiempo → `actualizarPuerta(CERRADA)` + `procesarAccion(BLOQUEAR)`. Si llega abierta, vence o no correlaciona → **no se bloquea** (`:139-167`).

### 6.4 Servo (`ServoCerradura.cpp`)

- `ESP32Servo` a 50 Hz; solo acepta `0` o `90` (`ServoCerradura.cpp:17-19`).
- `attach` bajo demanda; `write` **no confirma** el movimiento físico (`:29`).
- Tras **700 ms** sin movimiento se hace `detach()` para no mantener la señal (`:39-43`, `DESCONEXION_SERVO_MS`).
- En `demo_integral_banco` (`SG90_BANCO=1`) el motivo del evento es `movimiento_ordenado_sin_confirmacion` (`ControladorCerradura.cpp:134-138`).

### 6.5 Consola serie

- `estado`: última orden de cerrojo, `posicionMecanica=no_confirmada`, puerta, modo, autocierre, sensor y temporizador (`main.cpp:110-117`).
- `enlace estado`: heap, MACs, canal, cifrado, contadores de transporte y canal fiable.
- Comandos de simulación (`MODO_SIMULACION=1`): `puerta abierta|cerrada`, `latido`, `desbloqueo`, `bloqueo`, `modo manual|automatico|bloqueado`, `autocierre N`, `uid HEX`.
- **`latido` por sí solo no actualiza el Reed** (`main.cpp:164-167`): hay que usar `puerta abierta/cerrada`.

## 7. Telemetría AWS (`TelemetriaAWS.cpp`)

- Solo se compila si `TELEMETRIA_AWS_HABILITADA=1` (`main.cpp:42-45`).
- Crea **dos colas**: eventos (`CAPACIDAD_EVENTOS=24`) e instantáneas (capacidad **1**, sobrescribible) (`:141-142`).
- Tarea FreeRTOS separada con **6144 bytes** de pila (`:155`), periodo de **50 ms** (`:231`).
- Flujo de conexión: WiFi → SNTP (hora UTC válida ≥ `EPOCA_MINIMA_MS` = 2024-01-01) → MQTT/TLS puerto 8883 (`:333-353`).
- Reintentos: WiFi cada **30 s**; MQTT cada **10 s**; espera de conexión WiFi **8 s** (`:20-23,352-353`).
- **Instantánea** (`observar`): guarda solo lo más reciente; se descarta si tiene más de **1000 ms** (`ESPERA_OBSERVACION_MS`, `:418`). Se publica al cambiar o cada **30 s** (`:421-422`).
- **Eventos** (`registrar`): se encolan; si no hay red se retienen hasta 24. Al llenarse se **descartan los nuevos** y sube el contador (`documentacion/estabilidad-firmware.md:81`).
- **Buzón MQTT**: si el buffer supera **4096 bytes**, se difiere el encolado (presión de memoria) (`:25`; `estabilidad-firmware.md:83`).
- **`idEvento`**: `snprintf` con `"%013" PRIu64 "#%08x%08x%08x%08x"` → **13 dígitos de ms + `#` + 32 hex** (16 bytes de entropía). Longitud final 47 caracteres (`TelemetriaAWS.cpp:35-40`; `TelemetriaAWS.h:81`).
- `marcaTiempo` se toma del reloj UTC del dispositivo; `marcaTiempoIngreso` lo añade la regla IoT.
- **No consume** `update/accepted` ni `update/rejected`. Solo `demo_integral_banco` consume `update/delta` (`estabilidad-firmware.md:35`).
- Un reinicio **pierde** la cola RAM (no hay persistencia en flash) (`estabilidad-firmware.md:81-82`).

## 8. Contenido del reporte Shadow (`ContenidoTelemetriaAWS`)

El `state.reported` incluye: `estadoPuerta`, `estadoCerrojo`, `modoOperacion`, `segundosAutocierre`, `sensoresDisponibles`, `marcaTiempo` (UTC) y, en el banco, `bancoRFID` con `posicionOrdenadaSG90`, `ultimoAlias`, `resultadoAutorizacion`, `marcaTiempoServo`, `activo` y `posicionMecanicaConfirmada` (que **no** se afirma true sin sensor de pestillo).

Para la defensa: **`sensoresDisponibles=true` solo si hay lectura Reed de menos de 3000 ms** (`CONTRATO_DATOS.md`); `sensoresDisponibles=false` **no** significa fallo de WiFi/RFID/servo.
