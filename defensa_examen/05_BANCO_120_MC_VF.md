# 05 — Banco de 120 preguntas (opción múltiple y verdadero/falso)

> Distribución: A) IoT Core 15 · B) Políticas 12 · C) Shadow 18 · D) DynamoDB 12 · E) Lambda 10 · F) IoT Rules 8 · G) Alexa 10 · H) ESP-NOW 10 · I) CanalConfiable+Protocolo 10 · J) Firmware 15.
> Cada respuesta remite al archivo/línea cuando aplica. En defensa, di el número y el porqué.

---

## A) IoT Core (15)

**A01.** En AWS IoT, ¿cuál es la relación correcta entre Thing, certificado y política?
- A) El certificado es el Thing y la política es el certificado.
- B) El Thing es la representación lógica; el certificado autentica el handshake; la política autoriza acciones.
- C) La política autentica y el certificado autoriza.
- D) Los tres son lo mismo con nombres distintos.
**Resp:** B
**Justificación:** El Thing es el objeto (`chapa-inteligente-01`); el certificado X.509 prueba identidad en TLS; la política IoT concede connect/publish/subscribe.

**A02.** ¿Qué valor usa el firmware como Client ID MQTT?
- A) La MAC del ESP32.
- B) `chapa-inteligente-9000`.
- C) `chapa-inteligente-01`.
- D) El `idEvento`.
**Resp:** C
**Justificación:** `ConfiguracionAWS::NOMBRE_OBJETO = "chapa-inteligente-01"` (`configuracion_recursos_aws.h`).

**A03.** ¿En qué puerto se conecta MQTT con TLS mutuo?
- A) 1883
- B) 8883
- C) 443
- D) 80
**Resp:** B
**Justificación:** `puertoMQTT: 8883` en `parametros.ejemplo.json`.

**A04.** ¿Qué transporte usan los dos ESP32 entre sí?
- A) MQTT sobre TLS.
- B) HTTP.
- C) ESP-NOW.
- D) Bluetooth clásico.
**Resp:** C
**Justificación:** Cada nodo tiene `EnlaceEspNow` y `CanalConfiable`; no hay broker entre placas.

**A05.** ¿A qué tópico publica el control los eventos de negocio?
- A) `$aws/things/chapa-inteligente-01/shadow/update`
- B) `chapa/chapa-inteligente-01/eventos`
- C) `chapa/chapa-inteligente-01/rfid/solicitud`
- D) `chapa/inteligente/telemetria`
**Resp:** B
**Justificación:** La regla lee `FROM 'chapa/chapa-inteligente-01/eventos'` (`regla-iot.propuesta.json`).

**A06.** ¿Qué garantiza QoS 1?
- A) Exactamente una entrega.
- B) Al menos una entrega, con posible duplicado.
- C) Cero pérdidas siempre.
- D) Escritura confirmada en DynamoDB.
**Resp:** B
**Justificación:** QoS 1 = at-least-once; por eso la Lambda deduplica.

**A07.** ¿Qué produce IoT Core cuando `desired` difiere de `reported`?
- A) Un correo.
- B) Un mensaje en `.../shadow/update/delta`.
- C) Una fila en DynamoDB.
- D) Un reinicio del ESP32.
**Resp:** B
**Justificación:** Shadow calcula y publica el delta; solo `demo_integral_banco` lo consume.

**A08.** En la regla SQL, ¿qué devuelve `topic(2)` para `chapa/chapa-inteligente-01/eventos`?
- A) `chapa`
- B) `eventos`
- C) `chapa-inteligente-01`
- D) El `idEvento`.
**Resp:** C
**Justificación:** Los niveles se cuentan desde 1; el segundo es el nombre del objeto.

**A09.** ¿Qué representa `timestamp()` en la regla?
- A) La hora del dispositivo.
- B) La hora de ingreso en IoT Core.
- C) El tiempo activo del ESP32.
- D) El vencimiento del certificado.
**Resp:** B
**Justificación:** Se guarda como `marcaTiempoIngreso`, distinta de `marcaTiempo` del dispositivo.

**A10.** ¿Qué componente representa al dispositivo en IoT Core?
- A) La tabla `HistorialChapa`.
- B) El Thing `chapa-inteligente-01`.
- C) La skill de Alexa.
- D) El rol `RolSkillAlexaChapa`.
**Resp:** B
**Justificación:** `configuracion_recursos_aws.h` define `NOMBRE_OBJETO` como Thing/Client ID.

**A11.** ¿Qué significa `update/accepted`?
- A) Que el servo se movió.
- B) Que el Shadow almacenó el documento.
- C) Que DynamoDB escribió la fila.
- D) Que Alexa autorizó al usuario.
**Resp:** B
**Justificación:** Es confirmación de almacenamiento del Shadow, no de movimiento (`revision-shadow.md:49`).

**A12.** ¿El firmware del control procesa `update/accepted`?
- A) Sí, siempre.
- B) Solo en `esp32dev`.
- C) No; no lo consume.
- D) Solo si `DEMO_INTEGRAL`.
**Resp:** C
**Justificación:** `estabilidad-firmware.md:35`: no se inventan mensajes `[SHADOW]` de aceptación.

