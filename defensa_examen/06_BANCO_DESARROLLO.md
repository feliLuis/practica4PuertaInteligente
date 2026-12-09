# 06 — Banco de desarrollo (25 preguntas con respuesta modelo)

> Respuestas de 4–8 líneas, con nombres y números exactos. Adáptalas sin perder los matices.

**1. Explica la diferencia entre certificado X.509, política IoT y rol IAM en esta práctica.**
El certificado X.509 identifica al ESP32 en el handshake TLS mutuo del puerto 8883; no concede permisos. La política IoT (`PoliticaChapaInteligente`) autoriza al cliente `chapa-inteligente-01` a conectarse y a publicar/suscribirse solo en tópicos concretos (eventos, `rfid/*`, Shadow). El rol IAM (`RolAlmacenarEventosChapa`, `RolSkillAlexaChapa`) autoriza a los servicios AWS entre sí, por ejemplo a una Lambda a escribir en `HistorialChapa` o a leer/escribir el Shadow. Confundirlos es el error clásico: un certificado válido no sirve si la política no permite el tópico.

**2. ¿Por qué el sistema usa ESP-NOW entre las placas y MQTT hacia AWS?**
ESP-NOW es un enlace de radio directo por MAC, sin IP ni broker, ideal para la distancia corta entre el nodo de sensores y el de control; añade bajo consumo y baja latencia. MQTT es el protocolo publicación/suscripción que permite al control hablar con IoT Core a través de Internet y mantener suscripciones (respuesta RFID y delta). No son redundantes: ESP-NOW resuelve el tramo local y MQTT el tramo nube. Si se cayera WiFi/MQTT, el control local y el servo siguen funcionando; solo se pierde la telemetría.

**3. Describe el protocolo binario v2 y qué valida.**
La trama mide 34 bytes: versión (1), tipo (1), `idSesion` (4), `secuencia` (4), `estadoPuerta` (1), `longitudUID` (1), `uid[10]`, `sesionCorrelacionada` (4), `secuenciaCorrelacionada` (4) y `tiempoActivoMs` (4). Hay seis tipos: estado Reed, RFID presentado, latido, ACK, solicitud y respuesta de estado. Se valida la versión, que `idSesion`/`secuencia` no sean cero, la longitud de UID (4, 7 o 10), el contenido permitido por tipo y la correlación. `tiempoActivoMs` es el reloj del emisor y no se usa para calcular una edad exacta en el receptor.

**4. Explica cómo funciona `CanalConfiable` y qué garantiza.**
Añade fiabilidad sobre ESP-NOW con una ventana de 4 pendientes, pero FIFO: solo la cabeza se transmite y las demás esperan. Cada mensaje se reintenta hasta 3 veces cada 200 ms y vence a los 600 ms desde su creación, incluido el tiempo en cola. El receptor recuerda 8 secuencias entregadas y reconfirma duplicados sin reejecutar el consumidor; una secuencia atrasada desconocida o de una sesión retirada no recibe ACK. El ACK confirma entrega al consumidor local, no autorización ni persistencia en AWS. Nunca promete cuatro entregas ni retención durante una desconexión larga.

**5. ¿Qué ocurre exactamente al vencer el autocierre?**
`ControladorCerradura::actualizar` comprueba que el modo sea `AUTOMATICO`, el cerrojo `DESBLOQUEADO`, el Reed vigente (<3000 ms) y la puerta `CERRADA`. Al cumplirse `segundosAutocierre` (5–120 s, por defecto 10), primero cancela el temporizador para no reintentar en cada ciclo y luego solicita bloqueo. `GestorEnlaceControl` envía `SOLICITUD_ESTADO` y espera hasta 750 ms una `RESPUESTA_ESTADO` correlacionada. Solo si llega a tiempo y dice `CERRADA` se actualiza la puerta y se ejecuta `BLOQUEAR`; si dice `ABIERTA`, vence o no correlaciona, no se bloquea.

**6. ¿Por qué una tarjeta no puede bloquear la puerta?**
Porque `ListaCredenciales::agregar` rechaza cualquier acción distinta de `DESBLOQUEAR`, y `buscar` solo devuelve credenciales de desbloqueo. Bloquear exige Reed reciente y puerta cerrada; una tarjeta no aporta esa garantía. La decisión es de seguridad: cerrar a ciegas podría golpear a una persona o dañar el mecanismo. El bloqueo se reserva al autocierre confirmado o a una orden explícita por consola en el banco. Así, la credencial sirve para entrar, no para cerrar.

