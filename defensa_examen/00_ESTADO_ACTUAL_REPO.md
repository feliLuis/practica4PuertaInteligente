# 00 — Estado actual del repositorio (mapa de verdad)

> **Regla de estudio:** la fuente de verdad es el código y las plantillas versionadas. Los archivos de despliegue antiguos (`aws/configuracion/desplegado-sanitizado.json`) son **históricos** y no coinciden con el código actual. Todo lo que dependa de la consola AWS se marcará como **(no verificado en consola AWS)**.

## 1. Qué es la práctica

Chapa inteligente con dos ESP32:

- **ESP32 de sensores**: lee un RC522 (RFID) y un Reed (contacto magnético de la puerta) y habla por **ESP-NOW** con el control.
- **ESP32 de control**: recibe por ESP-NOW, decide con una lista local de credenciales, mueve un servo SG90 (bloqueo/desbloqueo), gestiona modo y autocierre, y publica por **MQTT/TLS** a **AWS IoT Core**.
- **Nube**: IoT Core (Thing, políticas, regla, Device Shadow), Lambda (almacenamiento, Alexa, validación de credenciales), DynamoDB (historial, vínculos, credenciales) y Alexa (skill en español).
- **Limitación central**: el **Reed mide la puerta, no el pestillo**. `estadoCerrojo` es una estimación de la última orden PWM; `ejecutado` significa "orden emitida/procesada", no movimiento físico confirmado (`CONTRATO_DATOS.md`, `documentacion/revision-shadow.md:62-66`).

## 2. Entornos de compilación (PlatformIO)

### 2.1 Control — `programas_embebidos/esp32_control/platformio.ini`

| Entorno | Macros | Archivos que compila / entrada | Para qué sirve |
|---|---|---|---|
| `esp32dev` (default) | `MODO_SIMULACION=0`, `MODO_CALIBRACION=0` | `src/main.cpp` + todo `src/` | Firmware real **sin** telemetría AWS (ESP-NOW + servo + consola). |
| `telemetria_aws` | igual que `esp32dev` + `TELEMETRIA_AWS_HABILITADA=1` | `src/main.cpp` + todo `src/` | Firmware real **con** publicación MQTT/Shadow. |
| `simulacion` | `MODO_SIMULACION=1` | `src/main.cpp` | Prueba del controlador sin servo físico. |
| `calibracion` | `MODO_CALIBRACION=1` | `src/main.cpp` | Calibración del servo. |
| `diagnostico_aws` | `TELEMETRIA_AWS_HABILITADA=1`, `DIAGNOSTICO_AWS=1` | `DiagnosticoAWS.cpp`, `TelemetriaAWS.cpp`, `ContenidoTelemetriaAWS.cpp` | Diagnóstico aislado de la conexión AWS. |
| `diagnostico_integracion` | `DIAGNOSTICO_INTEGRACION=1` | `DiagnosticoIntegracion.cpp`, `TelemetriaAWS.cpp`, `ContenidoTelemetriaAWS.cpp` | Integración ESP-NOW + AWS. |
| `demo_integral` | `DIAGNOSTICO_INTEGRACION=1`, `DEMO_INTEGRAL=1` | + `ControladorCerradura.cpp`, `ListaCredenciales.cpp` | Demo con lógica de cerradura **simulada** y RFID validado en la nube. |
| `demo_integral_banco` | `DEMO_INTEGRAL=1`, `SG90_BANCO=1` | + `ServoCerradura.cpp` | Demo de banco con **SG90 real** (apertura experimental). |

- Dependencias: `ESP32Servo@0.13.0`, plataforma `espressif32@7.1.3` (`platformio.ini`).
- `main.cpp` solo se compila en los cuatro primeros entornos; los entornos `diagnostico_*`/`demo_*` usan su propio `setup()/loop()` en `Diagnostico*.cpp` mediante `build_src_filter`.

### 2.2 Sensores — `programas_embebidos/esp32_sensores/platformio.ini`

| Entorno | Macro | Uso |
|---|---|---|
| `esp32dev` | `DIAGNOSTICO_UID=0` | Lectura normal del RC522 (sin volcar el UID completo). |
| `diagnostico` | `DIAGNOSTICO_UID=1` | Muestra el UID leído para identificarlo. |

- Dependencias: `MFRC522@1.4.12`.