**A13.** ¿Cuál es la región configurada?
- A) `us-east-1`
- B) `us-west-2`
- C) `us-east-2`
- D) `eu-west-1`
**Resp:** C
**Justificación:** `REGION "us-east-2"` en `configuracion_recursos_aws.h`.

**A14.** ¿Por qué se usa MQTT y no HTTP para telemetría?
- A) Porque HTTP no soporta TLS.
- B) Porque MQTT es publicación/suscripción, ligero y mantiene conexión.
- C) Porque MQTT garantiza exactly-once.
- D) Porque HTTP no funciona en ESP32.
**Resp:** B
**Justificación:** MQTT reduce overhead y permite suscripciones (respuesta RFID, delta).

**A15.** ¿Qué comparten ESP-NOW y WiFi en el ESP32?
- A) La pila TCP/IP.
- B) El radio y, por tanto, el canal.
- C) El certificado X.509.
- D) La tabla DynamoDB.
**Resp:** B
**Justificación:** Si el AP cambia de canal, ESP-NOW puede fallar (`estabilidad-firmware.md:43-44`).

---

## B) Políticas (12)

**B01.** ¿Un certificado X.509 concede permisos de publicación?
- A) Sí, por sí solo.
- B) No; solo autentica; los permisos los da la política.
- C) Sí, si es RSA.
- D) Solo en el puerto 8883.
**Resp:** B
**Justificación:** Certificado = identidad; política IoT = autorización.

**B02.** ¿Sobre qué recurso se concede `iot:Connect`?
- A) `topic/...`
- B) `client/chapa-inteligente-01`
- C) `thing/...`
- D) `role/...`
**Resp:** B
**Justificación:** La plantilla usa `...:client/chapa-inteligente-01`.

**B03.** ¿Qué publica como mínimo la política "solo telemetría"?
- A) Todos los tópicos.
- B) Solo `eventos` y `$aws/things/.../shadow/update`.
- C) Solo `rfid/respuesta`.
- D) Solo `$aws/.../shadow/get`.
**Resp:** B
**Justificación:** `politica-iot.solo-telemetria.propuesta.json:9-16`.

**B04.** Para suscribirse, ¿qué acción y recurso se usan?
- A) `iot:Publish` sobre `topic/...`
- B) `iot:Subscribe` sobre `topicfilter/...`
- C) `iot:Connect` sobre `client/...`
- D) `iot:Receive` sobre `thing/...`
**Resp:** B
**Justificación:** Subscribe usa `topicfilter`; Receive acompaña a la suscripción.

**B05.** ¿Qué principio aplica la política del dispositivo?
- A) Acceso total para simplificar.
- B) Mínimo privilegio por tópico y cliente exacto.
- C) Solo IAM.
- D) Cifrado simétrico.
**Resp:** B
**Justificación:** Concede únicamente los tópicos que el firmware usa.

**B06.** ¿Qué política corresponde al dispositivo físico en la auditoría?
- A) La de laboratorio con todas las suscripciones.
- B) La de solo telemetría.
- C) La del rol de Lambda.
- D) La de Alexa.
**Resp:** B
**Justificación:** `revision-shadow.md:25-27`: la de suscripciones es del laboratorio aislado.

**B07.** ¿Crear una política crea el Thing?
- A) Sí.
- B) No; son recursos independientes.
- C) Solo si se llama igual.
- D) Solo en `us-east-2`.
**Resp:** B
**Justificación:** Si el Thing/certificado no existe, `Connect` falla aunque la política sea correcta.

**B08.** ¿Cuál es la diferencia entre política IoT y rol IAM?
- A) Ninguna.
- B) IoT autoriza al cliente MQTT; IAM autoriza a servicios AWS entre sí.
- C) IAM autentica dispositivos.
- D) IoT crea tablas DynamoDB.
**Resp:** B
**Justificación:** `RolAlmacenarEventosChapa` permite a Lambda escribir en DynamoDB; la política IoT no.

**B09.** ¿Quién publica en `rfid/respuesta`?
- A) El ESP32 de sensores.
- B) La Lambda `chapa-validar-credenciales`.
- C) Alexa.
- D) La regla IoT.
**Resp:** B
**Justificación:** `funcion_lambda.py:90-91` publica la respuesta con QoS 1.

**B10.** ¿Qué tópico debe suscribir el banco para recibir órdenes de voz?
- A) `.../shadow/get`
- B) `.../shadow/update/delta`
- C) `.../eventos`
- D) `.../rfid/solicitud`
**Resp:** B
**Justificación:** `demo_integral_banco` consume `update/delta` (`revision-shadow.md:6`).

**B11.** ¿Nombre de la política en las plantillas?
- A) `chapa-inteligente-01-policy`
- B) `PoliticaChapaInteligente`
- C) `ChapaEventosRule`
- D) `RolSkillAlexaChapa`
**Resp:** B
**Justificación:** `parametros.ejemplo.json`. `chapa-inteligente-01-policy` es del despliegue histórico.

