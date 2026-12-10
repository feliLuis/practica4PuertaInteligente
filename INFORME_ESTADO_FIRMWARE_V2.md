# Informe de estado del firmware — V2

**Inspección estática del árbol de trabajo, 9 de diciembre de 2026.** No se ejecutaron pruebas, compilaciones, cargas a placas ni operaciones AWS. Las conclusiones sobre funcionamiento físico, conexión AWS y configuración privada indican lo que el código intenta hacer; no acreditan el comportamiento del hardware o de recursos desplegados.

No se reproducen contraseñas, certificados, claves, valores de cuenta ni UIDs completos. Se indica dónde existen configuraciones privadas o UIDs versionados sin copiar su contenido.

## 1. Estructura del repositorio

### Árbol actual hasta tres niveles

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
├── .pio/                         [ignorado: cachés y salidas]
├── .git/
├── CONTRATO_DATOS.md
├── INFORME_ESTADO_FIRMWARE.md
├── LEEME.md
└── archivos de estilo Git/Clang
```

### Vigencia y árboles duplicados

| Ruta | Árbol de trabajo e índice actual | Historial local de Git |
|---|---|---|
| `programas_embebidos/` | Firmware vigente; contiene ambos proyectos PlatformIO. | Vigente. |
| `firmware/` | No existe en el árbol ni en el índice actual. | Sí aparece en commits anteriores. |
| `pruebas/` | Suite activa C++/Python. | Vigente. |
| `tests/` | No existe en el árbol ni en el índice actual. | Sí aparece en commits anteriores. |
| `compartido/Protocolo/` | Biblioteca activa y usada por ambos firmwares. | Vigente. |
| `shared/Protocol/` | No existe en el árbol ni en el índice actual. | Sí aparece en commits anteriores. |
| `documentacion/` | Documentación activa. | Vigente. |
| `docs/` | No existe en el árbol ni en el índice actual. | Sí aparece en commits anteriores. |
| `aws/configuracion/` | Plantillas y configuración versionada actual. | Vigente. |
| `aws/config/` | No existe en el árbol ni en el índice actual. | Sí aparece en commits anteriores. |
| Lambdas | Hay tres funciones distintas: almacenamiento de eventos, Alexa y validación de credenciales. No hay copias activas de cada una bajo otro nombre. | Las rutas anteriores `chapa-almacenar-evento/lambda_function.py` y `chapa-skill-alexa/lambda_function.py` sí aparecen históricamente; hoy las fuentes activas son `funcion_lambda.py`. |

Las rutas antiguas están fuera del checkout actual: borrarlas otra vez no corresponde y eliminarlas del historial requeriría reescritura de Git, no recomendada para esta limpieza. Las tres Lambdas actuales tienen propósitos diferentes; no son duplicados entre sí. Referencias: [árbol versionado](programas_embebidos/esp32_control/platformio.ini#L1), [guía de rutas vigentes](LEEME.md#L7).

### `platformio.ini` completo de control

Fuente: [programas_embebidos/esp32_control/platformio.ini](programas_embebidos/esp32_control/platformio.ini#L1).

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
  +<IndicadoresLocales.cpp>
  +<CacheAutorizacionesRFID.cpp>
```

### `platformio.ini` completo de sensores