**7. Explica el flujo completo de una tarjeta validada en la nube (demo).**
El sensor envía `RFID_PRESENTADO` por ESP-NOW. El control no carga la lista local (`ControladorCerradura simulador(true,false)`); compara el UID con `TARJETA_LAB_1/2` y obtiene el alias. Genera `idSolicitud` y publica `{"idSolicitud":...,"idCredencial":"tarjeta-N"}` en `chapa/.../rfid/solicitud`. Una regla añade `origenIoT` e invoca `chapa-validar-credenciales`, que busca en `CredencialesChapa` bajo `chapa-inteligente-9000` y publica `"<id> <motivo>"` en `rfid/respuesta` con QoS 1. El control valida el id y el plazo de 16 s; solo `credencial_activa` desbloquea. Si el cerrojo ya estaba desbloqueado, igualmente ordena 90° al SG90 de banco.

**8. ¿Qué información publica el Shadow y qué no confirma?**
Publica `state.reported` con `estadoPuerta`, `estadoCerrojo`, `modoOperacion`, `segundosAutocierre`, `sensoresDisponibles`, `marcaTiempo` y, en el banco, `bancoRFID` (`posicionOrdenadaSG90`, `ultimoAlias`, `resultadoAutorizacion`, `marcaTiempoServo`, `activo`, `posicionMecanicaConfirmada`). Se publica al cambiar o cada 30 s, si la instantánea tiene menos de 1000 ms y hay hora UTC válida. No confirma movimiento físico: `estadoCerrojo` es la última orden PWM y el Reed mide la puerta. `update/accepted` solo indica que el Shadow almacenó el documento.

**9. Diferencia entre `reported`, `desired` y `delta` con un ejemplo de esta práctica.**
`reported` es lo que el dispositivo reporta: por ejemplo `estadoCerrojo: "desbloqueado"` y `bancoRFID.posicionOrdenadaSG90: 90`. `desired` es la solicitud de la nube: por ejemplo `orden: {id: "amzn1...", accion: "desbloquear", venceEn: 1730000030000}`. `delta` es la diferencia que calcula IoT Core y publica en `.../shadow/update/delta`. En `demo_integral_banco`, el firmware compara `id` con la última orden, descarta si venció, procesa el desbloqueo, emite el evento y limpia `desired` con la versión leída. `desired` no es una ejecución y `reported` no es una confirmación mecánica.

**10. ¿Cómo funciona la concurrencia optimista en la Lambda de Alexa?**
La Lambda lee el Shadow y obtiene `version`. Al escribir `desired`, envía esa misma `version` en `update_thing_shadow`. Si otro proceso cambió el documento entre la lectura y la escritura, IoT Core responde `ConflictException`; la Lambda no insiste a ciegas, sino que responde "el estado cambió mientras procesaba tu solicitud, vuelve a intentarlo". Esto evita pisar una orden o configuración concurrente. Además, la orden usa `id = requestId` para no duplicar la misma petición de Alexa y `venceEn = ahora + 30000` para no ejecutar órdenes viejas.

**11. ¿Por qué se deduplica en la Lambda y cómo se implementa?**
Porque MQTT QoS 1 es al-menos-una-vez y la regla/Lambda pueden reintentar, generando duplicados. La Lambda construye `claveEvento = "<marcaTiempoISO>#<32hex>"` a partir del `idEvento` y escribe con `ConditionExpression="attribute_not_exists(claveEvento)"`. Si la fila ya existe, DynamoDB lanza `ConditionalCheckFailedException` y la Lambda responde 200 con `"duplicado": true` sin reescribir. Si falla por otro error, relanza para que Lambda reintente. La idempotencia es práctica mientras la fila exista; el TTL diferido puede eliminarla y permitir un reenvío muy tardío.

**12. Describe el formato de `idEvento` y por qué es importante.**
El firmware lo genera como `"%013<ms>#%08x%08x%08x%08x"`: 13 dígitos decimales de milisegundos UTC, `#` y 32 caracteres hexadecimales (16 bytes aleatorios), 47 caracteres en total. El prefijo permite validar que `marcaTiempo` coincide con el instante del evento; el sufijo aporta unicidad incluso si dos eventos caen en el mismo milisegundo. La Lambda exige el regex `([1-9][0-9]{12})#([a-f0-9]{32})`, comprueba coherencia con `marcaTiempo`, tolerancia de reloj de 5 s y que no supere el año 2100. Sin este formato, el evento se descarta.