**B12.** ¿Por qué es riesgoso usar `Resource: "*"`?
- A) Porque cuesta más.
- B) Porque permite publicar/suscribir a tópicos ajenos (viola mínimo privilegio).
- C) Porque desactiva TLS.
- D) Porque borra el Thing.
**Resp:** B
**Justificación:** La política debe limitar tópicos y cliente exactos.

---

## C) Shadow (18)

**C01.** ¿Qué secciones tiene el documento Shadow?
- A) `input`, `output`, `log`.
- B) `state.reported`, `state.desired`, `state.delta`.
- C) `device`, `cloud`, `sync`.
- D) `read`, `write`, `delete`.
**Resp:** B
**Justificación:** `delta` lo calcula IoT Core a partir de `desired` y `reported`.

**C02.** ¿Qué es `delta`?
- A) La diferencia entre `desired` y `reported`.
- B) La suma de eventos.
- C) El TTL de DynamoDB.
- D) El certificado del Thing.
**Resp:** A
**Justificación:** Es la discrepancia que IoT Core publica para reconciliar.

**C03.** ¿Qué significa `reported`?
- A) Lo que la nube ordena.
- B) Lo que el dispositivo reporta (última instantánea).
- C) Lo que Alexa interpreta.
- D) La clave de DynamoDB.
**Resp:** B
**Justificación:** El control publica `state.reported` al cambiar o cada 30 s.

**C04.** ¿Qué significa `desired`?
- A) Una ejecución confirmada.
- B) Una solicitud de la nube al dispositivo.
- C) Un evento histórico.
- D) Un error de TLS.
**Resp:** B
**Justificación:** `desired.orden` es una solicitud, no una ejecución (`revision-shadow.md:62`).

**C05.** ¿`update/accepted` confirma movimiento del servo?
- A) Sí.
- B) No; confirma almacenamiento del Shadow.
- C) Solo en `demo_integral_banco`.
- D) Solo si `version` es 0.
**Resp:** B
**Justificación:** No hay realimentación mecánica (`revision-shadow.md:49`).

**C06.** ¿Qué es `estadoCerrojo`?
- A) Una medición del pestillo.
- B) La última orden PWM estimada.
- C) El estado del Reed.
- D) La versión del Shadow.
**Resp:** B
**Justificación:** `CONTRATO_DATOS.md` y comentario en `ControladorCerradura.cpp:132`.

**C07.** ¿Qué mide el Reed?
- A) La posición del pestillo.
- B) La puerta abierta/cerrada.
- C) La corriente del servo.
- D) La señal WiFi.
**Resp:** B
**Justificación:** No hay sensor de cerrojo; el Reed es de puerta.

**C08.** ¿Cuándo es `sensoresDisponibles = true`?
- A) Siempre que haya WiFi.
- B) Si hay lectura Reed de menos de 3000 ms.
- C) Si Alexa está conectada.
- D) Si el servo está adjunto.
**Resp:** B
**Justificación:** `CONTRATO_DATOS.md`; vigencia `ESPERA_SENSOR_MS=3000`.

**C09.** ¿Para qué envía la Lambda de Alexa la `version` en `update_thing_shadow`?
- A) Para cifrar.
- B) Para concurrencia optimista.
- C) Para elegir tabla.
- D) Para el TTL.
**Resp:** B
**Justificación:** Evita pisar cambios concurrentes (`funcion_lambda.py:119-131`).

**C10.** ¿Qué error indica conflicto de versión?
- A) `ResourceNotFoundException`
- B) `ConflictException`
- C) `AccessDeniedException`
- D) `ThrottlingException`
**Resp:** B
**Justificación:** La Lambda devuelve "vuelve a intentarlo" (`funcion_lambda.py:128-129`).

**C11.** ¿Valores del Shadow inicial propuesto?
- A) Puerta abierta, cerrojo bloqueado.
- B) Puerta y cerrojo `desconocido`, modo `automatico`, autocierre 10, sensores `false`.
- C) Todo `null`.
- D) Puerta cerrada, cerrojo desbloqueado.
**Resp:** B
**Justificación:** `shadow-inicial.propuesto.json`.

**C12.** ¿Qué campo lleva el identificador de la orden de voz?
- A) `secuencia`
- B) `id` = `requestId`.
- C) `claveEvento`.
- D) `clientToken`.
**Resp:** B
**Justificación:** `chapa-skill-alexa:236-238`.

**C13.** ¿Cuánto dura una orden de voz?
- A) 5 s
- B) 30 s
- C) 60 s
- D) 5 min
**Resp:** B
**Justificación:** `VIGENCIA_ORDEN_MS = 30000` (`chapa-skill-alexa:15`).

**C14.** ¿Cada cuánto reporta el Shadow como máximo sin cambios?
- A) 1 s
- B) 10 s
- C) 30 s
- D) 60 s
**Resp:** C
**Justificación:** `INTERVALO_REPORTE_MS = 30000` (`TelemetriaAWS.cpp:20`).