## 3. Nombres definitivos (código/plantillas)

| Recurso | Valor | Dónde se lee |
|---|---|---|
| Región | `us-east-2` | `aws/configuracion/configuracion_recursos_aws.h`, `parametros.ejemplo.json`, Lambdas |
| Thing / Client ID | `chapa-inteligente-01` | `configuracion_recursos_aws.h`, `parametros.ejemplo.json` |
| Política IoT | `PoliticaChapaInteligente` | `parametros.ejemplo.json` (plantilla `politica-iot.propuesta.json`) |
| Regla IoT | `ReglaEventosChapa` | `parametros.ejemplo.json`, `regla-iot.propuesta.json` |
| Lambda de historial | `chapa-almacenar-eventos` | `funciones-lambda.propuestas.json`, `regla-iot.propuesta.json` |
| Lambda de Alexa | `chapa-skill-alexa` | `funciones-lambda.propuestas.json` |
| Lambda de RFID | `chapa-validar-credenciales` | `aws/lambda/chapa-validar-credenciales/funcion_lambda.py` |
| Tabla historial | `HistorialChapa` | `tablas-dynamodb.propuestas.json`, `funciones-lambda.propuestas.json` |
| Tabla vínculos Alexa | `VinculacionesAlexa` | `tablas-dynamodb.propuestas.json` |
| Tabla credenciales | `CredencialesChapa` | `chapa-validar-credenciales/funcion_lambda.py:26` |
| Rol de historial | `RolAlmacenarEventosChapa` | `roles-lambda.propuestos.json` |
| Rol de Alexa | `RolSkillAlexaChapa` | `roles-lambda.propuestos.json` |
| Puerto MQTT | `8883` (TLS) | `parametros.ejemplo.json` |
| Objeto de laboratorio | `chapa-inteligente-9000` | `chapa-validar-credenciales/funcion_lambda.py:15` |

### 3.1 Tópicos MQTT

- `chapa/chapa-inteligente-01/eventos` — publica el control, lo consume la regla.
- `chapa/chapa-inteligente-01/rfid/solicitud` — publica el control (demo).
- `chapa/chapa-inteligente-01/rfid/respuesta` — lo publica la Lambda de validación; lo consume el control.
- `$aws/things/chapa-inteligente-01/shadow/update` — reporta `state.reported` (y escribe `desired` desde Alexa).
- `$aws/things/chapa-inteligente-01/shadow/get` — lectura (la política lo permite).
- `$aws/things/chapa-inteligente-01/shadow/update/delta` — lo consume `demo_integral_banco`.
- `.../shadow/{get,update}/accepted` y `/rejected` — la política concede suscripción, pero **el firmware no los procesa** (`documentacion/estabilidad-firmware.md:35`).

> La política de laboratorio con suscripciones (`politica-iot.solo-telemetria.propuesta.json` y la versión completa) **no debe asociarse al dispositivo físico**; es para el entorno aislado (`documentacion/revision-shadow.md:25-27`).

## 4. Hoja de números clave