**13. Explica la diferencia entre `marcaTiempo` y `marcaTiempoIngreso`.**
`marcaTiempo` la genera el dispositivo cuando ocurre el evento y viaja dentro del `idEvento`; depende del reloj UTC del ESP32, sincronizado por SNTP. `marcaTiempoIngreso` la añade la regla IoT con `timestamp()` cuando el mensaje llega a IoT Core. La Lambda exige que `marcaTiempo` no adelante a `marcaTiempoIngreso` en más de 5 s, y usa el ingreso para calcular el TTL. Esta separación permite detectar relojes desfasados y ordenar el histórico sin confiar ciegamente en el dispositivo.

**14. ¿Qué pasa si se cae WiFi o MQTT durante la operación?**
El control local y el servo siguen funcionando; la telemetría se degrada. `TelemetriaAWS` retiene hasta 24 eventos en RAM y una única instantánea sobrescribible. Si la cola se llena, descarta los eventos nuevos y aumenta el contador; un reinicio pierde todo. La reconexión WiFi se intenta cada 30 s y MQTT cada 10 s. Al volver, se reporta la instantánea actual, pero no se reconstruyen las transiciones perdidas. El histórico puede quedar incompleto aunque el estado actual sea correcto.

**15. ¿Qué significa que el ACK no equivale a persistencia en AWS?**
El ACK del canal fiable confirma que el mensaje llegó al consumidor local del otro ESP32. No confirma que `TelemetriaAWS` lo haya encolado, ni que MQTT lo haya publicado, ni que la regla lo haya entregado a Lambda, ni que DynamoDB lo haya escrito. `PUBACK` de MQTT solo confirma el intercambio con el broker/Shadow. La escritura condicional en DynamoDB evita duplicados, pero si Lambda agota reintentos sin DLQ el evento puede perderse. Por eso el sistema es best-effort, no exactly-once extremo a extremo.

**16. Si el Reed está desconectado, ¿qué reporta el sistema y qué no debe concluirse?**
Tras 3000 ms sin lectura, el control marca `estadoPuerta = desconocido`, cancela el autocierre y emite un evento `SENSOR` con `sensor_sin_conexion`. `sensoresDisponibles` pasa a `false`. Alexa responde que no hay lectura Reed válida reciente y aclara que eso no indica fallo de WiFi, RFID ni servo. No debe concluirse que la puerta está abierta ni que el cerrojo está bloqueado. El bloqueo queda rechazado por falta de datos recientes, lo que es una decisión de seguridad.

**17. ¿Cómo se evita que una tarjeta apoyada genere decenas de eventos?**
El RC522 se sondea cada 50 ms, pero `LectorRFID` guarda el último UID y el instante de la última presentación. Si el mismo UID se vuelve a leer antes de 1500 ms, se descarta sin enviar. Además, el control emite un evento `ACCESO` por presentación y solo un `BLOQUEO`/`DESBLOQUEO` cuando la orden es nueva (`sin_cambio` no mueve el servo). Esto reduce el ruido sin impedir que una tarjeta distinta o una nueva presentación después de 1.5 s se procese.

**18. Explica el arranque del sistema y la orden inicial según el Reed.**
El control envía al arrancar una `SOLICITUD_ESTADO` para descubrir el estado inicial y sincronizar la sesión. Cuando el sensor responde con `ABIERTA` o `CERRADA`, `inicializarActuador` emite una única orden inicial: si está cerrada, bloquea; si está abierta, desbloquea. Se registra como "orden inicial según Reed", no como verificación mecánica. Si el estado es `DESCONOCIDO`, no se inventa una orden. Este diseño evita arrancar con el pestillo en una posición incoherente con la puerta, sin afirmar que el cerrojo se movió.

**19. ¿Qué diferencia hay entre `demo_integral` y `demo_integral_banco`?**
`demo_integral` extiende `diagnostico_integracion`, añade `DEMO_INTEGRAL=1`, `ControladorCerradura.cpp` y `ListaCredenciales.cpp`, pero el servo es simulado (`alMover` devuelve true). `demo_integral_banco` extiende `demo_integral`, añade `SG90_BANCO=1` y `ServoCerradura.cpp`, de modo que las órdenes de desbloqueo, la prueba de servo y la orden de voz mueven un SG90 real. En banco, los eventos usan motivo `movimiento_ordenado_sin_confirmacion` y se reporta `bancoRFID`; en ambos casos no hay confirmación mecánica.