**C15.** ¿Cuántas instantáneas guarda la cola del firmware?
- A) 24
- B) 8
- C) 4
- D) 1 (sobrescribible)
**Resp:** D
**Justificación:** `xQueueCreate(1, ...)`; solo el estado más reciente (`TelemetriaAWS.cpp:141-142`).

**C16.** ¿El firmware consume `update/rejected`?
- A) Sí.
- B) No.
- C) Solo en `esp32dev`.
- D) Solo con `DEMO_INTEGRAL`.
**Resp:** B
**Justificación:** No hay manejo de `MQTT_EVENT_DATA` para accepted/rejected (`estabilidad-firmware.md:35`).

**C17.** ¿Qué entorno consume `update/delta`?
- A) `esp32dev`
- B) `telemetria_aws`
- C) `demo_integral_banco`
- D) `diagnostico_aws`
**Resp:** C
**Justificación:** Solo el banco aplica la orden de apertura del SG90.

**C18.** ¿Qué lee la skill de Alexa para responder?
- A) `desired` únicamente.
- B) `reported` (y distingue `desired` pendiente).
- C) DynamoDB directamente.
- D) La consola serie.
**Resp:** B
**Justificación:** `chapa-skill-alexa:161-222`.

---

## D) DynamoDB (12)

**D01.** ¿Clave de `HistorialChapa`?
- A) PK `idUsuario`.
- B) PK `nombreObjeto`, SK `claveEvento`.
- C) PK `idEvento`.
- D) PK `marcaTiempo`.
**Resp:** B
**Justificación:** `tablas-dynamodb.propuestas.json`.

**D02.** ¿Qué atributo es TTL?
- A) `marcaTiempo`
- B) `caducidad`
- C) `claveEvento`
- D) `version`
**Resp:** B
**Justificación:** `timeToLiveAttribute: caducidad`.

**D03.** ¿El TTL borra exactamente al vencer?
- A) Sí, al milisegundo.
- B) No; DynamoDB lo hace de forma diferida.
- C) Solo si se reinicia.
- D) Solo con `PAY_PER_REQUEST`.
**Resp:** B
**Justificación:** Puede seguir visible un tiempo tras el vencimiento.

**D04.** ¿Clave de `VinculacionesAlexa`?
- A) PK `idUsuario`.
- B) PK `nombreObjeto`.
- C) PK `claveEvento`.
- D) PK `idCredencial`.
**Resp:** A
**Justificación:** `tablas-dynamodb.propuestas.json`.

**D05.** ¿Qué claves usa `CredencialesChapa`?
- A) `idUsuario` + `claveEvento`.
- B) `nombreObjeto` + `idCredencial`.
- C) `idEvento`.
- D) `marcaTiempo`.
**Resp:** B
**Justificación:** `get_item(Key={"nombreObjeto": ..., "idCredencial": ...})` (`chapa-validar-credenciales:44-46`).

**D06.** ¿Qué modo de capacidad usan las tablas?
- A) Provisionado 5 RCU/WCU.
- B) `PAY_PER_REQUEST`.
- C) On-demand con reserva.
- D) Solo lectura.
**Resp:** B
**Justificación:** `billingMode: PAY_PER_REQUEST`.

**D07.** ¿Cómo se evita insertar dos veces el mismo evento?
- A) Con `Scan`.
- B) Con `ConditionExpression="attribute_not_exists(claveEvento)"`.
- C) Con un `if` en el ESP32.
- D) Con TTL.
**Resp:** B
**Justificación:** `chapa-almacenar-eventos:129`.

**D08.** ¿Formato de `claveEvento`?
- A) `idEvento` solo.
- B) `"<marcaTiempoISO>#<32hex>"`.
- C) `idUsuario`.
- D) `nombreObjeto#marcaTiempo`.
**Resp:** B
**Justificación:** `funcion_lambda.py:115`.

**D09.** ¿Cómo se calcula `caducidad`?
- A) `marcaTiempo + 30`.
- B) `marcaTiempoIngreso/1000 + retención` (30 días por defecto).
- C) `ahora + 1 hora`.
- D) `idEvento * 2`.
**Resp:** B
**Justificación:** `funcion_lambda.py:122`; retención = `dias*86400`.

**D10.** ¿Qué ocurre con un evento `simulado: true` en la Lambda de historial?
- A) Se guarda.
- B) Se rechaza (`simulacion_no_permitida`).
- C) Se duplica.
- D) Se ignora el campo.
**Resp:** B
**Justificación:** `funcion_lambda.py:60-61`.

**D11.** ¿Bajo qué partición busca la Lambda de validación?
- A) `chapa-inteligente-01`.
- B) `chapa-inteligente-9000`.
- C) `HistorialChapa`.
- D) `laboratorio_rfid`.
**Resp:** B
**Justificación:** `OBJETO_LABORATORIO = "chapa-inteligente-9000"` (`:15`).

