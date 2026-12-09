# Informe de estado del firmware

Inspección del árbol de trabajo presente. Las rutas que aparecen como antiguas en el historial de Git están eliminadas en este árbol; las carpetas nuevas aparecen como no rastreadas. No se copiaron contraseñas, UIDs, certificados ni claves. Cuando se indica que existe una configuración privada, solo se informa su ruta y función.

## 1. Estructura del repositorio

### Árbol actual (hasta tres niveles)

```text
.
├── aws/
│   ├── alexa/modelo_interaccion/
│   ├── configuracion/
│   ├── dispositivo_virtual/
│   └── lambda/
│       ├── chapa-almacenar-eventos/
│       ├── chapa-skill-alexa/
│       └── chapa-validar-credenciales/
├── compartido/Protocolo/src/
├── defensa_examen/
├── documentacion/
├── evidencias/
├── programas_embebidos/
│   ├── esp32_control/{include,src,.vscode}/
│   └── esp32_sensores/{include,src,.vscode}/
├── pruebas/
│   ├── dobles/driver/
│   └── (pruebas C++ y Python)
├── .clang-format
├── .gitattributes
├── .gitignore
├── CONTRATO_DATOS.md
├── INFORME_ESTADO_FIRMWARE.md
└── LEEME.md
```

`.pio/` contiene salidas de compilación/herramientas y no es fuente vigente. La guía actual también identifica `programas_embebidos/`, `compartido/` y `pruebas/` como las rutas de trabajo: [LEEME.md:7](LEEME.md#L7).

### Vigencia y duplicados

| Ruta/área | Estado en el árbol actual |
|---|---|
| `programas_embebidos/` | Firmware vigente: ESP32 control y ESP32 sensores. |
| `firmware/` | Ruta antigua eliminada en el árbol de trabajo; sus archivos figuran como eliminados respecto de la revisión Git de base. |
| `pruebas/` | Suite vigente, con las pruebas nuevas en español. |
| `tests/` | Carpeta antigua eliminada; no es una segunda suite activa. |
| `compartido/Protocolo/` | Biblioteca compartida vigente. |
| `shared/Protocol/` | Ruta antigua eliminada; no hay dos implementaciones activas. |
| `aws/configuracion/` | Configuración/plantillas vigente. |
| `aws/config/` | Ruta antigua eliminada. |
| Lambdas | Implementaciones actuales distintas: almacenamiento de eventos, Alexa y validación de credenciales. La antigua Lambda singular `chapa-almacenar-evento/lambda_function.py` y el antiguo `lambda_function.py` de Alexa no están en el árbol actual; la implementación actual se llama `funcion_lambda.py`. Hay `__pycache__` residuales, que no son código fuente ni despliegues. |

El estado Git observado ya contenía esas eliminaciones y las nuevas rutas sin rastrear antes de crear este informe. También está eliminada del árbol de trabajo la antigua `README.md`; `LEEME.md` es la guía raíz presente.

### `platformio.ini` completo: control

Fuente: [platformio.ini de control](programas_embebidos/esp32_control/platformio.ini#L1).

```ini
[platformio]
default_envs = esp32dev

[env]
platform = espressif32@7.1.3
platform_packages =
  platformio/framework-arduinoespressif32@4.20017.260907
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_extra_dirs = ../../compartido
lib_deps =
  madhephaestus/ESP32Servo@0.13.0

[env:esp32dev]
build_flags = -DMODO_SIMULACION=0 -DMODO_CALIBRACION=0

[env:telemetria_aws]
build_flags = -DMODO_SIMULACION=0 -DMODO_CALIBRACION=0 -DTELEMETRIA_AWS_HABILITADA=1

[env:simulacion]
build_flags = -DMODO_SIMULACION=1 -DMODO_CALIBRACION=0

[env:calibracion]
build_flags = -DMODO_SIMULACION=0 -DMODO_CALIBRACION=1

[env:diagnostico_aws]
lib_deps =
build_flags = -DTELEMETRIA_AWS_HABILITADA=1 -DDIAGNOSTICO_AWS=1
build_src_filter =
  -<*>
  +<DiagnosticoAWS.cpp>
  +<TelemetriaAWS.cpp>
  +<ContenidoTelemetriaAWS.cpp>

[env:diagnostico_integracion]
lib_deps =
build_flags = -DTELEMETRIA_AWS_HABILITADA=1 -DDIAGNOSTICO_INTEGRACION=1
build_src_filter =
  -<*>
  +<DiagnosticoIntegracion.cpp>
  +<TelemetriaAWS.cpp>
  +<ContenidoTelemetriaAWS.cpp>

[env:demo_integral]
extends = env:diagnostico_integracion
build_flags = ${env:diagnostico_integracion.build_flags} -DDEMO_INTEGRAL=1
build_src_filter =
  ${env:diagnostico_integracion.build_src_filter}
  +<ControladorCerradura.cpp>
  +<ListaCredenciales.cpp>

[env:demo_integral_banco]
extends = env:demo_integral
lib_deps =
  ${env.lib_deps}
build_flags = ${env:demo_integral.build_flags} -DSG90_BANCO=1
build_src_filter =
  ${env:demo_integral.build_src_filter}
  +<ServoCerradura.cpp>
```

### `platformio.ini` completo: sensores

Fuente: [platformio.ini de sensores](programas_embebidos/esp32_sensores/platformio.ini#L1).

```ini
[platformio]
default_envs = esp32dev

[env]
platform = espressif32@7.1.3
platform_packages =
  platformio/framework-arduinoespressif32@4.20017.260907
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_extra_dirs = ../../compartido
lib_deps =
  miguelbalboa/MFRC522@1.4.12

[env:esp32dev]
build_flags = -DDIAGNOSTICO_UID=0

[env:diagnostico]
build_flags = -DDIAGNOSTICO_UID=1
```

Los dos proyectos comparten `espressif32@7.1.3`, el paquete Arduino fijado `4.20017.260907`, `board=esp32dev` y monitor serie a 115200. El control normal seleccionable por defecto es `esp32dev`, sin AWS; `telemetria_aws` es el firmware de control normal con publicador AWS. La guía vigente designa `demo_integral_banco` como la imagen a cargar para la demostración integrada con AWS, voz y SG90 de banco; `DiagnosticoIntegracion.cpp`, no `main.cpp`, proporciona su `setup()/loop()`. El firmware de sensores final es `esp32dev`; `diagnostico` muestra UID por serie. Referencia de entornos: [LEEME.md:62](LEEME.md#L62).

## 2. ESP32 de control

### Pines

El control configura GPIO13 como señal del servo, ángulos de orden de 0°/90°, y usa UART0 para serie (GPIO1 TX/GPIO3 RX, por defecto en ESP32 DevKit). El baud es 115200. No hay otros GPIO declarados por la aplicación del control: [configuracion.h:13](programas_embebidos/esp32_control/include/configuracion.h#L13), [main.cpp:200](programas_embebidos/esp32_control/src/main.cpp#L200).

Por tanto, el código no reserva pines para LED/buzzer aparte del GPIO13 del servo. Para un ESP32 clásico DevKit, los GPIO sin uso de aplicación son 0, 2, 4, 5, 12, 14–19, 21–23, 25–27 y 32–39; 34–39 son solo entrada. GPIO1/3 se usan por la consola serie y GPIO6–11 pertenecen a flash; evitar además 0/2/5/12/15 por funciones de strap/arranque. Candidatos más razonables para salidas simples, previa comprobación de la placa y cableado: 25, 26, 27, 32 o 33. GPIO13 no está libre. La lista es una guía para ese board, no una medición de disponibilidad física.

### Orden de `setup()` y `loop()`

- `setup()`: inicia serie; registra callback de eventos; configura callback del movimiento PWM y arranca el servo; inicia ESP-NOW/enlace de control, que pide inmediatamente el estado inicial del Reed; imprime estado del enlace; si se compiló `telemetria_aws`, inicia telemetría solo si ESP-NOW quedó listo. Ver [main.cpp:200](programas_embebidos/esp32_control/src/main.cpp#L200) y [GestorEnlaceControl.cpp:11](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L11).
- El estado inicial del Reed determina la primera orden: cerrada → orden de bloqueo; abierta → orden de desbloqueo. Es una orden estimada, sin realimentación mecánica: [GestorEnlaceControl.cpp:53](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L53).
- `loop()`: procesa hasta 64 caracteres serie por iteración; actualiza enlace/canal fiable y controlador (incluye temporizadores); actualiza el servo; si AWS está habilitado, entrega instantánea a telemetría. No contiene `delay()` ni espera explícita: [main.cpp:229](programas_embebidos/esp32_control/src/main.cpp#L229).
- El procesamiento de ESP-NOW se desacopla de callbacks: estos encolan tramas y `actualizar()` las procesa. Telemetría corre además en una tarea FreeRTOS con ciclo de 50 ms: [EnlaceEspNow.cpp:87](compartido/Protocolo/src/EnlaceEspNow.cpp#L87), [TelemetriaAWS.cpp:224](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L224).
- No es totalmente libre de bloqueos: llamadas serie pueden esperar si se llena el buffer; la librería del servo/Arduino y las operaciones de red tienen su propio coste. En sensores, `PCD_Init()` del RC522 es explícitamente bloqueante; el `loop()` normal del control no hace una espera deliberada.

### API pública completa de `ControladorCerradura`

Fuente: [ControladorCerradura.h](programas_embebidos/esp32_control/include/ControladorCerradura.h#L7).

```cpp
ControladorCerradura(bool simulado = false, bool cargarCredencialesLocales = true);
void alOcurrirEvento(std::function<void(const Evento&)>);
void alMover(std::function<bool(Accion)>);
void alSolicitarBloqueo(std::function<void(Origen)>);
void actualizar();
void establecerConfirmacionBloqueo(bool pendiente);
bool actualizarPuerta(Protocolo::EstadoPuerta, Origen = Origen::BORDE);
bool recibirLatido(Protocolo::EstadoPuerta = Protocolo::EstadoPuerta::DESCONOCIDO,
                   Origen = Origen::BORDE);
void invalidarSensor(Origen = Origen::BORDE);
Resultado procesarAccion(Accion, Origen);
Resultado procesarUID(const uint8_t*, uint8_t, Origen = Origen::RFID);
Resultado establecerModo(ModoOperacion, Origen);
Resultado establecerAutocierre(uint32_t segundos, Origen);
EstadoCerrojo estadoCerrojo() const;
ModoOperacion modoOperacion() const;
Protocolo::EstadoPuerta estadoPuerta() const;
uint32_t segundosAutocierre() const;
bool sensorVigente() const;
bool autocierrePendiente() const;
```

Los callbacks públicos son `alOcurrirEvento`, `alMover` y `alSolicitarBloqueo`. El callback `alOcurrirEvento` se registra en `setup()` con `controlador.alOcurrirEvento(alOcurrirEvento)`; la función publica evento a AWS cuando aplica y lo presenta por serie: [main.cpp:202](programas_embebidos/esp32_control/src/main.cpp#L202). `alMover` devuelve si se emitió la orden, no confirma posición física.

### Enums, `Evento` y motivos

Declaraciones: [Tipos.h:6](programas_embebidos/esp32_control/include/Tipos.h#L6).

| Enum | Valores permitidos |
|---|---|
| `Origen` | `VOZ`, `RFID`, `BORDE`, `NUBE`, `DIAGNOSTICO` |
| `EstadoCerrojo` | `DESCONOCIDO`, `BLOQUEADO`, `DESBLOQUEADO` |
| `ModoOperacion` | `MANUAL`, `AUTOMATICO`, `BLOQUEADO` |
| `Accion` | `BLOQUEAR`, `DESBLOQUEAR` |
| `TipoEvento` | `ACCESO`, `DESBLOQUEO`, `BLOQUEO`, `PUERTA`, `SENSOR`, `MODO`, `AUTOCIERRE`, `SOLICITUD` |
| `ResultadoEvento` | `EJECUTADO`, `RECHAZADO` |
| `Protocolo::EstadoPuerta` | `DESCONOCIDO`, `ABIERTA`, `CERRADA` |

`Evento` contiene `origen`, `tipo`, `resultado`, `motivo[48]`, `estadoPuerta`, `estadoCerrojo`, `modoOperacion`, `idCredencial[24]`, `secuencia` y `simulado`. La secuencia solo es local al arranque y el identificador de credencial es alias, nunca UID crudo: [Tipos.h:52](programas_embebidos/esp32_control/include/Tipos.h#L52).

`motivo` es texto, no un enum cerrado ni una lista blanca de la Lambda: se permite cualquier cadena de hasta 64 caracteres. Códigos emitidos por el controlador incluyen `sensor_sin_conexion`, `temporizador_autocierre_iniciado`, `sensor_conectado`, `puerta_abierta`, `puerta_cerrada`, `sesion_sensor_cambiada`, `accion_invalida`, `modo_bloqueado`, `datos_sensor_no_disponibles`, `puerta_no_cerrada`, `sin_cambio`, `fallo_orden_servo`, `movimiento_ordenado_sin_confirmacion`, `movimiento_simulado`, `orden_pwm_emitida`, `uid_desconocido`, `credencial_autorizada`, `modo_invalido`, `modo_actualizado`, `autocierre_fuera_de_rango`, `autocierre_actualizado` y `confirmacion_bloqueo_no_disponible`: [ControladorCerradura.cpp:62](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L62).

### Temporizador de autocierre

- Valor inicial 10 s; se aceptan 5–120 s inclusive: [configuracion.h:16](programas_embebidos/esp32_control/include/configuracion.h#L16).
- Arranca solo con modo `AUTOMATICO`, cerrojo estimado `DESBLOQUEADO`, Reed vigente y puerta `CERRADA`, y sin confirmación de bloqueo pendiente: [ControladorCerradura.cpp:70](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L70).
- Una nueva lectura cerrada inicia el temporizador si no estaba activo. Repetir la misma lectura cerrada/latido no lo reinicia. Cambiar el intervalo válido reinicia el temporizador si se mantienen las condiciones (`evaluarAutocierre(true)`).
- Al abrirse la puerta se cancela. Si luego se vuelve a cerrar, comienza un intervalo completo nuevo; no retoma el tiempo anterior. También se cancela al perder vigencia del Reed, cambiar a modo manual/bloqueado o dejar de cumplirse cualquier condición.
- Al vencer, el controlador cancela su temporizador y solicita bloqueo al gestor; no ordena bloqueo directamente. El gestor solicita estado Reed correlacionado y solo bloquea si recibe puerta cerrada dentro de 750 ms. Si la puerta abre o la confirmación vence, cancela; no reintenta cada ciclo: [ControladorCerradura.cpp:193](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L193), [GestorEnlaceControl.cpp:78](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L78), [GestorEnlaceControl.cpp:159](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L159).
- Vigencia Reed: estrictamente menos de 3000 ms desde señal con lectura válida; un latido `DESCONOCIDO` no renueva vigencia. Espera de confirmación: 750 ms: [configuracion.h:21](programas_embebidos/esp32_control/include/configuracion.h#L21), [configuracion.h:25](programas_embebidos/esp32_control/include/configuracion.h#L25).

### Autorización RFID por entorno

- `esp32dev` y `telemetria_aws`: lista local cargada por defecto por el constructor; la configuración compila dos identificadores de credenciales locales y sus alias. Se consulta `ListaCredenciales::buscar()` al procesar el UID. AWS en `telemetria_aws` publica telemetría; no decide el acceso: [ControladorCerradura.cpp:8](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L8), [ControladorCerradura.cpp:153](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L153), [configuracion.h:6](programas_embebidos/esp32_control/include/configuracion.h#L6).
- `demo_integral` y `demo_integral_banco`: el firmware de demo mapea primero UID leído a alias `tarjeta-1`/`tarjeta-2` usando archivo local de laboratorio privado; luego solicita autorización por MQTT a la Lambda y espera respuesta correlacionada. Una tarjeta no mapeada o solicitud ocupada se rechaza; respuesta no autorizada, inválida o vencida no habilita movimiento. Plazo extremo de respuesta: 16 s; la solicitud encolada se envía solo si tiene menos de 4 s: [DiagnosticoIntegracion.cpp:56](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L56), [DiagnosticoIntegracion.cpp:239](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L239), [DiagnosticoIntegracion.cpp:406](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L406).
- `simulacion` y `calibracion` son entornos de consola/calibración, no flujos de autorización física.

## 3. ESP32 de sensores

Pines: RC522 SS/CS 21, SCK 18, MOSI 23, MISO 19, RST 22; Reed GPIO27 como `INPUT_PULLUP`, LOW = puerta cerrada: [configuracion.h de sensores:10](programas_embebidos/esp32_sensores/include/configuracion.h#L10), [SensorPuerta.cpp:10](programas_embebidos/esp32_sensores/src/SensorPuerta.cpp#L10).

`setup()`: serie 115200; inicia enlace ESP-NOW; inicializa RC522/SPI; inicializa Reed y fija el primer latido. `PCD_Init()` es bloqueante al inicio y cada reintento; reintenta RC522 cada 5000 ms, comprueba respuesta cada 1000 ms, sondea tarjeta cada 50 ms y suprime una tarjeta repetida durante 1500 ms: [main.cpp de sensores:50](programas_embebidos/esp32_sensores/src/main.cpp#L50), [LectorRFID.cpp:12](programas_embebidos/esp32_sensores/src/LectorRFID.cpp#L12), [configuracion.h de sensores:19](programas_embebidos/esp32_sensores/include/configuracion.h#L19).

`loop()`: actualiza enlace; lee el Reed y aplica antirrebote de 100 ms, enviando al cambiar; sondea RFID y envía UID completo solo por ESP-NOW hacia el control; emite latido con estado actual cada 1000 ms; acepta el comando serie `enlace estado`. No hay `delay()` en este `loop()`: [main.cpp de sensores:62](programas_embebidos/esp32_sensores/src/main.cpp#L62).

Mensajes de aplicación enviados: `ESTADO_REED` al cambiar Reed, `RFID_PRESENTADO` al detectar tarjeta y `LATIDO` cada segundo. Responde `SOLICITUD_ESTADO` con `RESPUESTA_ESTADO` (no es un envío periódico). El canal fiable encapsula estos mensajes con ACK/reintentos: [GestorEnlaceSensores.cpp:17](programas_embebidos/esp32_sensores/src/GestorEnlaceSensores.cpp#L17), [GestorEnlaceSensores.cpp:36](programas_embebidos/esp32_sensores/src/GestorEnlaceSensores.cpp#L36).

## 4. ESP-NOW y WiFi

### Canal

Ambos ESP32 configuran `WIFI_STA`, desactivan ahorro de energía y fijan el canal configurado con `esp_wifi_set_channel()` antes de inicializar ESP-NOW; el peer se registra en ese mismo canal: [EnlaceEspNow.cpp:20](compartido/Protocolo/src/EnlaceEspNow.cpp#L20), [EnlaceEspNow.cpp:33](compartido/Protocolo/src/EnlaceEspNow.cpp#L33).

Las cabeceras privadas locales de ambos nodos indican canal 5 y la configuración local de recursos AWS también canal 5; las plantillas públicas de ejemplo indican canal 1. `DiagnosticoIntegracion.cpp` exige igualdad de canal ESP-NOW y AWS en compilación. La conexión AWS usa canal y BSSID configurados; una vez conectada comprueba `WiFi.channel()`. Si el AP se asocia en otro canal, desconecta WiFi y restaura el canal ESP-NOW. No descubre/corrige automáticamente el canal del AP: el AP debe configurarse en el canal esperado (1–13 para AWS). Referencias solo al valor del canal, sin leer parámetros vecinos: [configuración ESP-NOW local de control:5](programas_embebidos/esp32_control/include/configuracion_esp_now.h#L5), [configuración local sensores:5](programas_embebidos/esp32_sensores/include/configuracion_esp_now.h#L5), [recursos AWS local:12](programas_embebidos/esp32_control/include/configuracion_recursos_aws.local.h#L12), [estático de integración:33](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L33).

### SSID, contraseña y conexión

SSID y contraseña se definen como constantes de `ConfiguracionAWS` en la cabecera privada `programas_embebidos/esp32_control/include/configuracion_telemetria_aws.h`; la plantilla es `configuracion_telemetria_aws.ejemplo.h`. El código usa `ConfiguracionAWS::SSID_WIFI` y `CLAVE_WIFI` en `WiFi.begin()`, junto con canal y BSSID. No se copia aquí ningún valor. La guía indica que `secretos.h` no es la fuente usada por el publicador: [guía AWS:68](aws/configuracion/LEEME.md#L68), [guía AWS:69](aws/configuracion/LEEME.md#L69), [TelemetriaAWS.cpp:13](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L13).

No se usa `Preferences`, API NVS, ni `WiFiManager`; la búsqueda en el código actual no encontró llamadas a esos mecanismos. La tarea configura `WiFi.persistent(false)` y `WiFi.setAutoReconnect(false)`. `wifiListo()` inicia conexión explícita con `WiFi.begin(SSID, clave, canal, BSSID)`, da 8 s a un intento y espacia nuevos intentos 30 s. Si ya está conectado, exige que el canal efectivo sea el fijado: [TelemetriaAWS.cpp:224](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L224), [TelemetriaAWS.cpp:235](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L235), [TelemetriaAWS.cpp:267](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L267).

## 5. Telemetría AWS (`TelemetriaAWS`)

### API pública y conexiones

Fuente: [TelemetriaAWS.h:9](programas_embebidos/esp32_control/include/TelemetriaAWS.h#L9).

```cpp
bool iniciar(uint8_t canalEspNow);
void registrar(const Evento&, uint32_t segundosAutocierre);
void observar(const ContenidoAWS::Instantanea&);
bool solicitarRFID(uint32_t id, const char* alias);  // DEMO_INTEGRAL
bool recibirRFID(RespuestaRFID&);                    // DEMO_INTEGRAL
bool recibirOrden(OrdenDelta&);                      // DEMO_INTEGRAL
bool limpiarOrden(int64_t version);                  // DEMO_INTEGRAL
```

No hay getter público para saber si WiFi o MQTT están conectados. `wifiListo()` es privado; MQTT tiene el `std::atomic<bool> conectado_` privado. La cola de eventos tiene capacidad 24; el trabajo de red corre en tarea FreeRTOS. La API solo confirma encolado/admisión, no aceptación de Shadow. `iniciar()` valida configuración, crea colas y tarea: [TelemetriaAWS.h:35](programas_embebidos/esp32_control/include/TelemetriaAWS.h#L35), [TelemetriaAWS.cpp:111](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L111).

La tarea revisa estado/red cada 50 ms; `observar()` limita las instantáneas nuevas a una cada 100 ms. `reported` se encola cuando cambia la instantánea, al reconectar MQTT o cada 30 s; la lectura de evento sintética también tiene intervalo de 30 s. Son admisiones al buzón MQTT, no confirmaciones del Shadow: [TelemetriaAWS.cpp:17](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L17), [TelemetriaAWS.cpp:216](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L216), [TelemetriaAWS.cpp:368](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L368).

### Delta del Shadow

`procesarDelta()` existe solo bajo `#ifdef DEMO_INTEGRAL`. Busca `state.orden`, extrae `id`, `accion`, `venceEn` y `version`; solo encola la acción `desbloquear`. La cola tiene capacidad dos. El callback MQTT suscribe a `update/delta` y recoge mensajes segmentados antes de procesarlos: [TelemetriaAWS.cpp:194](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L194), [TelemetriaAWS.cpp:273](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L273).

En `demo_integral_banco`, el `loop()` vacía esa cola y `procesarOrdenVoz()` ignora ID vacío/duplicado, descarta una orden vencida, ejecuta la apertura sobre el controlador/SG90 y limpia `desired.orden`/`desired.estadoCerrojo` usando la versión: [DiagnosticoIntegracion.cpp:172](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L172), [DiagnosticoIntegracion.cpp:434](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L434), [TelemetriaAWS.cpp:185](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L185).

El `main.cpp` físico no define `DEMO_INTEGRAL`, no compila ese consumidor ni expone sus métodos públicos condicionales; `telemetria_aws` publica, pero no procesa delta. Para que el firmware principal lo consuma faltan un consumidor compilado para ese entorno, la integración de `recibirOrden()` con la cerradura/servo reales, validación de expiración/duplicados y limpieza/versionado, y una política de seguridad física acorde. Además, Alexa exige `reported.bancoRFID.activo=true` para `DesbloquearCerrojo`; el reporte del `main.cpp` no incluye el bloque experimental `bancoRFID`. La Lambda tendría que adecuarse explícitamente antes de que el entorno principal pueda recibir esa orden: [main.cpp:20](programas_embebidos/esp32_control/src/main.cpp#L20), [ContenidoTelemetriaAWS.cpp:140](programas_embebidos/esp32_control/src/ContenidoTelemetriaAWS.cpp#L140), [funcion_lambda.py de Alexa:224](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L224).

Riesgos del consumidor actual de demo: parser JSON manual por búsqueda de texto, tamaño máximo de delta de 511 bytes, cola de solo dos elementos y retorno de `xQueueSend()` ignorado; una trama inválida o cola llena puede perder la orden. No procesa `modoOperacion` ni `segundosAutocierre` deseados, ni confirma `update/accepted/rejected`: [TelemetriaAWS.cpp:194](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L194), [TelemetriaAWS.cpp:206](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L206).

### `state.reported` y `desired`

El serializador siempre produce `state.reported` con estos seis campos (los valores del ejemplo son ilustrativos; el resto del esquema es literal):

```json
{
  "state": {
    "reported": {
      "estadoPuerta": "cerrada",
      "estadoCerrojo": "desconocido",
      "modoOperacion": "automatico",
      "segundosAutocierre": 10,
      "sensoresDisponibles": true,
      "marcaTiempo": 1795550000000
    }
  }
}
```

Solo en `demo_integral_banco` se añade el bloque opcional `bancoRFID` con esos campos exactos; aparece cuando `BancoRFID.activo` es verdadero:

```json
"bancoRFID": {
  "activo": true,
  "ultimoAlias": "tarjeta-1",
  "resultadoAutorizacion": "autorizada",
  "posicionOrdenadaSG90": 90,
  "posicionMecanicaConfirmada": false,
  "marcaTiempo": 1795550000000,
  "marcaTiempoServo": 1795550001000
}
```

En el serializador los alias, ángulo y marcas que aún no existen salen como `null`; el campo `resultadoAutorizacion` puede ser `sin_lectura`, `autorizada` o `rechazada`. Ningún campo confirma posición mecánica: [ContenidoTelemetriaAWS.cpp:140](programas_embebidos/esp32_control/src/ContenidoTelemetriaAWS.cpp#L140), [ContenidoTelemetriaAWS.cpp:161](programas_embebidos/esp32_control/src/ContenidoTelemetriaAWS.cpp#L161).

Alexa escribe este delta/update; el firmware consume del desired solo `orden.id`, `orden.accion` (debe ser `desbloquear`), `orden.venceEn` y `version`. `estadoCerrojo:null` es parte de la escritura de Alexa y se borra al limpiar la orden, no es una orden actuadora independiente:

```json
{
  "state": {
    "desired": {
      "estadoCerrojo": null,
      "orden": {
        "id": "request-id",
        "accion": "desbloquear",
        "venceEn": 1795550030000
      }
    }
  },
  "version": 1162
}
```

El serializador no acepta en voz cambios remotos de modo o intervalo. El TTL indicado por Alexa es 30 s: [funcion_lambda.py de Alexa:236](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L236), [funcion_lambda.py de Alexa:15](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L15).

## 6. Nube

### Validación de `chapa-almacenar-eventos`

Enums exactos definidos en `CAMPOS_ENUMERADOS`: [funcion_lambda.py de almacenamiento:17](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L17).

| Campo | Valores permitidos |
|---|---|
| `tipoEvento` | `acceso`, `desbloqueo`, `bloqueo`, `puerta`, `sensor`, `modo`, `autocierre`, `lectura`, `solicitud` |
| `origen` | `rfid`, `voz`, `borde`, `nube` |
| `resultado` | `ejecutado`, `rechazado` |
| `estadoPuerta` | `abierta`, `cerrada`, `desconocido` |
| `estadoCerrojo` | `bloqueado`, `desbloqueado`, `desconocido` |
| `modoOperacion` | `manual`, `automatico`, `bloqueado` |

No existe enum para `motivo`: es texto de hasta 64 caracteres. `idCredencial` es texto hasta 32. También valida `secuencia` entero entre 0 y 2³²−1, `segundosAutocierre` entre 5 y 120, y `diferido`/`sensoresDisponibles` booleanos. Requiere `tipoEvento`, `origen`, `resultado`; adicionalmente `estadoPuerta` para `lectura`/`puerta`, `estadoCerrojo` para `bloqueo`/`desbloqueo`, `modoOperacion` para `modo` y `segundosAutocierre` para `autocierre`. `bloqueo` y `desbloqueo` deben ser ejecutados y concordar con estado de cerrojo. También valida objeto exacto, ID y marcas de tiempo: [funcion_lambda.py de almacenamiento:27](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L27), [funcion_lambda.py de almacenamiento:50](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L50), [funcion_lambda.py de almacenamiento:78](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L78).

### Skill de Alexa, Thing y vinculación

Modelo actual: siete intents de consulta (`ConsultarPuerta`, `ConsultarCerrojo`, `ConsultarModo`, `ConsultarAutocierre`, `ConsultarServo`, `ConsultarTarjeta`, `ConsultarSensores`) y `DesbloquearCerrojo`; sin ranuras. También están los intents estándar Amazon Help/Fallback/Stop/Cancel/NavigateHome. Nombres y muestras en [es-MX.json:27](aws/alexa/modelo_interaccion/es-MX.json#L27); comportamiento detallado en [LEEME de Alexa:17](aws/alexa/LEEME.md#L17).

- `ConsultarPuerta`: última lectura Reed vigente; no deduce cerrojo.
- `ConsultarCerrojo`: última orden estimada y solicitudes/resultados pendientes; aclara que no hay confirmación mecánica.
- `ConsultarModo` / `ConsultarAutocierre`: valores reportados y, si aplica, diferencia con `desired`.
- `ConsultarServo`: último ángulo ordenado del SG90; no afirma posición real.
- `ConsultarTarjeta`: alias y resultado de autorización reportados; no verbaliza UID.
- `ConsultarSensores`: disponibilidad/lectura Reed; no infiere estado de WiFi, MQTT, RC522 o servo.
- `DesbloquearCerrojo`: apertura experimental del SG90, no cierre ni cambio de modo/autocierre; requiere reporte reciente, banco activo y modo permitido.

El Thing se limita al nombre configurado `NOMBRE_OBJETO` (la guía actual lo identifica como `chapa-inteligente-01`). La identidad de la petición es `context.System.user.userId`; se exige coincidencia opcional con `ALEXA_USUARIO_AUTORIZADO` y una fila en `VinculacionesAlexa`, cuya clave es `idUsuario` y cuyo `nombreObjeto` debe ser el Thing configurado. No hay intents de vincular/desvincular, vinculación por voz ni flujo OAuth/account linking en esta Lambda: el vínculo debe preexistir administrativamente; sin identidad autorizada/vínculo no lee ni modifica Shadow: [funcion_lambda.py de Alexa:64](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L64), [funcion_lambda.py de Alexa:283](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L283), [LEEME de Alexa:66](aws/alexa/LEEME.md#L66).

## 7. Pruebas

- C++ con dobles de hardware: `python pruebas/ejecutar_pruebas.py`. El runner acepta grupos como argumento, por ejemplo `python pruebas/ejecutar_pruebas.py estabilidad`. Compila con `-std=c++11 -Wall -Wextra -Werror`. Hay 101 declaraciones `casoPrueba` repartidas en los fuentes C++; en una ejecución completa el runner ejecuta 115 casos porque repite sensores en normal/diagnóstico y consola en tres modos (10 binarios/grupos): [ejecutar_pruebas.py:43](pruebas/ejecutar_pruebas.py#L43), [ejecutar_pruebas.py:53](pruebas/ejecutar_pruebas.py#L53), [ejecutar_pruebas.py:58](pruebas/ejecutar_pruebas.py#L58).
- Python: `python -m unittest discover -s pruebas -p "test_*.py" -v`. La última cifra registrada en la guía es 43 pruebas, con 1 omitida (prueba opcional de MQTT/TLS): [LEEME.md:181](LEEME.md#L181).
- Diferencia documental: la sección histórica de `LEEME.md` y algunos informes aún citan 113 pruebas C++ y 42 Python; el recuento del runner/fuentes actuales es 115 ejecuciones C++ y el último registro Python dice 43, 1 omitida. No se ejecutaron pruebas en esta inspección.

## 8. Diferencias, TODOs y riesgos

1. **Firmware principal frente a demo:** `telemetria_aws` compila `main.cpp` y solo publica; consumo delta está macro-condicionado a `DEMO_INTEGRAL` y su bucle real está en `DiagnosticoIntegracion.cpp`. Esto concuerda con la documentación raíz actual, pero contradice el cuerpo histórico de [revision-shadow.md:13](documentacion/revision-shadow.md#L13), que afirma que no hay suscripción ni `MQTT_EVENT_DATA`; la nota al inicio de ese mismo documento sí refleja la corrección del demo.
2. **Canales:** configuración privada actual 5 para nodos y recursos AWS; plantillas de ejemplo 1. Se requiere mantener los archivos locales sincronizados entre sí y con canal fijo de AP. El `static_assert` cubre el entorno de integración; la ruta física AWS además valida canal/nombre/URI al iniciar.
3. **Credenciales de tarjeta:** lista local en `configuracion.h` para firmware normal; lista/alias de banco y Lambda para demo. La Lambda `chapa-validar-credenciales` consulta partición de laboratorio `chapa-inteligente-9000`, mientras el Thing/tema principal se documenta como `chapa-inteligente-01`; el código valida `origenIoT` por separado. Es una separación de laboratorio, no autorización cloud del firmware físico normal: [funcion_lambda.py de credenciales:15](aws/lambda/chapa-validar-credenciales/funcion_lambda.py#L15), [funcion_lambda.py de credenciales:82](aws/lambda/chapa-validar-credenciales/funcion_lambda.py#L82).
4. **Sin persistencia/configurador WiFi:** las credenciales se compilan desde archivo local privado, no se aprovisionan ni cambian en campo. `WiFiManager` y `Preferences` no están incorporados. El archivo `secretos.h` está ignorado, pero no lo referencia el publicador actual; la guía remite la configuración WiFi/TLS a `configuracion_telemetria_aws.h`.
5. **WiFiManager/portal cautivo:** el control necesita permanecer `WIFI_STA` para ESP-NOW y el AP de AWS comparte radio/canal. Escaneo o portal que cambie modo/canal puede interrumpir ESP-NOW o desconectar AWS. La provisión tendría que ocurrir antes de iniciar el enlace o coordinar explícitamente estado, canal, BSSID y reinicialización; no ejecutar un portal bloqueante en el camino normal de temporizadores.
6. **LED/buzzer:** GPIO13 ya es servo; UART0 es consola; pines strap/flash/input-only tienen restricciones. Un buzzer PWM también puede competir por recursos LEDC usados por `ESP32Servo`; comprobar asignación de temporizador/canal y alimentación antes de conectarlo. No hay indicio de que un pin alterno esté reservado por el firmware del control, pero validar board, corriente y periféricos reales.
7. **Consumo físico de delta:** además de portar el consumidor, definir claramente qué órdenes físicas se permiten, comportamiento con Reed desconocido/puerta abierta, autenticación/origen, duplicados, vencimiento, desconexión y cola llena. La skill actual solo habilita la apertura experimental si `bancoRFID.activo=true`; el `main.cpp` no reporta ese bloque.
8. **Confirmaciones no equivalentes:** `estadoCerrojo` es estimación de la última orden PWM, no sensor de pestillo; publicación MQTT encolada no confirma aceptación del Shadow; un PUBACK tampoco acredita escritura histórica. No añadir LED/voz que informe “bloqueado físicamente” basándose solo en esos estados. Contrato: [CONTRATO_DATOS.md:10](CONTRATO_DATOS.md#L10).
9. **TODO/código muerto:** la búsqueda de `TODO`, `FIXME`, `WiFiManager`, `Preferences` y API NVS en código fuente actual no produjo coincidencias. Sí hay documentación histórica desfasada y artefactos `__pycache__`/`.pio`; no constituyen una segunda implementación fuente activa.