**20. ¿Qué hace el firmware con una orden de voz vencida o duplicada?**
En `demo_integral_banco`, `procesarOrdenVoz` ignora la orden si el `id` está vacío o coincide con `ultimoIdVoz`. Si `venceEn <= ahora`, registra "orden vencida", limpia el `desired` con la versión y no mueve el servo. Si es válida, ejecuta `procesarAccion(DESBLOQUEAR, VOZ)`; si el cerrojo ya estaba desbloqueado (`sin_cambio`), igualmente ordena 90° al SG90 de banco para cumplir la apertura experimental. Luego emite el evento `origen=voz` y limpia la orden. Esto evita repetir aperturas y ejecutar órdenes antiguas.

**21. ¿Cómo se garantiza el mínimo privilegio en la política IoT?**
La política concede `iot:Connect` solo al cliente `chapa-inteligente-01`, `iot:Publish` solo a los tópicos que el firmware usa (eventos, `rfid/solicitud`, `rfid/respuesta`, `shadow/update`, `shadow/get`) y `iot:Subscribe`/`iot:Receive` solo a `rfid/respuesta` y a los tópicos de respuesta/delta del Shadow. No usa `*`. La variante "solo telemetría" es aún más restrictiva (eventos y `shadow/update`) y es la que corresponde al dispositivo físico; la variante con suscripciones es del laboratorio aislado. Así, un certificado comprometido no puede publicar en tópicos ajenos.

**22. ¿Por qué no se puede afirmar que el histórico está completo?**
Porque hay varios tramos con pérdida posible: ESP-NOW puede vencer mensajes (600 ms), la cola de eventos es de 24 en RAM y descarta al llenarse, un reinicio borra la cola, MQTT QoS 1 no garantiza escritura en DynamoDB y Lambda puede agotar reintentos sin DLQ. La deduplicación evita repetir un evento publicado, pero no recupera uno que nunca se publicó. Además, un latido recupera el estado actual, no las transiciones intermedias. Por eso se habla de instantánea correcta con histórico potencialmente incompleto.

**23. ¿Qué revisarías antes de cargar el firmware en las placas?**
Primero, que el canal ESP-NOW local coincida con `RecursosAWS::CANAL_ESP_NOW` y con el canal del AP; hay un `static_assert` y una comprobación en `TelemetriaAWS::iniciar`. Segundo, que las MAC del par estén configuradas en ambos nodos (los `configuracion_esp_now.h` están en `.gitignore`). Tercero, que existan el Thing, certificado, política y endpoint correctos, y que `URI_MQTT` no esté vacío. Cuarto, verificar el recorrido del SG90 y la alimentación. Quinto, comprobar a 115200 8N1 y validar el Reed y el RC522. Sin esto, el enlace o la telemetría pueden fallar sin que el código esté mal.

**24. ¿Cómo responderías si te preguntan si esto es un sistema de seguridad?**
Diría que es un prototipo académico de acceso, no un sistema de seguridad certificado. El Reed confirma la puerta, no el pestillo; no hay sensor de posición del cerrojo ni enclavamiento verificado. ESP-NOW va sin cifrado en el laboratorio, la vinculación de Alexa es manual y no hay pruebas físicas ni despliegue validado en esta revisión. Lo que sí está diseñado con cuidado es la autorización por mínimo privilegio, la validación de contrato, la deduplicación y la separación entre "orden emitida" y "movimiento confirmado".

**25. Resume en un párrafo el valor técnico de la práctica.**
La práctica integra dos ESP32 con un protocolo binario propio y un canal fiable sobre ESP-NOW, una lógica de cerradura con modos, autocierre y confirmación de puerta, y una cadena cloud con IoT Core, Device Shadow, regla, tres Lambdas, DynamoDB y Alexa. El valor está en la separación de responsabilidades y en la honestidad de los estados: la telemetría distingue lo reportado de lo deseado, la nube deduplica, la voz solo consulta y ordena una apertura experimental, y todo el sistema documenta sus límites en lugar de prometer un movimiento que no puede medir.