**D12.** ¿La escritura condicional garantiza exactly-once eterno?
- A) Sí.
- B) No; solo evita duplicados mientras la fila exista.
- C) Sí, por el TTL.
- D) Solo con IAM.
**Resp:** B
**Justificación:** Si el TTL borró la fila, un reenvío tardío podría reinsertar (`estabilidad-firmware.md:87`).

---

## E) Lambda (10)

**E01.** ¿Handler de `chapa-almacenar-eventos`?
- A) `funcion_lambda.atender_solicitud`
- B) `lambda_function.handler`
- C) `index.main`
- D) `app.lambda`
**Resp:** A
**Justificación:** `funciones-lambda.propuestas.json`.

**E02.** ¿Handler de `chapa-skill-alexa`?
- A) `funcion_lambda.atender_solicitud`
- B) `alexa.handler`
- C) `skill.main`
- D) `lambda_function.procesar`
**Resp:** A
**Justificación:** `funciones-lambda.propuestas.json`.

**E03.** ¿Cuántos dígitos tiene el prefijo de `idEvento`?
- A) 10
- B) 13
- C) 16
- D) 32
**Resp:** B
**Justificación:** `ID_EVENTO = ([1-9][0-9]{12})#([a-f0-9]{32})` (`:14`).

**E04.** ¿Tolerancia de reloj de las Lambdas?
- A) 1 s
- B) 5 s
- C) 30 s
- D) 60 s
**Resp:** B
**Justificación:** `TOLERANCIA_RELOJ_MS = 5000`.

**E05.** ¿Qué publica la Lambda de validación en `rfid/respuesta`?
- A) JSON con `autorizada`.
- B) Texto ASCII `"<idSolicitud> <motivo>"`.
- C) Un binario de 34 bytes.
- D) Un documento Shadow.
**Resp:** B
**Justificación:** `payload=f"{identificador} {decision['motivo']}"` (`:90-91`).

**E06.** ¿Qué motivo autoriza el desbloqueo en la demo?
- A) `credencial_activa`
- B) `ok`
- C) `autorizada`
- D) `sin_cambio`
**Resp:** A
**Justificación:** `strcmp(motivo, "credencial_activa")` (`DiagnosticoIntegracion.cpp:220`).

**E07.** ¿Qué envía la Lambda de Alexa en `desired`?
- A) `estadoCerrojo=bloqueado`.
- B) `orden` con `id`, `accion` y `venceEn`.
- C) Un evento histórico.
- D) Un certificado.
**Resp:** B
**Justificación:** `chapa-skill-alexa:236-238`.

**E08.** ¿La Lambda de Alexa confirma movimiento físico?
- A) Sí.
- B) No; dice "orden registrada" y aclara que no confirma movimiento.
- C) Solo si hay SG90.
- D) Solo con `version=0`.
**Resp:** B
**Justificación:** `chapa-skill-alexa:154,239-240`.

**E09.** ¿Por qué la Lambda de historial relanza un error de DynamoDB?
- A) Para ocultarlo.
- B) Para que Lambda reintente la invocación.
- C) Para duplicar la fila.
- D) Para cambiar la región.
**Resp:** B
**Justificación:** `raise` en `:130-133`.

**E10.** ¿Qué variable de entorno usa la Lambda de Alexa para el endpoint?
- A) `ENDPOINT_DATOS_IOT`
- B) `TABLA_HISTORIAL`
- C) `RETENCION_DIAS`
- D) `REGION`
**Resp:** A
**Justificación:** `funcion_lambda.py:45-48`; si está vacía, falla.

---

## F) IoT Rules (8)

**F01.** ¿Sobre qué tópico selecciona la regla?
- A) `chapa/chapa-inteligente-01/eventos`
- B) `$aws/things/.../shadow/update`
- C) `chapa/.../rfid/respuesta`
- D) `chapa/.../rfid/solicitud`
**Resp:** A
**Justificación:** `regla-iot.propuesta.json:12`.

**F02.** ¿Qué añade `topic(2) AS nombreObjeto`?
- A) El nombre del tópico completo.
- B) `chapa-inteligente-01`.
- C) El `idEvento`.
- D) La región.
**Resp:** B
**Justificación:** Segundo nivel del tópico.

**F03.** ¿Qué añade `timestamp() AS marcaTiempoIngreso`?
- A) La hora del dispositivo.
- B) La hora de ingreso en IoT Core.
- C) El TTL.
- D) La versión del firmware.
**Resp:** B
**Justificación:** Sirve para validar desfase y ordenar.

**F04.** ¿La regla mueve el servo?
- A) Sí.
- B) No; solo enruta e invoca Lambda.
- C) Solo si el evento es `bloqueo`.
- D) Solo con `demo_integral_banco`.
**Resp:** B
**Justificación:** La regla no tiene lógica de actuador.

**F05.** ¿Nombre de la regla?
- A) `ChapaEventosRule`
- B) `ReglaEventosChapa`
- C) `PoliticaChapaInteligente`
- D) `RolAlmacenarEventosChapa`
**Resp:** B
**Justificación:** `parametros.ejemplo.json` y `regla-iot.propuesta.json`.