Fuente: [programas_embebidos/esp32_sensores/platformio.ini](programas_embebidos/esp32_sensores/platformio.ini#L1).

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

### Entornos, fuentes seleccionadas y dependencias

Los entornos sin `build_src_filter` compilan las fuentes de `src/` del proyecto; los `#ifdef` determinan cuáles contienen código activo. El runner de pruebas C++ compila fuentes directamente con un compilador de escritorio: **no ejecuta ni selecciona entornos PlatformIO**.

| Proyecto / entorno | Fuentes PlatformIO (además de las bibliotecas) | `extends` / flags | Referencias en repo y criterio para borrarlo |
|---|---|---|---|
| Control `esp32dev` | Todas las fuentes en `programas_embebidos/esp32_control/src/`; `main.cpp` es el punto de entrada normal. Código AWS/demo queda condicionado por macros. | Hereda `[env]`; `MODO_SIMULACION=0`, `MODO_CALIBRACION=0`. Es `default_envs`. | Tabla y comando de [LEEME.md](LEEME.md#L55), informe previo. **No borrar**: es el perfil de operación local/main. |
| Control `telemetria_aws` | Las mismas fuentes de `src/`, con el punto de entrada `main.cpp`. | Hereda `[env]`; añade `TELEMETRIA_AWS_HABILITADA=1`. | [LEEME.md](LEEME.md#L56), informe previo. **No borrar sin decisión**: es el perfil de `main.cpp` con telemetría, aunque no consume delta. El flag no demuestra que la configuración AWS privada esté habilitada. |
| Control `simulacion` | Todas las fuentes de `src/`; la lógica de simulación está en `main.cpp`. | Hereda `[env]`; `MODO_SIMULACION=1`. | [LEEME.md](LEEME.md#L57); `pruebas/ejecutar_pruebas.py` compila una variante anfitrión por macro, no este env. **No borrar sin actualizar** el flujo documentado de simulación. |
| Control `calibracion` | Todas las fuentes de `src/`; `main.cpp` mantiene los comandos de calibración. | Hereda `[env]`; `MODO_CALIBRACION=1`. | [LEEME.md](LEEME.md#L58); el runner también prueba código con el macro `MODO_CALIBRACION`, sin usar PlatformIO. **Candidato solo con confirmación** de que no se requiere calibración. |
| Control `diagnostico_aws` | `DiagnosticoAWS.cpp`, `TelemetriaAWS.cpp`, `ContenidoTelemetriaAWS.cpp`. | Fuente filtrada; sin dependencia ESP32Servo propia; telemetría y diagnóstico AWS. | [LEEME.md](LEEME.md#L59). **Candidato**, pero borrar también requiere retirar/actualizar la referencia de diagnóstico. |
| Control `diagnostico_integracion` | `DiagnosticoIntegracion.cpp`, `TelemetriaAWS.cpp`, `ContenidoTelemetriaAWS.cpp`. | Base para `demo_integral`; telemetría activa y filtro explícito. | [LEEME.md](LEEME.md#L60) y herencia. **No borrar** mientras dependan de él los perfiles demo. |
| Control `demo_integral` | Las tres fuentes de `diagnostico_integracion` más `ControladorCerradura.cpp` y `ListaCredenciales.cpp`. | `extends = env:diagnostico_integracion`; añade `DEMO_INTEGRAL=1`. | [LEEME.md](LEEME.md#L61); `demo_integral_banco` lo extiende. **No borrar** sin refactorizar la herencia o replicar expresamente su configuración. |
| Control `demo_integral_banco` | Fuentes de `demo_integral` más `ServoCerradura.cpp`, `IndicadoresLocales.cpp`, `CacheAutorizacionesRFID.cpp`. | `extends = env:demo_integral`; añade `SG90_BANCO=1`. | Es el entorno que [LEEME.md](LEEME.md#L62) recomienda cargar y aparece en su comando de compilación. **No borrar** si sigue siendo la demo definitiva. |
| Sensores `esp32dev` | Todas las fuentes en `programas_embebidos/esp32_sensores/src/`; `main.cpp` es el punto de entrada. | Hereda `[env]`; `DIAGNOSTICO_UID=0`. Es `default_envs`. | [LEEME.md](LEEME.md#L63) y comando de sensores en [LEEME.md](LEEME.md#L71). **No borrar**: firmware normal de sensores. |
| Sensores `diagnostico` | Las mismas fuentes del proyecto; el flag cambia `MOSTRAR_UID_COMPLETO` usado por `EnlaceSerie.cpp`. | Hereda `[env]`; `DIAGNOSTICO_UID=1`. | [LEEME.md](LEEME.md#L64). **Candidato solo si se retira la capacidad diagnóstica y sus referencias**; además el `main.cpp` actual imprime el UID directamente en ambas variantes. |

En las configuraciones actuales no existe ningún entorno con `build_src_filter` que elimine `main.cpp` por accidente en `demo_integral_banco`: el filtro explícito selecciona `DiagnosticoIntegracion.cpp` como entry point e incluye los `.cpp` de indicadores y caché. Los dos entry points no son duplicados eliminables: pertenecen a perfiles distintos. Eliminar envs/fuentes sin revisar la cadena de herencia puede romper el entorno banco.

### Estado de Git y artefactos

Al comenzar la inspección, el checkout estaba en `main`, `HEAD` `5b15c6d` (`refactor: Añadir leds y buzzer`) y `git status` no mostraba cambios rastreados ni archivos no rastreados. El único archivo nuevo de esta petición es este informe; no se ejecutó `git add` ni se creó commit.

Hay artefactos locales ignorados: `.pio/` en la raíz y bajo los dos proyectos, binarios/logs/cachés de compilación anteriores, y `__pycache__/` en paquetes AWS y pruebas. Ninguno aparece en `git ls-files`. También existen archivos locales ignorados para configuración ESP-NOW, telemetría/recursos AWS, credenciales de laboratorio y `secretos.h`; sus contenidos no se inspeccionaron ni se copian aquí. Las reglas están en [.gitignore](.gitignore#L1) y los `.gitignore` de firmware.

El inventario actual del índice no contiene certificados ni cabeceras privadas locales de Wi-Fi/TLS. Una búsqueda de marcadores estándar de clave privada, certificado PEM y access key de AWS en los refs locales de Git no encontró coincidencias; esto no es una auditoría exhaustiva de secretos ni inspecciona formatos ofuscados. Sí están versionados identificadores UID de tarjetas en la configuración activa e históricamente; se omiten todos sus valores. Véase [configuracion.h](programas_embebidos/esp32_control/include/configuracion.h#L6). No se abrieron las configuraciones locales ignoradas.

## 2. ESP32 de control

### Pines y señales disponibles

| Uso | GPIO / recurso | Observación |
|---|---|---|
| Servo SG90 | GPIO13 | Pines/ángulos definidos en [configuracion.h](programas_embebidos/esp32_control/include/configuracion.h#L13). PWM es una orden; no hay realimentación de pestillo. |
| LED de última orden de desbloqueo | GPIO25 | Encendido cuando el estado lógico del controlador es `DESBLOQUEADO`, no por medición física. |
| LED de puerta | GPIO26 | Abierto = encendido; cerrado = apagado; desconocido = alterna. |
| Buzzer | GPIO33 | GPIO digital on/off mediante `digitalWrite`; la señal es compatible con un buzzer activo, pero el tipo físico no se puede certificar leyendo el código. |
| Monitor serie | UART0, típicamente GPIO1 TX/GPIO3 RX | 115200 baudios. |

La aplicación de control no configura otros GPIO. En un ESP32 clásico, los que no aparecen asignados al control son candidatos sujetos al módulo/cableado: GPIO0, 2, 4, 5, 12, 14–19, 21–23, 27, 32 y 34–39. GPIO34–39 son solo entrada; GPIO0/2/5/12/15 tienen función de strap de arranque; GPIO6–11 suelen estar conectados a flash y no deben tratarse como libres; GPIO1/3 son la consola. **No se garantiza que estén libres en la placa montada**: validar pinout, strap, periféricos y alimentación antes de conectar hardware. Referencias: [configuracion.h](programas_embebidos/esp32_control/include/configuracion.h#L13), [main.cpp](programas_embebidos/esp32_control/src/main.cpp#L210).

`IndicadoresLocales` no llama a `tone()` ni a funciones `ledc*`; el buzzer se conmuta digitalmente y los temporizadores usan `millis()`. Esto describe el código de aplicación, no el funcionamiento interno de la librería del servo ni una medición eléctrica de la placa. Fuente: [IndicadoresLocales.cpp](programas_embebidos/esp32_control/src/IndicadoresLocales.cpp#L25).

### `setup()` y `loop()` de `main.cpp`

- `setup()` inicia Serial; inicia indicadores; registra el callback de eventos; configura callback del movimiento y del bloqueo; inicializa el servo en perfiles físicos; y, cuando ESP-NOW está habilitado, inicia el gestor que configura callbacks, abre el canal y solicita el estado Reed inicial. Si se compiló con telemetría, la inicia después de ESP-NOW. Referencias: [main.cpp](programas_embebidos/esp32_control/src/main.cpp#L210), [GestorEnlaceControl.cpp](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L11).
- El primer Reed válido inicializa el estado del controlador y puede provocar una orden al servo según esté la puerta abierta o cerrada; no confirma posición física.
- Cada vuelta de `loop()` consume como máximo 64 caracteres de Serial; actualiza el gestor/enlace o el controlador en compilaciones sin ESP-NOW; actualiza estado e indicadores; actualiza el servo; y envía la instantánea a telemetría si está activa. El loop de `main.cpp` no contiene `delay()`: [main.cpp](programas_embebidos/esp32_control/src/main.cpp#L240).
- Telemetría tiene una tarea FreeRTOS propia. Las llamadas de serie, librerías y red aún pueden consumir tiempo; el código no demuestra latencia física máxima.

### Entry point y ciclo de `demo_integral_banco`

`demo_integral_banco` **no ejecuta `main.cpp`**: su filtro selecciona `DiagnosticoIntegracion.cpp`. Ese archivo sí incluye e instancia `IndicadoresLocales`; inicia el objeto en `setup()`, actualiza estado e indicadores cada loop y llama al servo del banco. Su callback de evento inicia la alarma prolongada; la ruta manual de RFID genera sus patrones autorizado/denegado. Referencias: [platformio.ini](programas_embebidos/esp32_control/platformio.ini#L53), [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L394).

Orden resumido:

1. `setup()`: inicia Serial e indicadores; configura callbacks del controlador simulado, canal fiable y cambios de sesión; inicia ESP-NOW; inicia telemetría; luego habilita estado y servo de banco. Si falla el enlace, retorna antes de iniciar telemetría/servo.
2. `loop()`: actualiza canal fiable; invalida Reed si no hay lecturas por el plazo del enlace; resuelve marcas de tiempo de banco; observa Shadow; imprime resumen cada 5 s; procesa consola; recoge respuestas RFID y órdenes delta; gestiona vencimiento RFID a 16 s; actualiza controlador, indicadores y servo.
3. El final del loop contiene `delay(5)`, a diferencia de `main.cpp`. La inicialización/reintento del RC522 ocurre en el otro ESP32 y `PCD_Init()` puede bloquear. No se midieron esos tiempos en hardware. Referencias: [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L449), [LectorRFID.cpp](programas_embebidos/esp32_sensores/src/LectorRFID.cpp#L12).

### API pública completa de `IndicadoresLocales`

Fuente: [IndicadoresLocales.h](programas_embebidos/esp32_control/include/IndicadoresLocales.h#L6).

```cpp
IndicadoresLocales();
void iniciar();
void actualizarEstado(EstadoCerrojo, Protocolo::EstadoPuerta);
void patronAutorizado();
void patronDenegado();
void iniciarAlertaPuertaAbierta();
void detenerAlertaPuertaAbierta();
void actualizar();
```

Comportamiento observado en [IndicadoresLocales.cpp](programas_embebidos/esp32_control/src/IndicadoresLocales.cpp#L49):

- GPIO25 refleja el estado de cerrojo registrado por la última orden: encendido solo para `DESBLOQUEADO`.
- GPIO26 está fijo encendido para puerta abierta y apagado para puerta cerrada; con `DESCONOCIDO` conmuta cada 500 ms.
- `patronAutorizado()` genera un pitido de 100 ms; `patronDenegado()` genera tres pitidos de 100 ms con pausas de 100 ms.
- La alerta prolongada inicia un pitido corto y luego repite uno de 100 ms cada 1000 ms mientras la puerta siga abierta. Al pasar a cerrada/desconocida, `actualizarEstado()` la detiene; `actualizar()` también la detiene si el estado deja de ser abierto.
- En `main.cpp`, `ACCESO/EJECUTADO` y `ACCESO/RECHAZADO` seleccionan respectivamente autorización/denegación; `PUERTA` con motivo `puerta_abierta_prolongada` inicia alerta: [main.cpp](programas_embebidos/esp32_control/src/main.cpp#L96). En el entorno banco, `registrarRFID()` llama el patrón según autorización y el callback del controlador inicia la alerta prolongada: [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L197).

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

`alOcurrirEvento` recibe copias de eventos creadas por el controlador; `alMover` informa si la llamada emitió una orden; `alSolicitarBloqueo` delega una solicitud al enlace. Ninguno confirma movimiento mecánico. `puertaSeAbrioDesbloqueado_`, vigencia Reed, temporizadores y bandera de simulación son internos: [ControladorCerradura.h](programas_embebidos/esp32_control/include/ControladorCerradura.h#L44).

### `Evento` y enums

Definiciones en [Tipos.h](programas_embebidos/esp32_control/include/Tipos.h#L6).

| Enum | Valores C++ permitidos |
|---|---|
| `Origen` | `VOZ`, `RFID`, `BORDE`, `NUBE`, `DIAGNOSTICO` |
| `EstadoCerrojo` | `DESCONOCIDO`, `BLOQUEADO`, `DESBLOQUEADO` |
| `ModoOperacion` | `MANUAL`, `AUTOMATICO`, `BLOQUEADO` |
| `Accion` | `BLOQUEAR`, `DESBLOQUEAR` |
| `TipoEvento` | `ACCESO`, `DESBLOQUEO`, `BLOQUEO`, `PUERTA`, `SENSOR`, `MODO`, `AUTOCIERRE`, `SOLICITUD` |
| `ResultadoEvento` | `EJECUTADO`, `RECHAZADO` |
| `Protocolo::EstadoPuerta` | `DESCONOCIDO`, `ABIERTA`, `CERRADA` |

```cpp
struct Evento {
  Origen origen;
  TipoEvento tipo;
  ResultadoEvento resultado;
  char motivo[48];
  Protocolo::EstadoPuerta estadoPuerta;
  EstadoCerrojo estadoCerrojo;
  ModoOperacion modoOperacion;
  char idCredencial[24];  // alias, no UID
  uint32_t secuencia;
  bool simulado;
};
```

`lectura` es un `tipoEvento` sintetizado por el serializador periódico, no un valor adicional del enum C++. `motivo` es texto, no un enum cerrado. `secuencia` es local al arranque y no reemplaza `idEvento`.

### Autocierre, rebloqueo tras cierre y confirmación

Configuración: autocierre inicial 10 s, rango ajustable 5–120 s, relock tras abrir/cerrar 2 s, Reed vigente por menos de 3000 ms y plazo de confirmación de estado de 750 ms: [configuracion.h](programas_embebidos/esp32_control/include/configuracion.h#L19).

- `evaluarAutocierre()` solo permite el contador en modo `AUTOMATICO`, cerrojo lógico `DESBLOQUEADO`, Reed vigente, puerta `CERRADA` y sin confirmación pendiente: [ControladorCerradura.cpp](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L78).
- `puertaSeAbrioDesbloqueado_` se activa únicamente al cambiar a `ABIERTA` con cerrojo `DESBLOQUEADO`. Si luego la puerta queda cerrada y las condiciones automáticas siguen válidas, usa 2 s; si no hubo ese episodio, usa `segundosAutocierre_` (por defecto 10 s). Lecturas repetidas cerradas no reinician un contador activo.
- Abrir cancela el contador actual; cerrar inicia un intervalo completo nuevo. Abrir sin cerrar no activa rebloqueo. El flag sobrevive al cierre hasta una orden de bloqueo, cambio real de modo o invalidación/vencimiento del sensor. Un bloqueo exitoso también lo borra. Cambiar a `MANUAL` o `BLOQUEADO` cancela el camino automático; el código conserva ambos modos, aunque la voz no cambia modo.
- El umbral de 2 s es constante separada, no cambia el rango configurable 5–120 s.
- Al vencer, el controlador cancela el temporizador y llama al callback `alSolicitarBloqueo`; no ejecuta `BLOQUEAR` directamente. `GestorEnlaceControl` exige enlace activo, una solicitud Reed correlacionada con sesión/secuencia dentro de 750 ms y respuesta `CERRADA`. Si está abierta, la respuesta no corresponde o vence el plazo, cancela y no emite la orden de bloqueo. Una confirmación tardía no habilita movimiento: [GestorEnlaceControl.cpp](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L78), [GestorEnlaceControl.cpp](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L126), [GestorEnlaceControl.cpp](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L159).

### Alerta de puerta abierta prolongada

El contador comienza cuando el controlador procesa una puerta `ABIERTA` con Reed vigente. Se cancela y se reinicia al cerrar, invalidar el Reed o vencer su frescura. Al llegar a 30000 ms emite una sola vez en ese episodio `TipoEvento::PUERTA`, `Origen::BORDE`, resultado ejecutado, estado `ABIERTA` y motivo `puerta_abierta_prolongada`; cerrar y abrir inicia episodio nuevo. No es el temporizador de autocierre y no lo modifica: [ControladorCerradura.cpp](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L95).

### Autorización RFID por entorno

| Entorno | Fuente de decisión |
|---|---|
| Control `esp32dev` | `ControladorCerradura` carga por defecto `ListaCredenciales` desde los identificadores definidos en `configuracion.h`; compara UID recibido localmente. Sin Internet no depende de AWS para autorizar. |
| Control `telemetria_aws` | Misma lista local que `esp32dev`. La macro activa telemetría; no cambia el mecanismo de autorización a nube. |
| Control `demo_integral` | No carga la lista fija del controlador. Primero mapea la lectura a un alias local de laboratorio mediante `tarjetas_laboratorio.local.h`; si no hay mapeo rechaza. Si hay alias, consulta la Lambda vía MQTT y espera respuesta correlacionada. No tiene la caché banco. |
| Control `demo_integral_banco` | Mismo flujo cloud más caché offline volátil descrita abajo; usa servo e indicadores locales. |

Referencias: constructor y lista local en [ControladorCerradura.cpp](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L8); mapeo e inicio de petición en [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L267); plazo en [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L58).

#### Qué hace realmente la caché banco

- `VIGENCIA_CACHE_AUTORIZACION_MS` es 180000 ms. La caché guarda **hasta dos alias**, no solo una tarjeta: [CacheAutorizacionesRFID.h](programas_embebidos/esp32_control/include/CacheAutorizacionesRFID.h#L13).
- Se almacena en RAM en `CacheAutorizacionesRFID`; no usa Preferences/NVS. Se inicializa vacía al arrancar y se pierde tras reinicio/pérdida de alimentación: [CacheAutorizacionesRFID.cpp](programas_embebidos/esp32_control/src/CacheAutorizacionesRFID.cpp#L7).
- Solo una respuesta cloud `credencial_activa` registra o renueva la fecha de autorización. Un acceso desde caché no renueva el plazo. Si se llena, expulsa la entrada expirada o la más antigua.
- Se consulta cuando no pudo encolarse la solicitud, al recibir exactamente `error_comunicacion` o al vencer la espera del dispositivo (16 s). Un alias desconocido no llega a la consulta/caché.
- `credencial_revocada`, `credencial_inexistente` y `credencial_vencida` invalidan esa entrada. Si AWS está inaccesible, el dispositivo no puede conocer una revocación reciente: un alias cacheado todavía puede abrir hasta la caducidad de 3 minutos o el reinicio.
- El acceso desde caché se registra como `tipoEvento=acceso`, origen RFID, resultado ejecutado y motivo `autorizacion_cache_offline`; tiene el alias, no el UID.
- **Limitación del fallback:** la Lambda de credenciales también puede responder `error_conexion`, `servicio_no_disponible`, `permiso_denegado` o `registro_invalido`. El firmware solo reconoce el motivo literal `error_comunicacion`; esos otros motivos se convierten en `respuesta_invalida` y no activan la caché. No se verificó en vivo qué razón se produce en una interrupción real.

Referencias: registro/invalidez y caminos de fallback en [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L231), [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L248), [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L284); edades y reemplazo en [CacheAutorizacionesRFID.cpp](programas_embebidos/esp32_control/src/CacheAutorizacionesRFID.cpp#L9).

### Constantes de tiempo relevantes

| Función | Valor |
|---|---:|
| Autocierre configurable por controlador | 10 s por defecto; 5–120 s |
| Rebloqueo después de abrir y cerrar | 2 s |
| Vigencia del Reed en control | <3000 ms |
| Espera de confirmación Reed para bloqueo | 750 ms |
| Alerta de puerta abierta | 30000 ms; una vez por episodio |
| Caché de autorización offline | 180000 ms |
| Pitido de alerta repetida | cada 1000 ms; pitido corto 100 ms |
| Parpadeo LED con sensor desconocido | 500 ms |
| Espera máxima de respuesta RFID en demo | 16000 ms |
| Envío MQTT de solicitud RFID | solicitud pendiente se envía solo si tiene menos de 4000 ms |

Fuentes: [configuracion.h](programas_embebidos/esp32_control/include/configuracion.h#L19), [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L58), [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L20).

## 3. ESP32 de sensores

### Pines y ciclo

- RC522 por SPI: SS/CS GPIO21, SCK GPIO18, MOSI GPIO23, MISO GPIO19, RST GPIO22.
- Contacto Reed GPIO27 con `INPUT_PULLUP`; LOW se interpreta como puerta cerrada.
- Serial a 115200. No se configura LED/buzzer en este firmware.

`setup()`: inicia serie, enlace fiable ESP-NOW, RC522 y sensor Reed; inicializa el cronómetro del latido. `loop()`: actualiza canal, envía cambios Reed estabilizados, actualiza/sondea RC522, transmite tarjetas leídas, envía latido cada segundo y procesa hasta 64 caracteres de consola. No hay `delay()` en este loop. `PCD_Init()` de la biblioteca puede bloquear durante inicialización/reintentos. Referencias: [configuracion.h sensores](programas_embebidos/esp32_sensores/include/configuracion.h#L10), [main.cpp sensores](programas_embebidos/esp32_sensores/src/main.cpp#L50), [LectorRFID.cpp](programas_embebidos/esp32_sensores/src/LectorRFID.cpp#L12).

### Mensajes de aplicación ESP-NOW

| Situación | Mensaje | Frecuencia |
|---|---|---|
| Cambio Reed estable | `ESTADO_REED` | Por transición luego de antirrebote de 100 ms. |
| Tarjeta leída | `RFID_PRESENTADO` | Por presentación aceptada; hay supresión de repetición de 1500 ms. El UID viaja al control por ESP-NOW. |
| Estado/latido | `LATIDO` | Cada 1000 ms. |
| Solicitud de estado del control | Respuesta `RESPUESTA_ESTADO` | Solo ante solicitud; no periódica. |

El sondeo del RC522 corre como mínimo cada 50 ms; su disponibilidad se comprueba cada 1000 ms y se reintenta tras 5000 ms si falla: [configuracion.h sensores](programas_embebidos/esp32_sensores/include/configuracion.h#L17), [GestorEnlaceSensores.cpp](programas_embebidos/esp32_sensores/src/GestorEnlaceSensores.cpp#L21).

**Riesgo de privacidad confirmado por el código:** `esp32_sensores/src/main.cpp` formatea e imprime el UID completo en Serial en la ruta normal, sin condicionar esa línea por `DIAGNOSTICO_UID`: [main.cpp sensores](programas_embebidos/esp32_sensores/src/main.cpp#L75). `DIAGNOSTICO_UID=0` se usa en `EnlaceSerie.cpp`, pero no protege esa impresión directa. El README afirma que el UID está oculto en la variante normal, por lo que código y documentación discrepan. No se copia ningún UID en este informe.

## 4. ESP-NOW y Wi-Fi

### Canal compartido

`EnlaceEspNow::iniciar()` pone la radio en `WIFI_STA`, apaga ahorro energético, valida el canal configurado, fija `esp_wifi_set_channel()` antes de `esp_now_init()` y registra el peer en ese mismo canal. La configuración de canal, MAC par y cifrado viene de `configuracion_esp_now.h` local ignorado; la plantilla versionada trae valores de ejemplo y canal de ejemplo. No se reproducen MAC ni material de cifrado: [EnlaceEspNow.cpp](compartido/Protocolo/src/EnlaceEspNow.cpp#L20), [ConfiguracionEspNow.h](compartido/Protocolo/src/ConfiguracionEspNow.h#L1).

`demo_integral_banco` comprueba en compilación que el canal ESP-NOW coincida con el de recursos AWS. La conexión Wi-Fi usa un canal y BSSID configurados como sugerencia; después exige que `WiFi.channel()` coincida. Si el AP conecta en otro canal, desconecta Wi-Fi y restaura el canal ESP-NOW. **No descubre ni mueve automáticamente el AP**: la red de 2.4 GHz debe estar configurada en el canal esperado y coincidir con las cabeceras privadas locales. Referencias: [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L33), [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L235).

### Credenciales y reconexión Wi-Fi

SSID, contraseña, BSSID y datos TLS se cargan como constantes desde la cabecera local ignorada `programas_embebidos/esp32_control/include/configuracion_telemetria_aws.h`; la plantilla pública es `configuracion_telemetria_aws.ejemplo.h`. El código no los guarda en Preferences/NVS. La plantilla contiene campos vacíos y el valor `HABILITADO=false`; la cabecera privada real no se abrió. `secretos.h`, aunque existe ignorado localmente, no es la fuente usada por el publicador: [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L9), [guía AWS](aws/configuracion/LEEME.md#L68).

La tarea configura `WiFi.persistent(false)` y `WiFi.setAutoReconnect(false)`. Si no conecta, espera hasta 8 s por intento y separa reintentos por 30 s. La conexión explícita es `WiFi.begin(SSID_WIFI, CLAVE_WIFI, canal_, BSSID_PUNTO_ACCESO)`. No se encontraron llamadas a WiFiManager, Preferences ni API NVS en el firmware. Referencia: [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L224).

Un portal cautivo que cambie modo STA/canal o haga escaneo puede interrumpir ESP-NOW o MQTT; debe coordinar canal, BSSID, reconexión y temporizadores y no bloquear el loop del control.

## 5. Telemetría AWS

### API pública de `TelemetriaAWS`

Fuente: [TelemetriaAWS.h](programas_embebidos/esp32_control/include/TelemetriaAWS.h#L9).

```cpp
bool iniciar(uint8_t canalEspNow);
void registrar(const Evento&, uint32_t segundosAutocierre);
void observar(const ContenidoAWS::Instantanea&);

// Solo con DEMO_INTEGRAL:
struct RespuestaRFID { char texto[80]; };
struct OrdenDelta { char id[96]; char accion[24]; int64_t venceEn; int64_t version; };
bool solicitarRFID(uint32_t id, const char* alias);
bool recibirRFID(RespuestaRFID&);
bool recibirOrden(OrdenDelta&);
bool limpiarOrden(int64_t version);
```

No hay getter público de Wi-Fi/MQTT conectado. La cola de eventos tiene capacidad 24; `registrar()` solo intenta encolarlo. `observar()` limita actualizaciones y mantiene una instantánea. Una admisión al cliente MQTT no confirma aceptación del Shadow ni escritura DynamoDB: [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L210), [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L216).

### Delta del Shadow: lo que consume y lo que no

`procesarDelta()` solo compila con `DEMO_INTEGRAL`. El handler MQTT se suscribe al tópico `update/delta`, recibe mensajes y arma posibles fragmentos; el parser busca `orden` y toma `id`, `accion`, `venceEn` y `version`. Solo acepta `accion="desbloquear"` y la encola en una cola de dos órdenes. `limpiarOrden()` publica `desired.orden=null` y `desired.estadoCerrojo=null`, usando versión cuando es positiva: [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L194), [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L185).

`demo_integral_banco` vacía la cola en `loop()`, rechaza identificador vacío/duplicado, descarta orden vencida, ejecuta la acción por el controlador y callback del SG90, publica un evento de voz y limpia el desired. No implementa orden de cierre ni cambios de modo/autocierre. Hay parser manual, límite de buffer y retorno de `xQueueSend()` no comprobado: [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L172), [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L449).

`main.cpp` de `esp32dev`/`telemetria_aws` no define `DEMO_INTEGRAL`; por tanto no compila ese consumidor ni expone las APIs del delta. Para llevarlo al firmware principal faltan un consumidor en `main.cpp`, integración de `OrdenDelta` con gestor/controlador/servo real, vencimiento/duplicados/limpieza y una política para órdenes físicas. Además Alexa requiere `reported.bancoRFID.activo=true` para la apertura experimental; `main.cpp` no reporta `bancoRFID`. No se debe tratar la demo como prueba de que el firmware principal consume Shadow: [main.cpp](programas_embebidos/esp32_control/src/main.cpp#L20), [chapa-skill-alexa](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L224).

### `state.reported` exacto

El serializador siempre emite estos campos base; los valores son del estado pasado en cada entorno. En el entorno banco, cerrojo, modo e intervalo se pasan explícitamente como desconocido/automático/10:

```json
{
  "state": {
    "reported": {
      "estadoPuerta": "abierta|cerrada|desconocido",
      "estadoCerrojo": "bloqueado|desbloqueado|desconocido",
      "modoOperacion": "manual|automatico|bloqueado",
      "segundosAutocierre": 10,
      "sensoresDisponibles": true,
      "marcaTiempo": 0
    }
  }
}
```

Con `SG90_BANCO`, cuando `bancoRFID.activo` es true se añade exactamente:

```json
"bancoRFID": {
  "activo": true,
  "ultimoAlias": null,
  "resultadoAutorizacion": "sin_lectura|autorizada|rechazada",
  "posicionOrdenadaSG90": null,
  "posicionMecanicaConfirmada": false,
  "marcaTiempo": null,
  "marcaTiempoServo": null
}
```

Los valores nulos se sustituyen por el último alias/ángulo/marca disponible. Nunca confirma posición mecánica. Fuentes: [ContenidoTelemetriaAWS.cpp](programas_embebidos/esp32_control/src/ContenidoTelemetriaAWS.cpp#L140), [ContenidoTelemetriaAWS.h](programas_embebidos/esp32_control/include/ContenidoTelemetriaAWS.h#L6).

En `demo_integral_banco`, `MODO` está fijado en `AUTOMATICO` y `SEGUNDOS_AUTOCIERRE` en 10: [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L26). El loop de telemetría y los eventos de sensor usan esas constantes, no el estado real mutable del objeto simulado; la consola de demo sí contiene comandos que pueden cambiar el controlador en RAM. Así, tras cambiar modo o intervalo por consola, lo reportado puede seguir mostrando `automatico`/`10`. En `main.cpp` normal, el snapshot usa getters reales del controlador.

### `desired` exacto admitido

Alexa escribe una orden de apertura experimental y pone `estadoCerrojo` en null. Esquema de la escritura:

```json
{
  "state": {
    "desired": {
      "estadoCerrojo": null,
      "orden": {
        "id": "request-id",
        "accion": "desbloquear",
        "venceEn": 0
      }
    }
  },
  "version": 1
}
```

El valor de vencimiento real es Epoch milisegundos; el `version` se incluye cuando se dispone de ella. El firmware acepta del delta únicamente la orden de desbloqueo y, al aplicarla/descartarla, intenta borrar orden y `estadoCerrojo`. No interpreta `desired.modoOperacion` ni `desired.segundosAutocierre`: [Lambda Alexa](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L236), [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L194).

### Eventos del historial en `demo_integral_banco`

El firmware pone en cola los siguientes eventos cuando telemetría está iniciada; **no significa que cada uno haya llegado a DynamoDB**. La Lambda añade metadatos de objeto/ingreso. La cola es RAM, tiene capacidad 24 y puede llenarse o perderse al reiniciar. Criterios de serialización: [ContenidoTelemetriaAWS.cpp](programas_embebidos/esp32_control/src/ContenidoTelemetriaAWS.cpp#L89), [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L210).

| Caso | Evento emitido por el código | Campos clave / limitación |
|---|---|---|
| Acceso cloud autorizado | `tipoEvento=acceso`, `origen=rfid`, `resultado=ejecutado`, motivo habitual `credencial_activa`, alias permitido en `idCredencial`. | Representa decisión lógica cloud; el evento se emite antes de confirmar que el servo consiguió orden. |
| Acceso rechazado | `acceso`, `rfid`, `rechazado`; motivo de rechazo o `credencial_desconocida`/`respuesta_invalida`; alias si se conoce. | No incluye UID. En el resultado de Lambda no todas las razones se propagan sin normalización. |
| Acceso por caché | `acceso`, `rfid`, `ejecutado`, motivo `autorizacion_cache_offline`, alias en `idCredencial`. | No renueva caché. Se publica como decisión autorizada aun cuando no hay respuesta online; no confirma movimiento. |
| Puerta abierta/cerrada | `puerta`, `borde`, `ejecutado`, motivo `puerta_abierta` o `puerta_cerrada`, `estadoPuerta` correspondiente. | Solo al cambiar desde una lectura ya conocida. La primera lectura tras recuperación/arranque se clasifica como `sensor`/`sensor_conectado`, incluso si indica puerta abierta. |
| Sensor se conecta/invalida | `sensor`, `borde`, motivo como `sensor_conectado`, `sensor_sin_conexion` o `lectura_reed_no_disponible`; estado puede ser desconocido. | No equivale a puerta abierta/cerrada. |
| Lectura periódica | `lectura`, `borde`, `ejecutado`, motivo `lectura_periodica`; estado puerta/cerrojo, modo y autocierre. | Se genera aproximadamente cada 30 s mientras la instantánea Reed es vigente y AWS está disponible. No lleva `secuencia` ni `idCredencial`. En banco reporta cerrojo desconocido, automático y 10 constantes. |
| Puerta abierta prolongada | `puerta`, `borde`, `ejecutado`, motivo `puerta_abierta_prolongada`, `estadoPuerta=abierta`. | Una vez por episodio; el callback copia el evento de controlador simulado y marca la copia como física (`simulado=false`) antes de registrarla. No lleva `idCredencial`. |
| Orden RFID/voz al actuador | Evento adicional `solicitud` o `desbloqueo` según ruta y resultado; RFID puede llevar alias; voz usa origen `voz`. | Separado del evento `acceso`. Una solicitud ejecutada significa que el software emitió la orden, no que el pestillo se movió. |

Para evitar inferir movimiento, `TelemetriaAWS::registrar()` descarta eventos `simulado` o de origen diagnóstico; la Lambda de historial rechaza si recibe `simulado` distinto de false. El controlador de `demo_integral_banco` se instancia simulado y el evento prolongado es copiado explícitamente como no simulado. Los registros RFID/sensor/voz/PWM de banco se construyen como eventos nuevos con `simulado=false`: [TelemetriaAWS.cpp](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L210), [DiagnosticoIntegracion.cpp](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L412), [funcion_lambda.py historial](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L58).

`acceso autorizado` y `acceso desde caché` no prueban actuación física. El diseño ya registra además la solicitud PWM; para reportes de accesos contar `acceso`, y para órdenes/movimientos lógicos analizar por separado `solicitud`/`desbloqueo`/`bloqueo`.

## 6. Nube

### Validación y TTL de `chapa-almacenar-eventos`

Enums exactos que valida [funcion_lambda.py](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L17):

| Campo | Valores |
|---|---|
| `tipoEvento` | `acceso`, `desbloqueo`, `bloqueo`, `puerta`, `sensor`, `modo`, `autocierre`, `lectura`, `solicitud` |
| `origen` | `rfid`, `voz`, `borde`, `nube` |
| `resultado` | `ejecutado`, `rechazado` |
| `estadoPuerta` | `abierta`, `cerrada`, `desconocido` |
| `estadoCerrojo` | `bloqueado`, `desbloqueado`, `desconocido` |
| `modoOperacion` | `manual`, `automatico`, `bloqueado` |

`motivo` no es enum (texto hasta 64 caracteres); valida también `idCredencial` (32), `secuencia` entre 0 y 2³²−1, `segundosAutocierre` 5–120 y booleanos `diferido`/`sensoresDisponibles`. Exige `tipoEvento`, `origen` y `resultado`; por tipo requiere los estados asociados, y obliga a que bloqueo/desbloqueo sean ejecutados y consistentes con `estadoCerrojo`: [Lambda historial](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L27).

La función requiere `RETENCION_DIAS` en el entorno; no proporciona un valor por omisión si falta. Valida 1–3650 días y calcula `caducidad = marcaTiempoIngreso // 1000 + días*86400`. La configuración de funciones propone 30 días y el TTL usa atributo `caducidad` (segundos Epoch); la eliminación DynamoDB es eventual: [funcion_lambda.py](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L39), [funciones-lambda.propuestas.json](aws/configuracion/funciones-lambda.propuestas.json#L4), [tablas-dynamodb.propuestas.json](aws/configuracion/tablas-dynamodb.propuestas.json#L44).

### Alexa: intents, identidad y vinculación

El modelo `es-MX` define ocho intents propios: siete consultas (`ConsultarPuerta`, `ConsultarCerrojo`, `ConsultarModo`, `ConsultarAutocierre`, `ConsultarServo`, `ConsultarTarjeta`, `ConsultarSensores`) y la apertura experimental `DesbloquearCerrojo`. Además usa intents estándar Help/Fallback/Stop/Cancel/NavigateHome. Nombres y muestras: [modelo es-MX](aws/alexa/modelo_interaccion/es-MX.json#L5); handlers: [Lambda Alexa](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L173).

- Las consultas describen Reed, última orden estimada, modo, tiempo, ángulo ordenado del SG90, alias de tarjeta y disponibilidad Reed.
- `DesbloquearCerrojo` escribe una orden experimental de apertura; no es cierre ni confirma posición mecánica.
- No hay intent para cerrar, cambiar modo, ajustar autocierre, vincular/desvincular ni modificar una credencial. La Lambda no permite esas operaciones; `ConsultarModo` y `ConsultarAutocierre` son solo lectura.
- La identidad viene de `context.System.user.userId`. Se busca de forma consistente en `VinculacionesAlexa` por PK `idUsuario`; el `nombreObjeto` asociado debe ser igual al único `NOMBRE_OBJETO` configurado. También se puede restringir por `ALEXA_USUARIO_AUTORIZADO`. El vínculo actual debe aprovisionarse previamente en la tabla: [Lambda Alexa](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L64), [Lambda Alexa](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L282).
- El código conserva `manual` como valor consultable y el controlador acepta modo manual desde otras interfaces; la voz actual no cambia modos. Para la política futura “automático/bloqueado”, falta definir/implementar intent y validación limitando los estados permitidos, junto con aplicación física segura. Para cerrar/autocierre hace falta igualmente ampliar modelo, Lambda, contrato `desired`, consumidor y pruebas; no basta con agregar frases de Alexa.
- Vinculación por voz requiere flujo intencional de autorización/propiedad; conocer un número de serie no debería autorizar acceso. Hoy es una fila existente en DynamoDB, no un intent de voz.

### Lambda de credenciales y diferencia respecto al firmware

`chapa-validar-credenciales` consulta `CredencialesChapa` con lectura consistente y clave compuesta `{"nombreObjeto": OBJETO_LABORATORIO, "idCredencial": alias}`. Valida estado activa/revocada y `venceEn`, y devuelve motivos como `credencial_activa`, `credencial_revocada`, `credencial_inexistente` o `credencial_vencida`: [funcion_lambda.py](aws/lambda/chapa-validar-credenciales/funcion_lambda.py#L22), [funcion_lambda.py](aws/lambda/chapa-validar-credenciales/funcion_lambda.py#L44).

La Lambda está configurada en código para una partición/objeto de laboratorio cuyo nombre no coincide con el Thing principal esperado por el firmware y tópico RFID; además, las propuestas actuales de tablas e IAM enumeran Historial/Vinculaciones pero no una tabla/rol de ejecución `CredencialesChapa`. Por eso el flujo cloud está descrito por código pero **no se verificó que el despliegue actual tenga tabla, datos y permisos compatibles**. El firmware normal `esp32dev`/`telemetria_aws` sigue autorizando localmente y no consulta esa Lambda.

### Roles y políticas de configuración

En `aws/configuracion/roles-lambda.propuestos.json` aparecen roles separados:

- `RolAlmacenarEventosChapa`: `dynamodb:PutItem` sobre `HistorialChapa`, restringido por `dynamodb:LeadingKeys` al objeto configurado, y escritura en su grupo de logs.
- `RolSkillAlexaChapa`: `GetItem`/`PutItem`/`DeleteItem` sobre `VinculacionesAlexa`, `DescribeThing`/`GetThingShadow`/`UpdateThingShadow` sobre el Thing configurado, y logs.
- La política IoT propuesta del dispositivo limita connect/publish/subscribe/receive a tópicos de la chapa, incluyendo solicitud/respuesta RFID y Shadow delta: [roles-lambda.propuestos.json](aws/configuracion/roles-lambda.propuestos.json#L17), [roles-lambda.propuestos.json](aws/configuracion/roles-lambda.propuestos.json#L43), [politica-iot.propuesta.json](aws/configuracion/politica-iot.propuesta.json#L1).

No se observa una política/rol de ejecución definido para que la Lambda de credenciales lea `CredencialesChapa`. El snapshot sanitizado también menciona un rol amplio de usuario para una sesión histórica; no prueba el rol activo ni debe tomarse como plantilla de mínimo privilegio. No se incluyen ARN ni identificadores de cuenta.

## 7. Pruebas y estado de verificación

**Comandos documentados (no ejecutados en esta inspección):**

```powershell
python pruebas/ejecutar_pruebas.py
python -m unittest discover -s pruebas -p "test_*.py" -v
```

Conteo estático de las declaraciones actuales: 119 casos C++ únicos y 43 métodos `test_*` Python. El runner C++ lanza 12 binarios/grupos y repite sensores en normal/diagnóstico y consola en normal/simulación/calibración, por lo que serían 133 ejecuciones de casos si todo pasara. No es un resultado de ejecución actual. La guía recoge una corrida previa de 43 pruebas Python con una omitida; no se confirmó aquí: [ejecutar_pruebas.py](pruebas/ejecutar_pruebas.py#L43), [LEEME.md](LEEME.md#L183).

| Área | Casos actuales relevantes |
|---|---|
| Autocierre/relock | Desbloqueo con puerta ya cerrada usa intervalo normal; apertura/cierre usa 2 s; abrir sin cerrar no rebloquea; invalidar Reed impide relock; modo manual lo omite; prueba que RFID/voz/consola usan el mismo comportamiento. |
| Confirmación | Pruebas de enlace comprueban confirmación correlacionada, lectura cerrada, plazo 750 ms, ausencia de bloqueo sin confirmación y cancelaciones por apertura/RFID. |
| Alerta prolongada | Abrir 31 s emite un solo evento; cerrar/reabrir reinicia episodio; sensor inválido cancela. |
| Indicadores | Inicialización/pines, LED de desconocido a 500 ms, patrones de uno/tres pitidos y alerta que detiene al cerrar. |
| Caché RFID | 5 casos: vigencia 3 min/alias, vencimiento, invalidación individual, overflow de `millis()` y expulsión de entrada más antigua al completar capacidad 2. |
| Contrato y nube | Python cubre integración, historial/validación, modelo Alexa, credenciales, configuración y MQTT virtual; son pruebas con sustitutos, no AWS real. |

Fuentes de los casos nuevos: [pruebas_control.cpp](pruebas/pruebas_control.cpp#L171), [pruebas_indicadores.cpp](pruebas/pruebas_indicadores.cpp#L7), [pruebas_cache_autorizaciones.cpp](pruebas/pruebas_cache_autorizaciones.cpp#L5). En cumplimiento de la solicitud, no se invocaron los comandos anteriores ni `pio run`; tampoco se verificó carga física.

## 8. Reportes que pueden generarse con `HistorialChapa`

La tabla se consulta por `nombreObjeto` y rango de `claveEvento` (timestamp ISO UTC + sufijo de evento), se pagina con `LastEvaluatedKey` y después se filtran `tipoEvento`/`origen`/`resultado`; no hay GSI por esos campos. La guía de diseño describe esta consulta: [bocetos-reportes.md](documentacion/bocetos-reportes.md#L26). Las marcas de tiempo deben convertirse a zona local solo al presentar.

### Uso por horario

- Agrupar `marcaTiempo` por hora local y contar `tipoEvento=acceso` con resultado ejecutado/rechazado para actividad RFID. Para aperturas ordenadas por voz, separar `origen=voz` y tipo `desbloqueo`/`solicitud`; no mezclar con lecturas periódicas.
- Campos disponibles: `marcaTiempo`, `tipoEvento`, `origen`, `resultado`, `motivo`, `idEvento`, a veces `idCredencial` como alias.
- Limitaciones: alias no identifica a una persona; la telemetría puede perderse por cola RAM/desconexión/reinicio y se expira por TTL. Sin un registro independiente de tarjetas presentadas, el total no prueba cobertura completa.

### Accesos rechazados

- Filtro principal: `tipoEvento=acceso`, `origen=rfid`, `resultado=rechazado`; desglosar por `motivo` y hora. Si se desea separar rechazo de autorización de fallo de servo, analizar también los eventos `solicitud`, no contar cada uno como un acceso adicional.
- Campos: `motivo`, `idCredencial` (cuando serializador lo permite), `estadoPuerta`, `marcaTiempo`, `idEvento`.
- Limitaciones: UID crudo no se publica; alias `desconocida` no distingue tarjetas desconocidas entre sí. El motivo `autorizacion_cache_offline` identifica el uso de caché, no un rechazo.

### Puerta abierta prolongada

- Filtro: `tipoEvento=puerta`, `motivo=puerta_abierta_prolongada`, `resultado=ejecutado`, `estadoPuerta=abierta`, `origen=borde`. La marca del evento cae después del umbral de 30 s.
- Para estimar duración se pueden correlacionar eventos `puerta_abierta`/`puerta_cerrada` por `marcaTiempo`; no existe un campo explícito de duración ni un timestamp de inicio incluido en el evento de alarma. Si el ESP32 inicia con la puerta ya abierta, la primera lectura puede ser `sensor_conectado`, no `puerta_abierta`, y se pierde ese inicio como evento `puerta`.
- Esto permite reportar que se cruzó el umbral, pero no la duración exacta en cada caso. Un hueco de comunicaciones también dificulta asociar apertura y cierre.

TTL actual propuesto de 30 días elimina registros eventualmente; consulta histórica más antigua que el horizonte retenido no es posible con los datos que la tabla conserva.

## 9. Diferencias, TODOs y riesgos

### Código frente a documentación

1. **`LEEME.md` es la guía operativa más reciente y está de acuerdo** en que `demo_integral_banco` consume delta y no ofrece cierre ni cambios de modo/autocierre por voz. `revision-shadow.md` se marca histórica y su nota superior ya registra la corrección, pero el cuerpo conserva afirmaciones previas de que el firmware físico no consume delta. Ejemplos: [revision-shadow.md](documentacion/revision-shadow.md#L6), [revision-shadow.md](documentacion/revision-shadow.md#L14).
2. **El informe final extenso contiene afirmaciones antiguas**: indica que firmware de campo no procesa delta y menciona intents de vincular/cerrar/cambiar modo/autocierre que no están en el modelo actual. Contrastar con el modelo y handlers activos antes de reutilizar sus tablas/diagramas: [Informe-Final](documentacion/Informe-Final-Practica-4-Grupo-7.md#L35), [Informe-Final](documentacion/Informe-Final-Practica-4-Grupo-7.md#L800).
3. **`INFORME_ESTADO_FIRMWARE.md` previo necesita reemplazo conceptual, no edición en esta tarea**: su captura de `platformio.ini` no incluye los `.cpp` actuales de indicadores/caché en el entorno banco, su apartado de pines precede a la instalación de indicadores y sus secciones de autorización no reflejan el fallback actual. También informa conteos C++ anteriores; el runner actual incluye `cache_autorizaciones`.
4. **README de sensores contradice el código**: dice que en `esp32dev` el UID queda oculto, pero el `main.cpp` imprime el UID sin condición de diagnóstico. Ver [LEEME.md](LEEME.md#L63) y [main.cpp sensores](programas_embebidos/esp32_sensores/src/main.cpp#L75).
5. **No es “solo la última tarjeta”**: el contexto describía la caché como una única tarjeta, pero la capacidad actual es dos entradas por alias. Además, el fallback no se activa para todos los motivos de error de la Lambda, como se detalla en la sección 2.
6. **Modo/autocierre demo pueden divergir**: Shadow/lecturas y eventos Reed banco usan constantes `AUTOMATICO`/10; la consola puede mutar el objeto Controlador. No se debe presentar ese reporte como estado real si la consola cambia la configuración.
7. El escaneo estático de enlaces relativos en Markdown **rastreado** encontró 243 referencias y ningún destino relativo ausente. No verifica enlaces externos, anchors en GitHub ni contenido desplegado. No se ejecutó búsqueda de TODOs que implique tests; la búsqueda literal en fuentes no encontró `TODO`/`FIXME` activos.

### Riesgos de limpieza e integración futura

- **Eliminar carpetas duplicadas:** las cuatro rutas antiguas y los archivos Lambda anteriores ya no están en worktree/índice. Limpiar ramas o historial no equivale a borrar carpetas actuales y podría ser destructivo; no hacerlo sin requerimiento explícito.
- **Eliminar perfiles PlatformIO:** el entorno final banco depende de `demo_integral`, que depende de `diagnostico_integracion`. Los defaults `esp32dev` son las imágenes normales. Otros perfiles están referenciados por la guía o facilitan diagnóstico/calibración; no hay evidencia suficiente para declararlos seguros de borrar. La eliminación debería acompañarse de revisión de comandos/documentación y builds autorizados.
- **Voz para cerrar/modo/autocierre/vincular:** faltan intents y handlers, contrato de órdenes, consumidores físicos en `main.cpp`, pruebas de permisos/expiración/confirmación y operación segura con Reed. El delta actual solo acepta desbloqueo. No habilitar manual por voz si la decisión de producto es solo automático/bloqueado.
- **WiFiManager/portal:** compartir radio con ESP-NOW exige controlar canal/BSSID y evitar que el portal bloquee el autocierre/confirmaciones. No se usa actualmente WiFiManager, Preferences o NVS.
- **Diferencia entre demo y firmware principal:** `demo_integral_banco` usa `DiagnosticoIntegracion.cpp`, controlador marcado simulado con callback a SG90 real y eventos manuales; `esp32dev`/`telemetria_aws` usan `main.cpp`, controlador y enlace físico. Solo la demo compila el consumidor del Shadow. El ensayo físico actual no fue verificado.
- **Estado del cerrojo:** en banco el `reported.estadoCerrojo` se pasa como `DESCONOCIDO` de manera explícita y no hay sensor de posición del pestillo. No cambiarlo a bloqueado/desbloqueado basándose solo en el LED o una orden PWM.
- **AWS no verificado:** el macro de telemetría y archivos locales no demuestran que los certificados estén vigentes, MQTT conecte, permisos existan, credenciales cloud estén en DynamoDB o el evento se haya escrito en `HistorialChapa`.
- **UID y secretos:** UIDs completos están en configuración versionada y el ESP32 de sensores los imprime por serie; deben tratarse como identificadores sensibles y no aparecer en capturas/logs compartidos. La búsqueda de marcadores conocidos de claves/certificados en refs locales no encontró coincidencias, pero no garantiza ausencia de secretos en otros formatos. Los archivos privados ignorados existen localmente y no se inspeccionaron.

### Verificación de esta entrega

Se revisaron archivos y referencias del repositorio, historial de nombres y enlaces relativos. **No se modificó ningún archivo existente, no se ejecutaron compilaciones ni pruebas, no se cargó firmware, no se consultó AWS, y no se hizo `git add` ni commit.** La presencia de artefactos `.pio` preexistentes no constituye una compilación de esta revisión.
