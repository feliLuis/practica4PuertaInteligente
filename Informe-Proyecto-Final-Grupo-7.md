# Proyecto Final — Chapa inteligente: sistema IoT con AWS, Alexa y reportes para la toma de decisiones

**Prototipo de control de acceso con dos ESP32, RFID, salida ultrasónica y telemetría AWS. El banco experimental incorpora autorización RFID en nube, caché temporal y apertura por Alexa. El proyecto cuenta con notebooks de reportes. El portal cautivo sigue sin implementar.**

|  |  |
| --- | --- |
| **Universidad** | Universidad Católica Boliviana “San Pablo” |
| **Carrera** | Ingeniería de Sistemas |
| **Asignatura** | SIS-234 Internet de las Cosas / 2-2026 |
| **Fecha de entrega** | 10 de diciembre de 2026, 17:45 |
| **Repositorio** | [practica4PuertaInteligente](https://github.com/feliLuis/practica4PuertaInteligente) |
| **Grupo** | 7 |
| **Integrantes** | Jesús Ariel Mamani Gutiérrez · Leonardo Koller Mejía · Luis Felipe Velasco López |

> El estado de cada requisito se sustenta en código local, resultados históricos o mediciones identificadas. Los ensayos físicos y el despliegue actual requieren comprobación. [Informe de la Práctica 4](documentacion/Informe-Final-Practica-4-Grupo-7.md) · [Auditoría técnica](AUDITORIA_PROYECTO_FINAL.md)

---

## Resumen ejecutivo

La chapa inteligente distribuye la lectura de Reed, RC522 y HC-SR04 en un ESP32 de sensores. El nodo de control decide el acceso, acciona el SG90 y maneja un buzzer y dos LEDs. `esp32dev` autoriza localmente. El entorno `telemetria_aws` conserva la autorización local y añade publicación MQTT. `demo_integral_banco` incorpora autorización por alias en AWS, una caché temporal y apertura experimental por Alexa.

**Qué agrega a la P4.**

| Área | Novedad |
| --- | --- |
| Red | Conexión STA desde control en los entornos con AWS. Portal cautivo sin implementar. |
| Seguridad local | Caché de dos alias y 180 s en `demo_integral_banco`. |
| Indicadores | Buzzer (1 pitido al abrir, 3 al rechazar, alerta de puerta abierta) y 2 LEDs (desbloqueo y puerta). |
| Salida | HC-SR04 para salir sin tarjeta, con la misma lógica que la tarjeta. |
| Voz | Siete consultas y apertura experimental con `DesbloquearCerrojo`. |
| Reportes | Notebooks con uso por horario, accesos rechazados y puerta abierta prolongada. CSV exportado desde DynamoDB, conteos comprobados y seis gráficos anexados. |
| Calidad | Correcciones trazables de control, telemetría e indicadores. El alcance de RF19 se revisa en §6. |

**Cumplimiento** (detalle en §5.1).

| Requisito | Declarado | Medido | Veredicto |
| --- | --- | --- | --- |
| RF1–RF15 | §1.4 | Pruebas históricas y revisión de código | Parcial, según requisito y entorno |
| RF16 portal cautivo | §2.7 | Sin prueba | Sin implementar |
| RF17–RF18 reportes | §2.14 | Notebook, CSV y seis gráficos; conteos cotejados | RF17 respaldado por las salidas; RF18 documentado como actualización manual, sin medición de latencia |
| RF19 observaciones P4 | §6 | Evidencia técnica y commits | Parcial |
| RNF | §1.5 | Datos históricos acotados | Requiere medición de la maqueta actual |

---

## Contenido

1. [Caso de uso y requerimientos](#1-caso-de-uso-y-requerimientos)
2. [Análisis y diseño](#2-análisis-y-diseño)
3. [Desarrollo e implementación](#3-desarrollo-e-implementación)
4. [Pruebas y validaciones](#4-pruebas-y-validaciones)
5. [Resultados](#5-resultados)
6. [Atención de observaciones de la Práctica 4 (RF19)](#6-atención-de-observaciones-de-la-práctica-4-rf19)
7. [Conclusiones](#7-conclusiones)
8. [Recomendaciones](#8-recomendaciones)
9. [Anexos](#9-anexos)

---

## 1. Caso de uso y requerimientos

### 1.1 Caso de uso: puerta con control de acceso

**Problema.** En ambientes con acceso restringido (un laboratorio, una oficina, un aula con equipos), la llave física se pierde, se copia y no deja registro. Un control por tarjeta resuelve parte del problema, pero deja dos riesgos: la puerta que queda abierta o sin bloquear, y la dependencia de Internet para saber quién puede entrar.

**Solución.** Una cerradura que se comporta como las de control de acceso de una universidad:

- Autoriza por tarjeta RFID y también acepta un pedido de salida con la mano.
- Si alguien desbloquea y **no abre**, la puerta no queda desbloqueada: se bloquea sola a los 10 s.
- Si la puerta se **abre y se cierra**, se bloquea otra vez a los 2 s.
- Si la puerta queda abierta más de 30 s, avisa con el buzzer y registra un evento.
- Si se cae Internet, `demo_integral_banco` puede autorizar un alias que obtuvo una respuesta activa dentro de los últimos 180 s, según el camino de fallo. `esp32dev` se apoya en su lista local.
- El histórico en DynamoDB sirve como fuente para los tres reportes diseñados en §2.14.

**Alcance.** El servo SG90 representa el pestillo. El sistema reporta el ángulo ordenado y conserva `posicionMecanicaConfirmada = false`. Los UID pueden clonarse. La opción de cifrado ESP-NOW está desactivada en ambas cabeceras locales; falta comprobar el estado de las placas cargadas. [Enlace ESP-NOW](compartido/Protocolo/src/EnlaceEspNow.cpp#L58)

**Alcance de la maqueta para la entrega.** Según el equipo, se presenta en modo automático. Para entrar se usan dos tarjetas permitidas o Alexa. Para salir se usa el HC-SR04 o el mismo intento de Alexa, `DesbloquearCerrojo`, con «abre la puerta». Los tres caminos solicitan el mismo movimiento de desbloqueo del SG90. El modo manual quedó fuera de la integración de la maqueta por tiempo; los estados `manual` y `bloqueado` que aparecen en el código y el Shadow describen capacidades del firmware o del contrato, y no se acreditan como modos de la entrega.

### 1.2 Ampliación respecto a la Práctica 4

| Aspecto | Práctica 4 | Proyecto Final | Justificación |
| --- | --- | --- | --- |
| Configuración de red | SSID y clave en cabecera local | Conexión STA con reconexión explícita | RF16 queda sin implementar |
| Indicadores | Ninguno | Buzzer y 2 LEDs | El usuario necesita saber qué pasó sin mirar el monitor serie |
| Salida | Solo tarjeta | HC-SR04 | Salir sin tarjeta, como en una puerta de oficina |
| Sin Internet | Lista fija en `esp32dev` | Lista fija en perfiles normales y caché temporal en el banco experimental | Permite evaluar dos estrategias locales de acceso |
| Voz | Consultas y apertura experimental | Consultas y orden de desbloqueo para el banco | RF5 y RF14 se cubren parcialmente; la vinculación se aprovisiona |
| Reportes | Dos mockups y muestra anonimizada | Notebook con tres reportes y filtros por Thing y fecha | RF17 implementado en el notebook; RF18 documentado con el CSV exportado manualmente |
| Prototipo | Banco de pruebas | Maqueta de puerta | Representar el caso de uso |
| Repositorio | Se reportaron árboles duplicados | Los proyectos vigentes están bajo `programas_embebidos/` | Trazabilidad de código y compilación (§6) |

### 1.3 Justificación de sensores, actuadores y cantidad de objetos

| Componente | Función | Por qué este componente |
| --- | --- | --- |
| Contacto Reed (GPIO27, `INPUT_PULLUP`) | Estado de la puerta | Es lo que permite el autocierre seguro: nunca se bloquea con la puerta abierta |
| Lector RC522 (SPI) | Identificar la tarjeta | Credencial de uso común en control de acceso |
| HC-SR04 | Pedido de salida | Detecta una mano a menos de 10 cm sostenida 0,3 s. Se justifica porque reemplaza al pulsador de salida de una puerta real y no es un LED ni un sensor decorativo |
| Servo SG90 (5 V, GPIO13) | Pestillo de la maqueta | Actuador ≤ 12 V DC. Representa el pestillo en escala |
| Buzzer (GPIO33) | Confirmación y alerta | 1 pitido = abre, 3 pitidos = rechaza, pitido repetido = puerta abierta mucho tiempo |
| LED de desbloqueo (GPIO25) y LED de puerta (GPIO26) | Estado visible | Muestran el estado lógico sin abrir el monitor serie |

**Por qué dos ESP32.** Con un solo ESP32, el WiFi y el MQTT podrían retrasar la lectura de los sensores. El nodo de sensores solo lee y envía por ESP-NOW. El nodo de control decide, mueve el actuador y habla con AWS. Las reglas de seguridad quedan en el nodo que mueve el pestillo, así que siguen funcionando sin Internet.

### 1.4 Requerimientos funcionales

La tabla RF1–RF15 del informe de la Práctica 4 sirve como antecedente de trazabilidad. Las consignas originales de P3/P4 requieren cotejo. RF17 amplía el diseño de reportes de RF15. [Matriz P4](documentacion/Informe-Final-Practica-4-Grupo-7.md#L99)

| ID | Requerimiento del Proyecto Final | Pruebas |
| --- | --- | --- |
| RF-A | Autorizar tarjetas con la nube y rechazar las desactivadas o desconocidas | F1, F2, F11 |
| RF-B | Autocierre a los 10 s sin abrir y rebloqueo a los 2 s tras abrir y cerrar; nunca bloquear con la puerta abierta | F3, F4, F5, N15 |
| RF-C | Alerta de puerta abierta más de 30 s, una sola vez por episodio | F6 |
| RF-D | Salida con HC-SR04 sin repetir mientras la mano se queda | F7, N6 |
| RF-E | En modo `bloqueado`, ni la tarjeta ni el sensor abren | F8 |
| RF-F | Operar hasta 3 minutos sin Internet con tarjetas ya validadas | F9, F10, N11 |
| RF5, RF14 | Cerrar, cambiar modo y autocierre por voz, reflejado en `reported` | F19, F20 |
| RF7, RF9 | Vincular un usuario con un *Thing* por voz, para cualquier usuario y objeto | F16 |
| RF10–RF12 | Almacenar eventos en DynamoDB con sus campos | F21, N12, N13 |
| **RF16** | Portal cautivo (WiFiManager), credenciales persistentes y reapertura con pulsador al encender | F12, F13, F14, F15, N8, N9 |
| **RF17** | Reportes con datos reales y filtros por *Thing* y rango de fechas | F22, F23 |
| **RF18** | Flujo documentado desde DynamoDB hasta los reportes, con su frecuencia de actualización | F24, N14 |
| **RF19** | Atender las observaciones de la revisión de la P4 | §6 |

### 1.5 Requerimientos no funcionales

Cada medición de tiempo se repite **al menos 10 veces** y se informan la media y el máximo. Todo se mide con el **objeto físico**; lo que no se mide se declara **“No verificado”**.

| ID | Atributo | Valor declarado | Prueba |
| --- | --- | --- | --- |
| RNF1 | Estabilidad | ≥ 30 min sin reinicios ni bloqueos, con datos visibles en los reportes | N1 |
| RNF2 | Respuesta local (tarjeta → desbloqueo) | Tiempo tarjeta → servo. Umbrales y medición de 10 repeticiones por definir. | N2 |
| RNF3 | Respuesta por voz (frase → servo) | Tiempo frase → servo. Umbrales y medición de 10 repeticiones por definir. | N3 |
| RNF4 | Exactitud del Reed y de la lectura RFID | Porcentaje de lecturas correctas. Meta y serie de ensayo por definir. | N4, N5 |
| RNF5 | Sensor de salida | 0 falsos disparos a 15 y 20 cm; dispara a 5 y 10 cm | N6 |
| RNF6 | Frecuencia de reporte | Período de 30 s en código. Tolerancia de aceptación por fijar. | N7 |
| RNF7 | Configuración de red | Tiempo hasta conexión a una red nueva. Portal sin implementar. | N8 |
| RNF8 | Credenciales incorrectas o red caída | Vuelve al portal o reintenta como se declara en §2.7 | N9 |
| RNF9 | Reconexión con `desired` pendiente | Se aplica al volver o se descarta si venció | N10 |
| RNF10 | Operación sin conexión | Caché de 180 s, hasta 2 alias | N11 |
| RNF11 | Integridad del almacenamiento | 0 pérdidas y 0 duplicados por `idEvento` | N12 |
| RNF12 | Latencia de almacenamiento | Tiempo de captura a ingreso. Umbrales por definir; existe una muestra histórica de P4. | N13 |
| RNF13 | Actualidad de los reportes | Tiempo entre persistencia y reporte. Actualización bajo demanda; tiempo sin medir. | N14 |
| RNF14 | Lógica automática | Autocierre en 10 s y rebloqueo en 2 s | N15 |
| RNF15 | Seguridad | Sin claves, certificados ni UID completos en el repositorio; usuario sin vincular no lee ni escribe | N16 |
| RNF16 | Mínimo privilegio | Política IoT y roles IAM acotados o justificados | N17 |
| RNF17 | Costo | Estimación mensual comparada partida por partida con la capa gratuita | N18 |
| RNF18 | Alimentación | Servo, buzzer y LEDs a la vez sin reinicios | N19 |
| RNF19 | Calidad del código | Las pruebas automáticas pasan | N20 |

### 1.6 Matriz de trazabilidad

| Requisito | Diseño | Implementación | Prueba |
| --- | --- | --- | --- |
| RF-A, RF-F | §2.6, §2.10 (`CredencialesChapa`) | `chapa-validar-credenciales`, `CacheAutorizacionesRFID` | F1, F2, F9–F11, N11 |
| RF-B, RF-C | §2.6, §2.7 | `ControladorCerradura`, `GestorEnlaceControl` | F3–F6, N15 |
| RF-D | §2.6 | `SensorSalida` y `ControladorCerradura` | F7, N6 |
| RF16 | §2.7 | Sin implementar | F12–F15, N8, N9 |
| RF5, RF7, RF9, RF14 | §2.12, §2.13 | `chapa-skill-alexa` | F16–F20, N3 |
| RF10–RF12 | §2.9, §2.10 | `chapa-almacenar-eventos` | F21, N12, N13 |
| RF17, RF18 | §2.14 | Notebook, filtros y CSV fuente en `reportes/` | F22–F24, N14 |
| RF19 | §6 | Commits indicados en §6 | §6 |

---

## 2. Análisis y diseño

### 2.1 Diagrama de bloques

```mermaid
flowchart LR
    subgraph S["ESP32 de sensores (esp32dev)"]
        REED["Contacto Reed"]
        RFID["Lector RC522"]
        HC["HC-SR04<br/>salida"]

    end
    subgraph C["ESP32 de control (demo_integral_banco)"]
        CTRL["ControladorCerradura<br/>modos y reglas"]
        CACHE["Caché RFID<br/>180 s, 2 alias"]
        IND["IndicadoresLocales"]
        TEL["TelemetriaAWS<br/>MQTT con TLS"]
    end
    SERVO["Servo SG90<br/>pestillo"]
    BUZ["Buzzer"]
    LEDS["LED desbloqueo<br/>LED puerta"]
    REED --> |ESP-NOW| CTRL
    RFID --> |ESP-NOW| CTRL
    HC --> |ESP-NOW| CTRL
    CTRL --> SERVO
    CTRL --> IND
    IND --> BUZ
    IND --> LEDS
    CTRL <--> CACHE
    CTRL --> TEL
```

### 2.2 Diagrama de arquitectura

```mermaid
flowchart LR
    U([Usuario])
    AX["Skill de Alexa<br/>simulador de pruebas"]
    LA["Lambda<br/>chapa-skill-alexa"]
    VB[("DynamoDB<br/>VinculacionesAlexa")]
    subgraph AWS["AWS IoT Core"]
        SH[("Device Shadow<br/>desired / reported")]
        R{{"Regla IoT"}}
    end
    LC["Lambda<br/>chapa-validar-credenciales"]
    CR[("DynamoDB<br/>CredencialesChapa")]
    LE["Lambda<br/>chapa-almacenar-eventos"]
    HI[("DynamoDB<br/>HistorialChapa")]
    CSV["Exportación CSV"]
    NB["Notebook de reportes"]
    OBJ["ESP32 de control"]
    PC["Portal cautivo — propuesto"]
    U -- voz --> AX --> LA
    LA --> VB
    LA -- "Get/UpdateThingShadow" --> SH
    SH -- delta --> OBJ
    OBJ -- reported --> SH
    OBJ -- "solicitud RFID (MQTT)" --> LC
    LC --> CR
    LC -- respuesta --> OBJ
    OBJ -- eventos --> R --> LE --> HI
    HI --> CSV --> NB
    U -. "configura WiFi" .-> PC -.-> OBJ
    U -- consulta --> NB
```

Las flechas de RFID cloud y `delta` aplican a los perfiles de demo. El tema de eventos es `chapa/{Thing}/eventos`; los temas de RFID son `chapa/{Thing}/rfid/solicitud` y `chapa/{Thing}/rfid/respuesta`. El Shadow clásico usa `$aws/things/{Thing}/shadow/update` y `.../update/delta`. [Telemetría](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L134)

### 2.3 Diagrama de circuito

**Pines del ESP32 de control** (según `configuracion.h`):

| Elemento | GPIO | Nota |
| --- | --- | --- |
| Servo SG90 | 13 | Rojo al pin 5V, señal amarilla a GPIO13 y tierra al puente. La señal coincide con el firmware. |
| LED amarillo de desbloqueo | 25 | Resistencia marcada `222`; retorno al puente GND. |
| LED verde de puerta | 26 | Resistencia marcada `222`; retorno al puente GND. |
| Buzzer | 33 | Positivo a GPIO33, negativo al puente GND; modelo y corriente por identificar. |

**Pines del ESP32 de sensores:**

| Elemento | GPIO |
| --- | --- |
| RC522: SS, SCK, MOSI, MISO, RST | 21, 18, 23, 19, 22 |
| Contacto Reed | 27 (`INPUT_PULLUP`; LOW = cerrada) |
| HC-SR04: TRIG, ECHO | 25, 32 | VCC a 5V y retorno a GND. Conexión directa de ECHO a GPIO32 confirmada por el equipo. Comprobar el nivel y usar divisor si ECHO entrega 5 V. |
| Pulsador de reapertura del portal | Sin asignación | Portal sin implementar. |


El [esquema eléctrico de la maqueta](documentacion/Esquema-electrico-maqueta.md) recoge las conexiones declaradas de las dos placas. La señal del servo coincide con el firmware. Queda por verificar el nivel de ECHO.

Las fotos del montaje anterior se excluyeron de las evidencias de la entrega. El esquema se elaboró con las conexiones declaradas del montaje final.

### 2.4 Diagramas de clases

#### 2.4.1 Firmware de los dos ESP32

```mermaid
classDiagram
    class ControladorCerradura {
        +procesarTarjeta()
        +desbloquear()
        +solicitarBloqueo()
        +evaluarAutocierre()
        -puertaSeAbrioDesbloqueado_
        -segundosAutocierre_
    }
    class GestorEnlaceControl {
        +solicitarEstadoReed()
        +confirmarCerrada()
    }
    class CacheAutorizacionesRFID {
        +registrar(alias)
        +vigente(alias)
        +invalidar(alias)
    }
    class IndicadoresLocales {
        +unPitido()
        +tresPitidos()
        +alertaPuerta()
        +ledDesbloqueo(bool)
        +ledPuerta(estado)
    }
    class TelemetriaAWS {
        +iniciar()
        +registrar(Evento)
        +observar(Instantanea)
        +solicitarRFID(alias)
        +recibirOrden()
    }
    class CanalConfiable {
        +enviar()
        +ack()
    }
    class SensorPuerta {
        +leer()
        -antirrebote 100ms
    }
    class LectorRFID {
        +leer()
        -supresion 1500ms
    }
    class SensorSalida {
        +iniciar()
        +actualizar()
    }
    ControladorCerradura --> GestorEnlaceControl
    ControladorCerradura --> IndicadoresLocales
    ControladorCerradura --> CacheAutorizacionesRFID
    ControladorCerradura --> TelemetriaAWS
    GestorEnlaceControl --> CanalConfiable
    SensorPuerta --> CanalConfiable
    LectorRFID --> CanalConfiable
    SensorSalida --> CanalConfiable
```

#### 2.4.2 Funciones Lambda

| Función | Responsabilidad | Funciones representativas |
| --- | --- | --- |
| `chapa-skill-alexa` | Identidad, vínculo, consultas y orden de apertura | `objeto_vinculado`, `cargar_shadow`, `actualizar_deseado`, `atender_intencion` |
| `chapa-validar-credenciales` | Valida el alias y publica la respuesta correlacionada | `tabla_credenciales`, `validar`, `cliente_iot`, `atender_solicitud` |
| `chapa-almacenar-eventos` | Valida y guarda de manera idempotente | `validar_evento`, `retencion_segundos`, `atender_solicitud` |

### 2.5 Diagramas de secuencia

#### 2.5.1 Tarjeta autorizada con Internet en `demo_integral_banco`

```mermaid
sequenceDiagram
    participant T as Tarjeta
    participant S as ESP32 sensores
    participant C as ESP32 control
    participant A as AWS (Lambda y DynamoDB)
    T->>S: presenta la tarjeta
    S->>C: RFID_PRESENTADO (ESP-NOW)
    C->>A: solicitud de credencial (MQTT)
    A-->>C: credencial_activa
    C->>C: registra en la caché (180 s)
    C->>C: servo a desbloqueo, 1 pitido, LED encendido
    C->>A: evento acceso ejecutado
```

#### 2.5.2 Tarjeta sin Internet en `demo_integral_banco`

```mermaid
sequenceDiagram
    participant S as ESP32 sensores
    participant C as ESP32 control
    participant K as Caché
    S->>C: RFID_PRESENTADO
    C->>C: falla de encolado, error_comunicacion o timeout de 16 s
    C->>K: ¿alias vigente (< 3 min)?
    alt vigente
        K-->>C: sí
        C->>C: desbloquea, evento con motivo autorizacion_cache_offline
    else vencido o nuevo
        K-->>C: no
        C->>C: rechaza, 3 pitidos
    end
```

#### 2.5.3 Desbloqueo, autocierre y rebloqueo en el programa principal

```mermaid
sequenceDiagram
    participant C as Controlador
    participant G as GestorEnlaceControl
    participant S as ESP32 sensores
    C->>C: desbloquea y arranca el contador (10 s)
    alt la puerta se abre
        S->>C: ESTADO_REED abierta
        C->>C: cancela el contador
        S->>C: ESTADO_REED cerrada
        C->>C: contador de rebloqueo (2 s)
    end
    C->>G: pedir bloqueo
    G->>S: solicitud de estado Reed
    S-->>G: RESPUESTA_ESTADO
    alt cerrada en menos de 750 ms
        G->>C: confirmado, bloquear
    else abierta, tardía o sin respuesta
        G->>C: cancelar, no bloquea
    end
```

#### 2.5.4 Apertura experimental por voz en el banco

```mermaid
sequenceDiagram
    participant U as Usuario
    participant X as Alexa
    participant L as Lambda skill
    participant H as Shadow
    participant C as ESP32 control
    U->>X: "abre la puerta"
    X->>L: intent y userId
    L->>L: busca el Thing vinculado
    L->>H: desired.orden (id, accion, venceEn)
    H-->>C: delta
    C->>C: descarta si venció o está duplicada, aplica la regla de modo
    C->>H: reported y desired.orden = null
    C->>C: evento con origen voz
```

#### 2.5.5 Almacenamiento y reportes

```mermaid
sequenceDiagram
    participant C as ESP32 control
    participant R as Regla IoT
    participant L as Lambda almacenar
    participant D as DynamoDB
    participant N as Notebook
    C->>R: evento MQTT
    R->>L: invoca
    L->>L: valida enumeraciones y campos
    L->>D: PutItem condicional (attribute_not_exists)
    D-->>N: CSV a través de exportación manual
    N->>N: filtra por Thing y fechas, calcula indicadores
```

El flujo operativo de identidad y acceso a un vínculo existente se describe en §2.12. La exportación manual desde la consola de DynamoDB alimenta `reportes/eventos.csv`; el procedimiento de la entrega está descrito en §3.5.

### 2.6 Lógica de control: modos, reglas y ubicación

| Regla | Descripción | Dónde | Por qué allí |
| --- | --- | --- | --- |
| R1 | El banco desbloquea al recibir una autorización activa; los perfiles normales consultan la lista local | Edge y nube según perfil | La ejecución del servo es local |
| R2 | Tarjeta desactivada o desconocida: no abre, 3 pitidos, evento `rechazado` | Edge | La respuesta debe ser inmediata |
| R3 | Desbloqueado sin abrir: pide bloqueo a los 10 s (rango 5–120 s) | Edge | No puede depender de Internet |
| R4 | Se abre y se cierra tras desbloquear: rebloqueo a los 2 s | Edge | Igual que R3 |
| R5 | Se exige estado Reed válido y cerrado para el bloqueo. El programa principal reconfirma mediante el gestor dentro de 750 ms; el banco usa el estado válido conocido (§3.3). | Edge | Evitar accionar el pestillo con la puerta abierta |
| R6 | Puerta abierta más de 30 s: una alerta y el evento `puerta_abierta_prolongada` | Edge | Aviso local inmediato |
| R7 | HC-SR04 con una mano a menos de 10 cm durante 0,3 s: desbloquea una vez y no repite | Edge | Misma ruta que la tarjeta |
| R8 | Modo `bloqueado`: no abre ni con tarjeta ni con el sensor, y el sensor no genera rechazos | Edge | Una orden de voz también pasa por el controlador |
| R9 | El banco usa una autorización vigente en RAM solo ante los fallos contemplados en §3.3 | Edge | El dispositivo puede seguir funcionando durante un corte acotado |
| R10 | La voz y la lógica automática no se contradicen: toda orden pasa por el mismo `ControladorCerradura` | Edge | Evita conflictos (F20) |

**Distribución de decisiones.** El banco consulta en la nube el estado de la credencial. Las comprobaciones del Reed, la autorización por caché y la actuación del servo se ejecutan en el nodo de control. Véase §5.3.

### 2.7 Arranque y configuración de red

El entorno `esp32dev` de control funciona sin AWS. `telemetria_aws` y los entornos de demostración se conectan en modo estación desde `TelemetriaAWS` con los datos de una cabecera privada. La tarea da hasta 8 s a cada intento y reintenta con intervalo de 30 s. Si el Wi-Fi queda en un canal distinto al de ESP-NOW, desconecta y restaura el canal local. La radio de ambos nodos debe compartir ese canal. RF16 sigue sin implementar. [Configuración y reconexión](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L224)

### 2.8 Especificación del Shadow

**`reported`** (según `ContenidoTelemetriaAWS`):

```json
{
  "state": {
    "reported": {
      "estadoPuerta": "abierta | cerrada | desconocido",
      "estadoCerrojo": "bloqueado | desbloqueado | desconocido",
      "modoOperacion": "manual | automatico | bloqueado",
      "segundosAutocierre": 10,
      "sensoresDisponibles": true,
      "marcaTiempo": 0
    }
  }
}
```

**`desired`** (orden de voz):

```json
{
  "state": {
    "desired": {
      "orden": { "id": "request-id", "accion": "desbloquear", "venceEn": 0 }
    }
  }
}
```

`venceEn` usa milisegundos UTC. El banco acepta `desbloquear`, descarta órdenes vencidas o repetidas y limpia la orden procesada. El perfil `telemetria_aws` publica Shadow sin consumir la orden de voz. El banco agrega `reported.bancoRFID` con información de diagnóstico. Los cambios de modo o segundos de autocierre por voz y la orden vocal de bloqueo están fuera del contrato implementado. [Contenido reportado](programas_embebidos/esp32_control/src/ContenidoTelemetriaAWS.cpp#L139) · [Consumo](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L185)

### 2.9 Frecuencia de reporte y consumo de mensajes

| Mensaje | Frecuencia |
| --- | --- |
| Lectura periódica (`lectura`) | Cada 30 s mientras el Reed sea válido y haya conexión |
| Eventos (acceso, puerta, sensor, voz, solicitud) | Por ocurrencia |
| `reported` del Shadow | Al iniciar/reconectar con instantánea disponible, por cambio y cada 30 s en condiciones de publicación. |

Estimación: 30 s → 2 880 lecturas por día → unas 86 400 al mes por objeto, más los eventos.

### 2.10 Modelo de datos de DynamoDB

| Tabla | Clave de partición | Clave de orden | Uso |
| --- | --- | --- | --- |
| `HistorialChapa` | `nombreObjeto` | `claveEvento` (`<ISO UTC con ms>#<32 hex>`) | Histórico de eventos; TTL de 30 días en `caducidad` |
| `VinculacionesAlexa` | `idUsuario` | — | Qué *Thing* pertenece a cada usuario de Alexa |
| `CredencialesChapa` | `nombreObjeto` | `idCredencial` (alias de la tarjeta, nunca el UID) | Estado `activa` o `revocada` y `venceEn` |

**Campos y valores válidos del historial.**

| Campo | Valores |
| --- | --- |
| `tipoEvento` | `acceso`, `desbloqueo`, `bloqueo`, `puerta`, `sensor`, `modo`, `autocierre`, `lectura`, `solicitud` |
| `origen` | `rfid`, `voz`, `borde`, `nube` |
| `resultado` | `ejecutado`, `rechazado` |
| `estadoPuerta` | `abierta`, `cerrada`, `desconocido` |
| `estadoCerrojo` | `bloqueado`, `desbloqueado`, `desconocido` |
| `modoOperacion` | `manual`, `automatico`, `bloqueado` |
| `motivo` | Texto de hasta 64 caracteres |

La salida ultrasónica aceptada se registra como `tipoEvento=acceso`, `origen=borde`, `resultado=ejecutado`, `motivo=salida_sensor`. No tiene un campo de distancia. La Lambda valida los valores enumerados y permite `motivo` de hasta 64 caracteres. [Control](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L206) · [Validación](aws/lambda/chapa-almacenar-eventos/funcion_lambda.py#L17)

**Patrones de acceso.**

| Patrón | Consulta |
| --- | --- |
| Eventos de un objeto en un rango de fechas | `nombreObjeto = X` y `claveEvento` entre dos instantes ISO, con paginación |
| Rechazos | El rango anterior, filtrando `tipoEvento = acceso` y `resultado = rechazado` |
| Puerta abierta prolongada | Rango, filtrando `motivo = puerta_abierta_prolongada` |
| Vinculación de un usuario | `idUsuario = X` |

No hay índices secundarios: el filtro por tipo, origen y resultado se hace después de leer el rango. Con el volumen de la maqueta es suficiente; con muchos objetos convendría un índice (§8).

### 2.11 Reglas de AWS IoT y funciones Lambda

| Regla / función | Entrada | Acción |
| --- | --- | --- |
| `ReglaEventosChapa` (propuesta local) | `chapa/chapa-inteligente-01/eventos`; selecciona los campos del evento, deriva `nombreObjeto` de `topic(2)` y añade `marcaTiempoIngreso` | Invoca `chapa-almacenar-eventos` |
| Ruta RFID de demo | `chapa/{Thing}/rfid/solicitud`; la Lambda espera también `origenIoT` | `chapa-validar-credenciales` responde en `chapa/chapa-inteligente-01/rfid/respuesta` |

El SQL completo está en la plantilla. El snapshot histórico contiene `ChapaEventosRule` y el tema legado `events`. La regla RFID y las reglas activas requieren comprobación de consola. [SQL propuesto](aws/configuracion/regla-iot.propuesta.json#L12) · [Snapshot histórico](aws/configuracion/desplegado-sanitizado.json#L31)

### 2.12 Vinculación usuario ↔ *Thing*

Alexa entrega `context.System.user.userId`. La Lambda lee por `idUsuario` el vínculo previamente aprovisionado, exige que `nombreObjeto` coincida con `NOMBRE_OBJETO` y verifica el Thing antes de acceder al Shadow. La configuración puede restringir un usuario con `ALEXA_USUARIO_AUTORIZADO`. El alta y la baja por voz, los códigos y el soporte multiobjeto siguen como diseño. [Lambda](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L64) · [Propuesta multiobjeto](documentacion/vinculacion-multiobjeto.md)

### 2.13 Diseño de la skill de Alexa

| Intent | Ejemplo de frase | Efecto |
| --- | --- | --- |
| `DesbloquearCerrojo` | «abre la puerta» | Registra apertura experimental |
| `ConsultarPuerta` | «está cerrada la puerta» | Lee estado de puerta |
| `ConsultarCerrojo` | «está bloqueada la chapa» | Lee estado lógico del cerrojo |
| `ConsultarModo` | «en qué modo está la chapa» | Lee modo |
| `ConsultarAutocierre` | «cuál es el tiempo de autocierre» | Lee segundos de autocierre |
| `ConsultarServo` | «cuál fue la última posición del servo» | Lee ángulo ordenado |
| `ConsultarTarjeta` | «cuál fue la última tarjeta utilizada» | Lee el último alias |
| `ConsultarSensores` | «qué sensores están disponibles» | Lee disponibilidad del Reed |

Modelo local `es-MX`, invocación «chapa inteligente», sin slots ni tipos personalizados. Los intents estándar cubren ayuda, fallback y salida. Las lecturas diferencian estado reportado y órdenes pendientes; para apertura se exige un reporte vigente de hasta 60 s y banco activo. [Modelo](aws/alexa/modelo_interaccion/es-MX.json) · [Lambda](aws/lambda/chapa-skill-alexa/funcion_lambda.py#L161)

### 2.14 Diseño de los reportes

**Herramienta: Jupyter Notebook (Python).** Permite analizar una exportación tabular de forma reproducible.

- Trabaja sobre un **CSV exportado**, por lo que no necesita claves de AWS y **no puede escribir** en las tablas ni en el Shadow.
- El diseño prevé versionar el notebook junto con las consultas reproducibles.
- Permite filtrar por *Thing* y por rango de fechas con pandas sin montar un servidor.
- Limitación asumida: los reportes no se actualizan solos.

**Flujo de datos (RF18).**

```mermaid
flowchart LR
    D[("DynamoDB<br/>HistorialChapa")] --> E["Exportación manual prevista"]
    E --> F["reportes/eventos.csv"]
    F --> N["Notebook<br/>filtros: Thing y fechas"]
    N --> G["Gráficos e indicadores"]
```

**Frecuencia de actualización:** bajo demanda. Cada actualización requiere descargar el histórico y ejecutar el notebook con el nuevo CSV. El tiempo transcurrido entre persistencia y reporte (N14) no se midió en esta entrega.

| Reporte | Decisión que apoya | Consulta | Indicadores |
| --- | --- | --- | --- |
| **Uso por horario** | Definir en qué franjas hay más accesos y cuándo conviene reforzar la vigilancia o el horario de apertura | `tipoEvento = acceso` agrupado por hora local, con `resultado` | Accesos por hora, ejecutados y rechazados, y proporción por origen (`rfid`, `voz`, `borde`) |
| **Accesos rechazados** | Detectar tarjetas vencidas o intentos repetidos y decidir si se revoca o se entrega una tarjeta nueva | `tipoEvento = acceso`, `origen = rfid`, `resultado = rechazado`, desglosado por `motivo` | Rechazos por motivo y por hora; cuántos aceptó la caché sin conexión |
| **Puerta abierta prolongada** | Revisar si una puerta se deja abierta con frecuencia (sensor mal puesto, hábito o falla) | `motivo = puerta_abierta_prolongada` y `puerta_abierta` / `puerta_cerrada` para estimar la duración | Cantidad de alertas por día y duración estimada |

Limitaciones que el reporte debe declarar: el alias no identifica a una persona; la telemetría puede perderse por la cola en RAM o por un corte; el TTL de 30 días borra datos viejos; no hay un campo de duración, solo se estima.


---

## 3. Desarrollo e implementación

### 3.1 Entorno de desarrollo

| Elemento | Detalle |
| --- | --- |
| Firmware | C++ (Arduino) con PlatformIO, dos proyectos: `programas_embebidos/esp32_sensores` (entorno `esp32dev`) y `programas_embebidos/esp32_control` (entorno `demo_integral_banco`) |
| Bibliotecas | `espressif32@7.1.3`, `framework-arduinoespressif32@4.20017.260907`, `MFRC522@1.4.12`, `ESP32Servo@0.13.0` según entorno. El cliente virtual usa `paho-mqtt==2.1.0`. |
| Nube | AWS IoT Core, Lambda (Python), DynamoDB, Alexa Developer Console (simulador *Test*) |
| Reportes | Jupyter Notebook; versiones de pandas y matplotlib por definir cuando exista el notebook. |
| Control de versiones | Git y GitHub; cada integrante con su propia cuenta |

### 3.2 Estructura del repositorio

```text
.
├── aws/
│   ├── alexa/modelo_interaccion/       # modelo es-MX (JSON)
│   ├── configuracion/                  # exportaciones: política IoT, regla, roles, tablas
│   └── lambda/
│       ├── chapa-almacenar-eventos/
│       ├── chapa-skill-alexa/
│       └── chapa-validar-credenciales/
├── compartido/Protocolo/src/           # protocolo ESP-NOW usado por ambos firmwares
├── programas_embebidos/
│   ├── esp32_control/{include,src}/
│   └── esp32_sensores/{include,src}/
├── pruebas/                            # pruebas C++ y Python

├── evidencias/                         # fotos, capturas y video
├── documentacion/
├── documentacion/Informe-Final-Practica-4-Grupo-7.md
└── Informe-Proyecto-Final-Grupo-7.md   # este informe
```

Los proyectos PlatformIO vigentes están bajo `programas_embebidos/`. La guía de montaje, compilación y pruebas está en [LEEME.md](LEEME.md).

### 3.3 Módulos y clases

| Módulo | Responsabilidad |
| --- | --- |
| `ControladorCerradura` | Modos, autocierre, rebloqueo, alerta de puerta abierta y decisiones de acceso |
| `GestorEnlaceControl` | Exige confirmación del Reed (750 ms) en el programa principal |
| `CacheAutorizacionesRFID` | Hasta 2 alias con vigencia de 180 s, en RAM; solo una respuesta `credencial_activa` renueva el plazo |
| `IndicadoresLocales` | Buzzer y LEDs con `millis()`, sin `delay()` |
| `TelemetriaAWS` | Tarea FreeRTOS aparte: cola de 24 eventos, Shadow y MQTT |
| `Protocolo` y `CanalConfiable` | Trama validada, sesiones, ACK y reintentos sobre ESP-NOW |
| `SensorPuerta` y `LectorRFID` | Antirrebote de 100 ms y vigencia de 3 s del Reed; supresión de repetición de 1500 ms |
| `SensorSalida` | Disparo hasta 10 cm sostenido 300 ms; medición cada 60 ms, ECHO hasta 6000 µs y pausa de 3 s. Rearme por retiro o pérdida de eco según estado. |

#### Perfiles de PlatformIO y dependencias de compilación

**Configuración de entrega:** `esp32dev` en el **ESP32 de sensores** y `demo_integral_banco` en el **ESP32 de control**. El primero lee el Reed, el RC522 y el HC-SR04 y comunica las lecturas por ESP-NOW. El segundo es la variante del repositorio que combina servo físico, indicadores, consulta RFID a AWS, caché temporal y apertura experimental por Alexa. El modo presentado es automático. La selección se sustenta en la configuración del proyecto; no se adjuntó un registro del flasheo final.

| Placa | Entorno | Finalidad | Uso en la entrega |
| --- | --- | --- | --- |
| Sensores | `esp32dev` | Lee Reed, RC522 y HC-SR04 desde `main.cpp` y envía por ESP-NOW. La consola no imprime el UID completo. | **Perfil de entrega.** |
| Sensores | `diagnostico` | Mismo proyecto, con `DIAGNOSTICO_UID=1` para diagnosticar lecturas RFID. | Apoyo de laboratorio; fuera de la operación final. |
| Control | `esp32dev` | Control local desde `main.cpp`, lista fija de credenciales, SG90 y lógica local. | Referencia local, sin publicación AWS ni apertura por delta. |
| Control | `telemetria_aws` | Variante normal de `main.cpp` que mantiene la autorización local y activa eventos y `reported` por MQTT/TLS. | Perfil alternativo de telemetría; fuera de la configuración integral. |
| Control | `simulacion` | Habilita la consola y los recorridos simulados; no acciona el servo físico. | Apoyo de pruebas. |
| Control | `calibracion` | Habilita la calibración del recorrido del servo. | Apoyo de montaje. Se sustituye por el perfil de entrega para el funcionamiento normal. |
| Control | `diagnostico_aws` | Punto de entrada `DiagnosticoAWS.cpp`; verifica Wi-Fi y publicación MQTT/TLS. | Diagnóstico aislado de nube. |
| Control | `diagnostico_integracion` | Punto de entrada `DiagnosticoIntegracion.cpp`; base de diagnóstico Reed/AWS. | Base de compilación reutilizada por los perfiles de demo. |
| Control | `demo_integral` | Extiende el diagnóstico de integración, incorpora el controlador y habilita las rutas de demo con actuador simulado. | Prueba integral sin servo físico y base de compilación del banco. |
| Control | `demo_integral_banco` | Extiende `demo_integral`, activa `SG90_BANCO`, restaura la dependencia ESP32Servo e incorpora servo, indicadores y caché RFID. | **Perfil de entrega.** |

La cadena de herencia de PlatformIO en control es `diagnostico_integracion → demo_integral → demo_integral_banco`. Hereda opciones y listas de archivos en compilación: se carga **un solo binario de control**, el último de la cadena. Los dos proyectos también comparten la biblioteca `compartido/Protocolo` y deben usar configuraciones ESP-NOW compatibles. Para el banco, la integración con AWS depende de la configuración privada MQTT/TLS, el mapeo de alias y los recursos de la nube. Los perfiles `esp32dev`, `telemetria_aws`, `simulacion` y `calibracion` comparten la base del proyecto de control, pero no forman parte de esa cadena. [PlatformIO de sensores](programas_embebidos/esp32_sensores/platformio.ini) · [PlatformIO de control](programas_embebidos/esp32_control/platformio.ini)

Los dos caminos de control tienen puntos de entrada distintos. En `esp32dev` y `telemetria_aws`, el gestor de enlace del programa principal solicita una confirmación nueva del Reed para el bloqueo. En el banco el callback de autocierre pasa directamente por el controlador con el estado conocido; no ejecuta el mismo intercambio de reconfirmación de 750 ms descrito para el perfil principal. Esta diferencia se conserva como asunto de integración y prueba posterior. [Gestor de enlace del programa principal](programas_embebidos/esp32_control/src/GestorEnlaceControl.cpp#L126) · [Callback en banco](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L441)

En el banco, el UID se mapea localmente a un alias. Se publica una solicitud con ID de correlación y se espera hasta 16 s. Solo `credencial_activa` renueva la vigencia de 180 s en la caché RAM. El fallback se puede usar por fallo de encolado, timeout o motivo explícito `error_comunicacion`. Una respuesta revocada, inexistente o vencida invalida la entrada. Reiniciar borra la caché. [Flujo de banco](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L231) · [Caché](programas_embebidos/esp32_control/src/CacheAutorizacionesRFID.cpp)

### 3.4 Estado del portal cautivo (RF16)

El firmware revisado conecta desde control con `WiFi.begin` y una cabecera privada. RF16 requiere implementar el portal, persistencia de credenciales y reapertura con pulsador, y validar que se preserven el canal ESP-NOW y el tiempo de respuesta local. [Conexión STA](programas_embebidos/esp32_control/src/TelemetriaAWS.cpp#L224)

### 3.5 Implementación y evidencia de los reportes

El notebook lee `eventos.csv` con `pandas.read_csv`, filtra por `nombreObjeto` y fechas en `America/La_Paz` y produce los tres reportes con matplotlib. Incluye un ejemplo opcional de `Query` paginada de DynamoDB por Thing y rango. La copia con salidas guarda 938 eventos de prueba del 8 al 9 de diciembre de 2026 para `chapa-inteligente-01`: 71 accesos ejecutados, 64 rechazos y 11 alertas prolongadas. Son resultados guardados en el notebook. El CSV adjunto contiene 1.647 filas. Al aplicar el Thing y el filtro del notebook, desde el 8 de diciembre a las 00:00 en `America/La_Paz`, quedan 938 filas y coinciden los tres conteos anteriores. Las seis visualizaciones de la corrida están anexadas en §5.4 y §9. El tiempo de actualización no se midió en esta entrega. [CSV fuente](reportes/eventos.csv) · [Notebook](reportes/reportes_chapa.ipynb) · [Notebook con resultados](reportes/reportes_chapa_con_datos.ipynb)

**Exportación realizada por el equipo.** Abrir `HistorialChapa` en la consola de DynamoDB, consultar los elementos y avanzar por las páginas hasta llegar al final de los resultados que se van a exportar. Luego usar la opción de descarga en CSV y guardar la salida como `reportes/eventos.csv`. En la sesión del equipo, descargar antes de recorrer las páginas daba un archivo parcial. Como control, comparar el número de filas del CSV con el alcance de la consulta y volver a ejecutar el notebook con los filtros deseados. La captura de consola de §9 y el CSV reflejan consultas o ventanas distintas; en el análisis documentado se usaron 938 filas filtradas de las 1.647 exportadas.

### 3.6 Configuración en AWS

| Recurso | Evidencia local e histórica |
| --- | --- |
| Thing | `chapa-inteligente-01` en `us-east-2`, Shadow clásico. |
| Política y regla | Guía local: `PoliticaChapaInteligente` y `ReglaEventosChapa`. El README documenta la política v3 y el permiso de delta. Snapshot histórico: `chapa-inteligente-01-policy` y `ChapaEventosRule`. |
| Tablas | Código y plantillas refieren `HistorialChapa` y `VinculacionesAlexa`; la tercera Lambda consulta `CredencialesChapa` bajo su partición de laboratorio. El snapshot antiguo usa `ChapaHistory` y `AlexaThingBindings`. |
| Lambdas y Alexa | Tres funciones locales en §2.4.2. El modelo `es-MX` se asocia a `chapa-skill-alexa` en la guía. El endpoint y el paquete activo requieren confirmación. |

Las plantillas limitan el dispositivo a su cliente y temas. El rol del historial propone `PutItem` acotado y logs. El rol de Alexa propone acceso al vínculo, DescribeThing y lectura/escritura del Shadow del Thing. El rol de credenciales requiere verificar lectura de `CredencialesChapa` y publicación de respuesta. El snapshot recoge un `PowerUserRole` histórico. La política y los permisos efectivos actuales no se verificaron. [Guía](aws/configuracion/LEEME.md) · [Snapshot](aws/configuracion/desplegado-sanitizado.json) · [Roles propuestos](aws/configuracion/roles-lambda.propuestos.json) · [Revisión documentada](documentacion/revision-aws.md#L70)

La captura de consola muestra `ReglaEventosChapa` activa, el tema `chapa/chapa-inteligente-01/eventos`, su SQL y una acción de tipo Lambda. La vista no identifica el nombre exacto del destino. `HistorialChapa` figura en la consulta del 10/12/2026. [Regla IoT](evidencias/AWS_regla_iot_historial.jpeg) · [Historial DynamoDB](evidencias/F21_eventos_dynamodb.jpeg)

### 3.7 Configuración en Alexa

El procedimiento documentado consiste en configurar la skill en español de México, importar `aws/alexa/modelo_interaccion/es-MX.json`, compilar el modelo, asociar el endpoint de `chapa-skill-alexa` y probar en la pestaña Test con un usuario ya vinculado. Validar primero consultas y después la escritura de una orden en el banco. [Guía de Alexa](aws/alexa/LEEME.md#L70)

### 3.8 Credenciales y secretos

- Los certificados, el SSID y la clave WiFi viven en archivos ignorados por Git; el repositorio solo contiene plantillas `*.ejemplo.h`.
- Las tarjetas se identifican con un **alias**; el UID completo no se publica en MQTT ni en DynamoDB.
- En sensores, el perfil normal omite la impresión del UID completo. El perfil diagnóstico puede imprimirlo. Control conserva UID de laboratorio en la lista local. Revisar capturas antes de anexarlas. [Firmware de sensores](programas_embebidos/esp32_sensores/src/main.cpp#L75)
- `.gitignore` excluye certificados, claves y cabeceras privadas. La auditoría acotada por patrones no halló marcadores de claves privadas o identificadores AKIA/ASIA en archivos versionables e historial alcanzable. N16 requiere revisar también las evidencias visuales. [Auditoría](AUDITORIA_PROYECTO_FINAL.md#7-repositorio-y-documentación)

### 3.9 Compilación, carga y despliegue

```bash
# Firmware de sensores
pio run -d programas_embebidos/esp32_sensores -e esp32dev -t upload
# Firmware de control
pio run -d programas_embebidos/esp32_control -e demo_integral_banco -t upload
# Pruebas automáticas
python pruebas/ejecutar_pruebas.py
python -m unittest discover -s pruebas -p "test_*.py" -v
```

Para despliegue, la guía manual usa una copia local de los parámetros de ejemplo, genera plantillas, configura Thing y certificados privados, crea las tablas y el TTL, empaqueta las Lambda con su handler, aplica roles y permisos de invocación, y vincula la regla IoT y el modelo de Alexa. El generador prepara archivos locales. [Guía de despliegue](aws/configuracion/LEEME.md#L42)

### 3.10 Fragmentos clave

| Fragmento de código | Qué demuestra |
| --- | --- |
| [Autocierre y confirmación](programas_embebidos/esp32_control/src/ControladorCerradura.cpp#L78) | El contador usa 10 s si la puerta no abrió y 2 s si abrió y volvió a cerrar; el gestor exige confirmación Reed antes del bloqueo. |
| [Caché temporal](programas_embebidos/esp32_control/src/CacheAutorizacionesRFID.cpp#L7) | La edad se calcula por diferencia de marcas de tiempo, con capacidad de dos alias y vencimiento independiente. |
| [Orden de voz en el banco](programas_embebidos/esp32_control/src/DiagnosticoIntegracion.cpp#L172) | Comprueba identificador y vencimiento, evita duplicados y remite la apertura al controlador. |
| [Filtro de salida](programas_embebidos/esp32_sensores/src/SensorSalida.cpp#L1) | Exige presencia sostenida y retiro para rearmar, reduciendo aperturas repetidas. |

### 3.11 Buenas prácticas aplicadas

- Los temporizadores de control usan `millis()`. La medición ultrasónica usa `pulseIn` con timeout de 6 ms.
- El banco aplica las órdenes de voz por el controlador local.
- La Lambda de almacenamiento valida el evento y deduplica mediante escritura condicional.
- La telemetría usa alias para identificar las credenciales y las cabeceras privadas se mantienen fuera de Git.

---

## 4. Pruebas y validaciones

La [guía de pruebas de la maqueta](GUIA_PRUEBAS_MAQUETA.md) conserva los 44 IDs del plan y especifica entorno, procedimiento, criterio y evidencia para cada corrida.

Los resultados se clasifican por el tipo de evidencia. El equipo comunicó las comprobaciones cualitativas de RFID y buzzer. Los ensayos simulados y los registros de la Práctica 4 se mantienen como antecedentes. Por el tiempo disponible, la entrega no incluye fotografías, videos, logs de la sesión física final ni una serie nueva de mediciones instrumentadas. Los casos sin respaldo suficiente se consignan por separado.

| Casos del informe | Resultado de cierre | Evidencia y alcance |
| --- | --- | --- |
| F1 | **Observado por el equipo.** Las dos tarjetas permitidas se probaron por separado y ambas desbloquearon la maqueta. | Comprobación cualitativa comunicada por el equipo. Sin captura nueva, correlación MQTT ni tiempo medido de cada intento. |
| F2 | **Observado por el equipo, caso de tarjeta desconocida.** Se presentó una tarjeta de crédito y la maqueta permaneció bloqueada. | La observación cubre la ausencia de apertura. Sin captura para atribuir el motivo exacto del rechazo ni medir o contar los pitidos de ese intento. |
| Indicadores (F1/F2/F6) | **Buzzer audible y útil como aviso local**, según el equipo. | Los patrones están definidos en el código; frecuencia, número de pitidos por caso y aviso prolongado quedan sin medir en la maqueta final. |
| F3–F6 | **Sin verificación física final.** | Lógica de autocierre, bloqueo y alerta en fuentes, pruebas con sustitutos y capturas históricas. Los 10 s y 2 s son parámetros, sin serie física nueva. |
| F7–F8 | **F7 sin verificación física documentada. F8 fuera del modo presentado.** | La salida HC-SR04 está integrada en código; la entrega se describe en automático. |
| F9–F11 | **Sin comprobación física específica de caché, vencimiento y revocación.** | Implementación y pruebas con sustitutos. Los reportes incluyen entradas clasificadas como caché y sirven como evidencia de esos registros históricos. |
| F12–F16 | **Sin implementar en el alcance entregado.** | Portal cautivo (F12–F15) y vinculación por voz (F16). La configuración admite un vínculo previo. |
| F17–F18 | **Evidencia parcial en el simulador de Alexa.** | Se observan consulta de puerta y aceptación de una solicitud de apertura. No se adjuntó una captura sincronizada de la orden y el movimiento físico ni el registro de las siete consultas. |
| F19–F20 | **F19 sin implementar; F20 sin verificación física final.** | El cierre y los cambios de modo/autocierre por voz quedaron fuera. La interacción con la lógica automática se describe en el diseño y pruebas locales. |
| F21 | **Persistencia respaldada parcialmente.** | Captura de `HistorialChapa` y CSV. Sin cruce individual de F1–F10 ni prueba real de deduplicación. |
| F22–F24 | **Tres reportes respaldados por notebook, CSV y gráficos.** | Filtros implementados y conteos corroborados con la ventana guardada. Exportación manual descrita en §3.5. Sin prueba independiente de filtros alternativos ni medición de actualización. |
| N1–N20 | **Validación parcial.** | Constantes de diseño, evidencia de AWS y resultados históricos. Por tiempo no se adjuntaron mediciones físicas de esta entrega ni se ejecutó una batería nueva de pruebas automáticas. |

Los grupos anteriores conservan las referencias del borrador; el archivo entregado no incluía el listado de procedimientos F/N completo. Los casos reproducibles están en el [ejecutor C++](pruebas/ejecutar_pruebas.py), las [pruebas AWS/Alexa](pruebas/test_integracion_aws.py) y la [auditoría de fuentes](AUDITORIA_PROYECTO_FINAL.md#6-pruebas).

## 5. Resultados

### 5.1 Cumplimiento por área

| Área | Resultado sustentado |
| --- | --- |
| Acceso e indicadores | El equipo observó apertura con dos tarjetas autorizadas, ausencia de apertura con una tarjeta de crédito y aviso audible del buzzer. No se adjuntó evidencia de esa sesión por tiempo. |
| Banco experimental | Perfil de entrega de control con RFID por alias, caché y apertura por delta implementados. Los ensayos de vigencia de caché, reconexión y tiempos del servo quedaron sin documentar en la maqueta final. |
| Alexa | Consulta y apertura experimental en modelo y Lambda; vinculación previa a un Thing. Cierre, configuración y alta vocal sin implementar. |
| AWS | Contrato y plantillas locales disponibles. Existe persistencia documentada en la revisión histórica de P4. Estado activo por contrastar. |
| Portal y reportes | RF16 sin implementar. Notebook con tres reportes y resultados guardados; CSV cotejado, gráficos anexados y exportación manual descrita. Actualización bajo demanda; tiempo no medido. |
| Observaciones P4 | Correcciones técnicas con trazabilidad parcial. Véase §6. |

### 5.2 Resultados históricos reutilizables

P4 registró 91/91 casos C++, 25/25 casos Python y 6/6 compilaciones de esa etapa. En otra revisión, el README registra 113 casos C++ aprobados y 42 pruebas Python aprobadas de 43, con una omitida. El histórico de P4 reportó 31 lecturas y una diferencia de 0,695–2,413 s entre captura e ingreso. Esa diferencia sirve como antecedente de persistencia y queda separada de la latencia tarjeta → servo o frase → servo. [Resultado P4](documentacion/Informe-Final-Practica-4-Grupo-7.md#L975) · [Revisión posterior](LEEME.md#L149)

### 5.3 Distribución Edge y nube

El nodo de control conserva los temporizadores, la interdicción de bloqueo con Reed abierto y la actuación del servo. La nube aporta autorización por alias en el banco, persistencia, consultas de voz y órdenes experimentales. Esta distribución permite que `esp32dev` decida localmente durante una pérdida de Internet y que el banco recurra a autorizaciones previas dentro de una ventana acotada. El historial y la telemetría mejoran la observación del sistema cuando hay conectividad.

### 5.4 Resultados de los tres reportes

Las figuras usan la ventana del Thing `chapa-inteligente-01` del 8 de diciembre de 2026 a las 16:03 al 9 de diciembre a las 18:06, hora de Bolivia. La distribución describe las sesiones de prueba.

![Reporte 1. Accesos ejecutados por hora](reportes/reportes_img/r1_uso_por_hora.jpeg)

**Uso por horario.** El notebook registró 71 accesos ejecutados: 53 entradas por tarjeta autorizada en nube, 11 entradas por caché y 7 salidas por sensor. La hora con más actividad de prueba fue las 16:00, con 36 accesos.

![Reporte 2. Rechazos por motivo](reportes/reportes_img/r2_rechazos_motivo.jpeg)

**Accesos rechazados.** De 64 rechazos, 22 se atribuyen a credencial no autorizada y 42 a fallos técnicos. Esta distinción permite revisar conectividad y manejo de solicitudes por separado de la validez de las tarjetas.

![Reporte 3. Duración de las aperturas y umbral de alerta](reportes/reportes_img/r3_duracion.jpeg)

**Puerta abierta prolongada.** Se registraron 11 alertas. El notebook emparejó 50 aperturas con sus cierres y estimó una media de 11,7 s y un máximo de 126,1 s. Las alertas emitidas y las duraciones reconstruidas se calculan a partir de registros distintos; el gráfico de duración marca el umbral de 30 s.

## 6. Atención de observaciones de la Práctica 4 (RF19)

La tabla recoge aspectos señalados en el borrador y ajustes técnicos identificables. La lista exacta del evaluador requiere cotejo con el acta o las observaciones originales.

| Aspecto | Corrección o evidencia disponible | Estado |
| --- | --- | --- |
| Estructura y pruebas | Dos proyectos PlatformIO, biblioteca compartida y runner local. Commits `2f569d9` y `aad8e53`. | Trazable |
| Control y enlace local | Confirmación Reed, bloqueo automático y ESP-NOW. Commit `77797d9`. | Código y pruebas simuladas |
| Telemetría y trazabilidad AWS | Publicación MQTT y documentación de verificación. Commits `122d5a5`, `76b3195` y `1203c7a`. | Evidencia histórica parcial |
| Indicadores | LEDs y buzzer. Commit `5b15c6d`. | Código local; prueba física por respaldar |
| Esquema del circuito | Esquema de ambas placas a partir del cableado declarado. | Verificar nivel de ECHO, adaptación y valores en la maqueta |
| Nombres y privilegios AWS | Tabla de diferencias en §3.6 y revisión del paquete/roles documentados. | Falta cotejar exportación vigente |

## 7. Conclusiones

El código distribuye las funciones de forma que la lectura de sensores y la actuación se mantengan en los ESP32, mientras AWS aporta histórico y servicios remotos. El controlador dispone de autocierre, rebloqueo condicionado por el Reed y salida con HC-SR04. La distinción entre la lista local de `esp32dev` y la autorización de nube con caché de `demo_integral_banco` permite describir qué acceso conserva cada perfil ante una falla de Internet.

El equipo observó que las dos tarjetas autorizadas desbloqueaban la maqueta, que la tarjeta de crédito probada no la abría y que el buzzer aportaba retroalimentación audible. Estas observaciones cualitativas se incluyen sin atribuirles mediciones o capturas que el equipo no pudo adjuntar por tiempo. Los registros de AWS, el CSV y las seis figuras permiten sustentar la persistencia y el análisis de datos en el período reportado. La maqueta se entrega en automático; el portal cautivo, el modo manual integrado y la vinculación, cierre o cambios de parámetros por voz quedaron fuera del alcance alcanzado.

## 8. Recomendaciones

- Registrar el entorno cargado en cada placa y medir con la maqueta los tiempos de autocierre, rebloqueo, respuesta del servo y operación con corte de Internet.
- Cotejar el esquema eléctrico, la alimentación y el divisor de ECHO con el montaje, y comprobar cifrado ESP-NOW y roles efectivos del banco.
- Si se retoma RF16, preservar el canal ESP-NOW durante la configuración de red. En reportes, registrar la duración de una actualización manual completa y verificar los filtros con ventanas de control.
- **Limpieza de entornos.** Primero congelar y probar los dos perfiles de entrega. Después inventariar qué entornos usan la guía, las pruebas y los comandos de compilación. Conservar como diagnósticos los que sigan siendo útiles y desactivar o retirar los redundantes solo después de desacoplar o preservar las bases que necesita `demo_integral_banco`. Unificar la lógica de bloqueo del programa principal y el banco antes de reducir los puntos de entrada y volver a compilar y probar los perfiles que se conserven.
- El SG90 representa un pestillo y la telemetría registra la orden de posición. La caché es volátil y una revocación remota puede quedar sin conocerse hasta recuperar acceso a AWS o vencer la autorización.

## 9. Anexos

- [Guía de pruebas y checklist de cierre](GUIA_PRUEBAS_MAQUETA.md)
- [Esquema eléctrico de control y sensores](documentacion/Esquema-electrico-maqueta.md)
- [CSV fuente de los reportes](reportes/eventos.csv)

- [Auditoría técnica y matriz de 64 pendientes](AUDITORIA_PROYECTO_FINAL.md)
- [Informe de la Práctica 4 e índice E01–E22](documentacion/Informe-Final-Practica-4-Grupo-7.md#81-índice-de-evidencias-e01e22)
- [F17/F18 — Simulador Alexa](evidencias/F17_consultas_alexa.jpeg). Consulta de puerta cerrada y solicitudes de apertura reconocidas. El JSON de la consola contiene identificadores de sesión/usuario. Ocultarlos si se inserta la captura en una versión pública.
- [Shadow base del Thing](evidencias/F18_shadow_reportado.jpeg). Muestra el formato anterior y el estado reportado de puerta cerrada, cerrojo bloqueado y modo automático. Se incluye como referencia de estructura, sin asociarlo a la ejecución de F18.
- [F21 — Consulta de HistorialChapa](evidencias/F21_eventos_dynamodb.jpeg). La consola mostró 1.761 elementos devueltos en la consulta del 10/12/2026. El CSV del notebook corresponde a su propia ventana y filtros.
- [Regla IoT de historial](evidencias/AWS_regla_iot_historial.jpeg). Regla activa, tema, SQL y acción de tipo Lambda. La captura incluye el ARN con identificador de cuenta.
- **Registros históricos de Práctica 4.** La [consola RFID](evidencias/pruebaRFID.jpeg) registra un acceso autorizado y una orden de desbloqueo. La [consola de autocierre](evidencias/pruebaAutocierre.jpeg) registra el inicio del temporizador y una orden PWM de bloqueo; también muestra episodios de pérdida y recuperación del sensor. Son registros de la versión anterior y no incluyen una medición física de los tiempos del montaje final.
- Figuras complementarias del Thing `chapa-inteligente-01`, del 8 al 9 de diciembre de 2026 (hora de Bolivia).

  ![Accesos por día de la semana y hora](reportes/reportes_img/r1_mapa_calor.jpeg)

  ![Accesos rechazados por hora y causa](reportes/reportes_img/r2_rechazos_hora.jpeg)

  ![Alertas de puerta abierta prolongada por hora](reportes/reportes_img/r3_alertas_hora.jpeg)
- [Configuración AWS de referencia](aws/configuracion/LEEME.md) y [modelo de Alexa](aws/alexa/modelo_interaccion/es-MX.json)