**F06.** ¿Qué Lambda invoca la regla de eventos?
- A) `chapa-skill-alexa`
- B) `chapa-validar-credenciales`
- C) `chapa-almacenar-eventos`
- D) `chapa-notificar`
**Resp:** C
**Justificación:** Acción Lambda de la plantilla.

**F07.** ¿Está versionada la regla que enruta `rfid/solicitud` a Lambda?
- A) Sí, en `regla-iot.propuesta.json`.
- B) No; no está en el repo → verificar en consola.
- C) Sí, en `shadow-inicial.propuesto.json`.
- D) Sí, en `politica-iot.propuesta.json`.
**Resp:** B
**Justificación:** La plantilla solo cubre `eventos`; el contrato menciona `origenIoT` pero no la regla.

**F08.** ¿Versión de SQL de la regla?
- A) `2015-10-08`
- B) `2016-03-23`
- C) `2020-01-01`
- D) `2022-06-01`
**Resp:** B
**Justificación:** `awsIotSqlVersion: "2016-03-23"`.

---

## G) Alexa (10)

**G01.** ¿Nombre de invocación?
- A) "chapa inteligente"
- B) "abre la chapa"
- C) "cerradura"
- D) "smart lock"
**Resp:** A
**Justificación:** `es-MX.json`, `invocationName`.

**G02.** ¿Cuántas consultas y aperturas ofrece?
- A) 3 consultas y 3 acciones.
- B) 7 consultas y 1 apertura experimental.
- C) 10 consultas y cierre.
- D) Solo apertura.
**Resp:** B
**Justificación:** `aws/alexa/LEEME.md`.

**G03.** ¿Qué intención escribe `desired.orden`?
- A) `ConsultarPuerta`
- B) `DesbloquearCerrojo`
- C) `ConsultarCerrojo`
- D) `AMAZON.HelpIntent`
**Resp:** B
**Justificación:** `chapa-skill-alexa:224-240`.

**G04.** ¿Puede cerrar la chapa por voz?
- A) Sí.
- B) No.
- C) Solo en modo manual.
- D) Solo con SG90.
**Resp:** B
**Justificación:** Alcance documentado: consultas + apertura experimental.

**G05.** ¿Puede cambiar modo o autocierre por voz?
- A) Sí.
- B) No; solo consulta.
- C) Solo modo.
- D) Solo autocierre.
**Resp:** B
**Justificación:** `LEEME.md`; no hay intención para cambiar.

**G06.** ¿Qué necesita un usuario para usar la skill?
- A) Solo el nombre.
- B) Un vínculo en `VinculacionesAlexa` (y opcional `ALEXA_USUARIO_AUTORIZADO`).
- C) La MAC del ESP32.
- D) Un certificado X.509.
**Resp:** B
**Justificación:** `chapa-skill-alexa:64-67,280-292`.

**G07.** ¿Antigüedad máxima de la instantánea para consultar?
- A) 5 s
- B) 30 s
- C) 60 s
- D) 5 min
**Resp:** C
**Justificación:** `ANTIGUEDAD_MAXIMA_INSTANTANEA_MS = 60000`.

**G08.** ¿Qué responde `ConsultarCerrojo`?
- A) La posición física exacta.
- B) La última orden reportada, aclarando que no hay confirmación física.
- C) Que siempre está bloqueado.
- D) Un error.
**Resp:** B
**Justificación:** `chapa-skill-alexa:179-184`.

**G09.** ¿Qué dice si la orden venció?
- A) "Se ejecutó".
- B) "La solicitud venció sin un resultado reciente confirmado".
- C) "Inténtalo mañana".
- D) Nada.
**Resp:** B
**Justificación:** `chapa-skill-alexa:155-158`.

**G10.** ¿Idioma del modelo?
- A) `es-ES`
- B) `es-MX`
- C) `en-US`
- D) `pt-BR`
**Resp:** B
**Justificación:** `aws/alexa/modelo_interaccion/es-MX.json`.

---

## H) ESP-NOW (10)

**H01.** ¿Cómo se direcciona ESP-NOW?
- A) Por IP.
- B) Por MAC del par.
- C) Por nombre DNS.
- D) Por tópico MQTT.
**Resp:** B
**Justificación:** `ESPNOW_MAC_PAR` en la configuración.

**H02.** ¿Qué debe coincidir para que ESP-NOW y AWS convivan?
- A) El certificado.
- B) El canal de radio con el del AP.
- C) La tabla DynamoDB.
- D) El nombre de Alexa.
**Resp:** B
**Justificación:** Comparten radio; el AP debe mantener el canal (`estabilidad-firmware.md:43-44`).

**H03.** ¿Cifrado ESP-NOW en la configuración de laboratorio?
- A) AES-256.
- B) Deshabilitado (`ESPNOW_CIFRADO_HABILITADO=0`).
- C) WPA2.
- D) TLS.
**Resp:** B
**Justificación:** `configuracion_esp_now.ejemplo.h`; es un entorno de laboratorio.