| Constante | Valor | Referencia |
|---|---|---|
| Versión de protocolo | `2` | `compartido/Protocolo/src/Protocolo.h:6` |
| Tamaño de trama | `34` bytes | `Protocolo.h:8` |
| UID máximo | `10` bytes | `Protocolo.h:7` |
| Longitudes de UID válidas | `4`, `7`, `10` | `Protocolo.cpp:72-74` |
| Paquetes pendientes (canal fiable) | `4` (uno en vuelo, FIFO) | `CanalConfiable.h:7-8` |
| Intentos por mensaje | `3` | `CanalConfiable.h:7` |
| Ventana ACK | `200 ms` | `CanalConfiable.h:8` |
| Vencimiento de envío | `600 ms` (`200×3`) | `CanalConfiable.h:10` |
| Secuencias recientes recordadas | `8` | `CanalConfiable.h:8` |
| Cola de recepción ESP-NOW | `6` tramas | `EnlaceEspNow.h:9` |
| Autocierre por defecto | `10 s` | `include/configuracion.h:18` |
| Autocierre mínimo/máximo | `5 s` / `120 s` | `include/configuracion.h:19-20` |
| Vigencia del sensor Reed | `3000 ms` | `include/configuracion.h:21` |
| Espera de confirmación de estado | `750 ms` | `include/configuracion.h:22` |
| Antirrebote Reed | `100 ms` | `esp32_sensores/include/configuracion.h:20` |
| Latido del sensor | `1000 ms` | `esp32_sensores/include/configuracion.h:21` |
| Supresión de RFID repetido | `1500 ms` | `esp32_sensores/include/configuracion.h:22` |
| Reintento RFID | `5000 ms` | `esp32_sensores/include/configuracion.h:23` |
| Comprobación RFID | `1000 ms` | `esp32_sensores/include/configuracion.h:24` |
| Sondeo RFID | `50 ms` | `esp32_sensores/include/configuracion.h:25` |
| Intervalo de reporte Shadow | `30000 ms` | `TelemetriaAWS.cpp:20` |
| Vigencia de observación | `1000 ms` | `TelemetriaAWS.cpp:21` |
| Reintento WiFi | `30000 ms` | `TelemetriaAWS.cpp:22` |
| Espera de conexión WiFi | `8000 ms` | `TelemetriaAWS.cpp:23` |
| Época mínima (2024-01-01) | `1704067200000` | `TelemetriaAWS.cpp:24` |
| Umbral de buzón MQTT | `4096` bytes | `TelemetriaAWS.cpp:25` |
| Cola de eventos AWS | `24` | `TelemetriaAWS.cpp:26` |
| Pila de la tarea AWS | `6144` bytes | `TelemetriaAWS.cpp:155` |
| Tolerancia de reloj Lambda | `5000 ms` | `chapa-almacenar-eventos/funcion_lambda.py:16`, `chapa-skill-alexa:16` |
| Retención por defecto | `30` días | `funciones-lambda.propuestas.json` |
| Vigencia de orden Alexa | `30000 ms` | `chapa-skill-alexa/funcion_lambda.py:15` |
| Antigüedad máxima de instantánea | `60000 ms` | `chapa-skill-alexa/funcion_lambda.py:14` |
| Máximo de credenciales locales | `8` | `ListaCredenciales.h:20` |

## 5. Inconsistencias que debes saber defender

1. **Canal ESP-NOW**: la copia local `configuracion_esp_now.h` de esta máquina declara canal `5`; la plantilla `.ejemplo.h`, `RecursosAWS::CANAL_ESP_NOW` y `parametros.ejemplo.json` declaran `1`. `DiagnosticoIntegracion.cpp` exige igualdad con `static_assert(ESPNOW_CANAL == RecursosAWS::CANAL_ESP_NOW)`. **Deben coincidir en la configuración local y con el AP**; verificar antes de cargar. (Los `configuracion_esp_now.h` están en `.gitignore`.)
2. **Canalización RFID → Lambda**: la plantilla `regla-iot.propuesta.json` solo enruta el tópico de eventos. El enunciado del contrato dice que otra regla pasa `origenIoT=chapa-inteligente-01` a la Lambda de validación; esa regla **no está en el repo** → **(no verificado en consola AWS)**.
3. **Partición de credenciales**: la Lambda valida contra `chapa-inteligente-9000` aunque el dispositivo es `chapa-inteligente-01` (`CONTRATO_DATOS.md:186-189`). Es una separación deliberada pendiente de alinear.
4. **Tabla `CredencialesChapa`**: la usa la Lambda pero **no aparece** en `tablas-dynamodb.propuestas.json` (solo `HistorialChapa` y `VinculacionesAlexa`).
5. **Despliegue histórico**: `desplegado-sanitizado.json` muestra `ChapaEventosRule`, tópico `/events`, función `chapa-almacenar-evento` y política `chapa-inteligente-01-policy`; **no** son los nombres actuales. No los uses como respuesta.

## 6. Cómo estudiar este paquete

- `01_CONCEPTOS_AWS.md`: servicios y por qué cada uno.
- `02_FIRMWARE_ESP32.md`: ESP-NOW, protocolo, cerradura, telemetría.
- `03_FLUJOS_PUNTA_A_PUNTO.md`: recorridos completos (tarjeta local, tarjeta en nube, voz, voz→delta).
- `04_LIMITACIONES_HONESTAS.md`: qué **no** hace el sistema (defensa).
- `05_BANCO_120_MC_VF.md`, `06_BANCO_DESARROLLO.md`, `07_SIMULACRO_24.md`: práctica de examen.