**H04.** ¿Capacidad de la cola de recepción ESP-NOW?
- A) 1
- B) 4
- C) 6
- D) 24
**Resp:** C
**Justificación:** `EnlaceEspNow.h:9`.

**H05.** ¿Cuántas tramas procesa como máximo por ciclo?
- A) 1
- B) 4
- C) 6
- D) 64
**Resp:** C
**Justificación:** Evita que el tráfico continuo retrase temporizadores (`estabilidad-firmware.md:21`).

**H06.** ¿ESP-NOW y WiFi pueden funcionar a la vez?
- A) No, nunca.
- B) Sí, compartiendo radio y canal.
- C) Solo con Bluetooth.
- D) Solo en `esp32dev`.
**Resp:** B
**Justificación:** Conviven, pero un cambio de canal del AP afecta el enlace.

**H07.** ¿Qué identifica el arranque de una sesión?
- A) El UID.
- B) `idSesion`.
- C) El `idEvento`.
- D) El TTL.
**Resp:** B
**Justificación:** `Protocolo.h`; el cambio de sesión cancela pendientes.

**H08.** ¿Los nodos usan MQTT entre ellos?
- A) Sí.
- B) No; usan ESP-NOW.
- C) Solo para ACK.
- D) Solo en `telemetria_aws`.
**Resp:** B
**Justificación:** MQTT es solo control → AWS.

**H09.** ¿Qué pasa con una trama de un par no autorizado?
- A) Se procesa.
- B) Se descarta y se cuenta en `noAutorizados`.
- C) Se reenvía.
- D) Se guarda en DynamoDB.
**Resp:** B
**Justificación:** `EnlaceEspNow` valida la MAC de origen.

**H10.** ¿Qué significa que un mensaje "venza" en ESP-NOW?
- A) Que se borra la flash.
- B) Que superó su presupuesto de reintentos/tiempo y no se entrega.
- C) Que cambió de canal.
- D) Que se cifró.
**Resp:** B
**Justificación:** `VIGENCIA_ENVIO_MS = 600 ms`; luego `agotados`.

---

## I) CanalConfiable + Protocolo (10)

**I01.** ¿Tamaño de la trama del protocolo?
- A) 16 bytes
- B) 32 bytes
- C) 34 bytes
- D) 64 bytes
**Resp:** C
**Justificación:** `TAMANO_TRAMA = 34` (`Protocolo.h:8`).

**I02.** ¿Versión del protocolo?
- A) 1
- B) 2
- C) 3
- D) 4
**Resp:** B
**Justificación:** `VERSION = 2` (`Protocolo.h:6`).

**I03.** ¿Qué tipos de mensaje existen?
- A) Solo datos y ACK.
- B) `ESTADO_REED`, `RFID_PRESENTADO`, `LATIDO`, `ACK`, `SOLICITUD_ESTADO`, `RESPUESTA_ESTADO`.
- C) `GET`, `POST`, `PUT`.
- D) `reported`, `desired`, `delta`.
**Resp:** B
**Justificación:** `Protocolo.h`.

**I04.** ¿Longitudes de UID aceptadas?
- A) Solo 4.
- B) 4, 7 y 10.
- C) 1 a 10.
- D) 16.
**Resp:** B
**Justificación:** `Protocolo.cpp:72-74`.

**I05.** ¿Cómo funciona la ventana de envío?
- A) 4 mensajes concurrentes.
- B) 4 pendientes pero FIFO con uno en vuelo.
- C) 1 pendiente total.
- D) Sin límite.
**Resp:** B
**Justificación:** `CanalConfiable.h:7-8`; `estabilidad-firmware.md:70`.

**I06.** ¿Reintentos, intervalo y vencimiento?
- A) 2, 100 ms, 200 ms.
- B) 3, 200 ms, 600 ms.
- C) 5, 500 ms, 2500 ms.
- D) 1, 1000 ms, 1000 ms.
**Resp:** B
**Justificación:** `MAXIMO_INTENTOS=3`, `ESPERA_ACK_MS=200`, `VIGENCIA_ENVIO_MS=600`.

**I07.** ¿Qué hace con un duplicado conocido?
- A) Lo reejecuta.
- B) Lo reconfirma con ACK sin reejecutar el consumidor.
- C) Lo descarta sin ACK.
- D) Lo guarda en DynamoDB.
**Resp:** B
**Justificación:** Recuerda 8 secuencias (`CanalConfiable.h:8`).

**I08.** ¿Qué confirma un ACK?
- A) Persistencia en AWS.
- B) Entrega al consumidor local.
- C) Autorización de la credencial.
- D) Movimiento del servo.
**Resp:** B
**Justificación:** `estabilidad-firmware.md:70,87`.

**I09.** ¿Qué valor de secuencia está reservado?
- A) 1
- B) `UINT32_MAX`
- C) 0
- D) 255
**Resp:** C
**Justificación:** Cero reservado; comparación modular.

**I10.** ¿Qué ocurre al cambiar la sesión del par?
- A) Se duplican pendientes.
- B) Se cancelan pendientes previos.
- C) Se reinicia WiFi.
- D) Se borra la tabla.
**Resp:** B
**Justificación:** `GestorEnlaceControl.cpp:30-42`.

---

## J) Firmware (15)

**J01.** ¿Autocierre por defecto?
- A) 5 s
- B) 10 s
- C) 30 s
- D) 120 s
**Resp:** B
**Justificación:** `SEGUNDOS_AUTOCIERRE_PREDETERMINADOS=10`.

**J02.** ¿Rango de autocierre?
- A) 1–60 s
- B) 5–120 s
- C) 10–300 s
- D) 0–120 s
**Resp:** B
**Justificación:** `MIN=5`, `MAX=120`; validado en Lambda y firmware.

**J03.** ¿Vigencia de la lectura Reed?
- A) 100 ms
- B) 1000 ms
- C) 3000 ms
- D) 5000 ms
**Resp:** C
**Justificación:** `ESPERA_SENSOR_MS=3000`.

**J04.** ¿Antirrebote del Reed?
- A) 50 ms
- B) 100 ms
- C) 500 ms
- D) 1000 ms
**Resp:** B
**Justificación:** `ANTIRREBOTE_MS=100`.

**J05.** ¿Intervalo de latido?
- A) 100 ms
- B) 500 ms
- C) 1000 ms
- D) 3000 ms
**Resp:** C
**Justificación:** `INTERVALO_LATIDO_MS=1000`.

**J06.** ¿Supresión de repeticiones RFID?
- A) 500 ms
- B) 1000 ms
- C) 1500 ms
- D) 5000 ms
**Resp:** C
**Justificación:** `SUPRESION_REPETICIONES_RFID_MS=1500`.

**J07.** ¿Reintento del RC522 si no responde?
- A) 50 ms
- B) 1000 ms
- C) 5000 ms
- D) 30000 ms
**Resp:** C
**Justificación:** `REINTENTO_RFID_MS=5000`.

**J08.** ¿Pin y ángulos del servo?
- A) Pin 13; bloqueo 0°, desbloqueo 90°.
- B) Pin 27; bloqueo 90°, desbloqueo 0°.
- C) Pin 13; bloqueo 90°, desbloqueo 180°.
- D) Pin 21; bloqueo 0°, desbloqueo 180°.
**Resp:** A
**Justificación:** `PIN_SERVO=13`, `ANGULO_BLOQUEO=0`, `ANGULO_DESBLOQUEO=90`.

**J09.** ¿Cuándo se desconecta el servo?
- A) Nunca.
- B) Tras 700 ms sin movimiento.
- C) Tras 30 s.
- D) Al bloquear.
**Resp:** B
**Justificación:** `DESCONEXION_SERVO_MS=700` (`ServoCerradura.cpp:39-43`).

**J10.** ¿Qué acción puede autorizar una tarjeta?
- A) Bloquear y desbloquear.
- B) Solo desbloquear.
- C) Solo bloquear.
- D) Cambiar modo.
**Resp:** B
**Justificación:** `ListaCredenciales.cpp:13-17`.

**J11.** ¿Qué exige bloquear?
- A) Solo modo automático.
- B) Reed reciente (<3000 ms) y puerta cerrada.
- C) Cualquier tarjeta.
- D) Alexa conectada.
**Resp:** B
**Justificación:** `ControladorCerradura.cpp:120-124`.

**J12.** ¿Qué hace el modo `BLOQUEADO`?
- A) Permite desbloquear.
- B) Rechaza desbloqueos.
- C) Apaga WiFi.
- D) Borra credenciales.
**Resp:** B
**Justificación:** `ControladorCerradura.cpp:118-119`.

**J13.** ¿Cuándo se cancela el autocierre?
- A) Solo al reiniciar.
- B) Si la puerta está abierta, el sensor no es vigente, el cerrojo no está desbloqueado o el modo no es automático.
- C) Nunca.
- D) Si Alexa consulta.
**Resp:** B
**Justificación:** `ControladorCerradura.cpp:72-75,196-200`.

**J14.** ¿Cuánto se espera la confirmación de puerta cerrada antes de bloquear?
- A) 200 ms
- B) 750 ms
- C) 3000 ms
- D) 5000 ms
**Resp:** B
**Justificación:** `ESPERA_CONFIRMACION_ESTADO_MS=750`.

**J15.** ¿Límites de colas y buzón AWS?
- A) 4 eventos / 1 instantánea / sin umbral.
- B) 24 eventos / 1 instantánea / 4096 bytes de buzón.
- C) 8 eventos / 8 instantáneas / 1024 bytes.
- D) 24 eventos / 24 instantáneas / 8192 bytes.
**Resp:** B
**Justificación:** `CAPACIDAD_EVENTOS=24`, `xQueueCreate(1,...)`, `LIMITE_BUZON_BYTES=4096`.
