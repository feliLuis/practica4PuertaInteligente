# 07 — Simulacro de 24 preguntas

> Tiempo sugerido: 50 min. Resuelve sin mirar la clave. Luego corrige con la sección final.

## Parte I — Opción múltiple / verdadero-falso (16)

**1.** El Thing y el Client ID del dispositivo son:
- A) La MAC del ESP32 y el certificado.
- B) `chapa-inteligente-01` en ambos casos.
- C) `chapa-inteligente-9000` y `HistorialChapa`.
- D) Valores aleatorios por arranque.

**2.** Un certificado X.509 válido, por sí solo:
- A) Autoriza publicar en cualquier tópico.
- B) Solo autentica el handshake TLS; los permisos los da la política.
- C) Crea la tabla DynamoDB.
- D) Ejecuta el servo.

**3.** `state.delta` se calcula como:
- A) `reported + desired`.
- B) La diferencia entre `desired` y `reported`.
- C) La suma de eventos de la regla.
- D) El TTL de `HistorialChapa`.

**4.** `estadoCerrojo` en el Shadow es:
- A) Una medición del pestillo.
- B) La última orden PWM estimada.
- C) El estado del Reed.
- D) La versión del firmware.

**5.** La trama del protocolo v2 mide:
- A) 16 bytes
- B) 32 bytes
- C) 34 bytes
- D) 64 bytes

**6.** El canal fiable reenvía como máximo:
- A) 1 vez cada 1000 ms.
- B) 3 veces cada 200 ms; vence a los 600 ms.
- C) 5 veces cada 500 ms.
- D) Sin límite hasta recibir ACK.

**7.** Una credencial RFID de esta práctica:
- A) Puede bloquear y desbloquear.
- B) Solo puede desbloquear.
- C) Solo puede bloquear.
- D) Cambia el modo.

**8.** Para bloquear, el control exige:
- A) Solo estar en modo automático.
- B) Reed reciente (<3000 ms) y puerta cerrada.
- C) Cualquier tarjeta válida.
- D) Una orden de Alexa.

**9.** `update/accepted` significa:
- A) Que el servo se movió.
- B) Que el Shadow almacenó el documento.
- C) Que DynamoDB escribió la fila.
- D) Que el usuario está autorizado.

**10.** La deduplicación del historial usa:
- A) `Scan` + `if`.
- B) `attribute_not_exists(claveEvento)`.
- C) TTL.
- D) `nombreObjeto` solamente.

**11.** La Lambda de historial rechaza un evento con `simulado: true`:
- A) Verdadero.
- B) Falso.

**12.** El TTL de DynamoDB borra la fila exactamente al vencer:
- A) Verdadero.
- B) Falso.

**13.** Alexa puede cerrar la chapa y cambiar el modo por voz:
- A) Verdadero.
- B) Falso.

**14.** La skill de Alexa envía la `version` del Shadow al escribir `desired` para:
- A) Cifrar el mensaje.
- B) Concurrencia optimista.
- C) Calcular el TTL.
- D) Elegir la tabla.

**15.** `sensoresDisponibles = true` requiere:
- A) WiFi conectado.
- B) Lectura Reed de menos de 3000 ms.
- C) Servo adjunto.
- D) Alexa vinculada.

**16.** El firmware del control consume `update/rejected`:
- A) Verdadero.
- B) Falso.

## Parte II — Desarrollo (4)

**17.** Explica el flujo completo desde que se apoya una tarjeta hasta que se emite la orden de desbloqueo en `demo_integral_banco`, indicando transportes, Lambda y validaciones.

**18.** Describe la diferencia entre `reported`, `desired` y `delta`, y explica por qué `update/accepted` no confirma movimiento físico.

**19.** ¿Por qué el sistema puede tener una instantánea actual correcta y un histórico incompleto? Enumera al menos tres tramos de pérdida.

**20.** Explica el autocierre: condiciones para iniciar, qué ocurre al vencer y por qué se pide confirmación de puerta cerrada antes de bloquear.

## Parte III — Completar (4)

**21.** El `idEvento` tiene ____ dígitos de milisegundos, el separador `#` y ____ caracteres hexadecimales. La Lambda lo valida con el regex `______________`.

**22.** El autocierre por defecto es de ____ segundos, el mínimo es ____ y el máximo es ____. La vigencia de la lectura Reed es de ____ ms.

**23.** El servo usa el pin GPIO ____; el ángulo de bloqueo es ____° y el de desbloqueo es ____°. Se desconecta tras ____ ms sin movimiento.

**24.** El Shadow inicial propone `estadoPuerta = ________`, `estadoCerrojo = ________`, `modoOperacion = ________`, `segundosAutocierre = ____` y `sensoresDisponibles = ________`.

---

## Clave de respuestas

### Parte I

1. **B.** `configuracion_recursos_aws.h` define `NOMBRE_OBJETO = "chapa-inteligente-01"` como Thing y Client ID.
2. **B.** Certificado = autenticación; política IoT = autorización; rol IAM = servicios entre sí.
3. **B.** IoT Core publica la diferencia `desired` − `reported`.
4. **B.** `estadoCerrojo` es estimación de la última orden PWM; el Reed mide puerta (`CONTRATO_DATOS.md`).
5. **C.** `TAMANO_TRAMA = 34` (`Protocolo.h:8`).
6. **B.** `MAXIMO_INTENTOS=3`, `ESPERA_ACK_MS=200`, `VIGENCIA_ENVIO_MS=600` (`CanalConfiable.h:7-10`).
7. **B.** `ListaCredenciales.cpp:13-17` solo admite `DESBLOQUEAR`.
8. **B.** `ControladorCerradura.cpp:120-124`.
9. **B.** Confirma almacenamiento del Shadow, no movimiento (`revision-shadow.md:49`).
10. **B.** `funcion_lambda.py:129`.
11. **A.** Rechaza `simulacion_no_permitida` (`funcion_lambda.py:60-61`).
12. **B.** El TTL es diferido; la fila puede seguir visible un tiempo.
13. **B.** Alcance: 7 consultas + 1 apertura experimental (`aws/alexa/LEEME.md`).
14. **B.** Evita pisar cambios concurrentes (`chapa-skill-alexa:119-131`).
15. **B.** `CONTRATO_DATOS.md`; vigencia `ESPERA_SENSOR_MS=3000`.
16. **B.** El firmware no procesa accepted/rejected (`estabilidad-firmware.md:35`).

### Parte II (respuestas modelo resumidas)

17. El sensor lee el UID y envía `RFID_PRESENTADO` por ESP-NOW; el control mapea el UID a `tarjeta-1/2`, genera `idSolicitud` y publica `{"idSolicitud","idCredencial"}` por MQTT en `chapa/.../rfid/solicitud`; una regla añade `origenIoT` e invoca `chapa-validar-credenciales`; la Lambda valida el origen y el id, busca en `CredencialesChapa` bajo `chapa-inteligente-9000` y publica `"<id> <motivo>"` en `rfid/respuesta`; el control exige coincidencia de id y plazo de 16 s; solo `credencial_activa` desbloquea y, si el cerrojo ya estaba desbloqueado, igualmente ordena 90° al SG90 de banco. No hay confirmación mecánica.

18. `reported` es la última instantánea del dispositivo; `desired` es la solicitud de la nube; `delta` es la diferencia que publica IoT Core. `update/accepted` solo indica que el Shadow guardó el documento; no hay sensor de posición del pestillo y el Reed solo mide la puerta, así que un cambio en `desired` o una aceptación del Shadow no prueban movimiento del servo.

19. Tramos: ESP-NOW puede vencer mensajes a los 600 ms; la cola de eventos es de 24 en RAM y descarta al llenarse; un reinicio borra la cola; MQTT QoS 1 no confirma DynamoDB; Lambda puede agotar reintentos sin DLQ. La instantánea se sobrescribe y solo refleja lo más reciente; un latido recupera el estado actual pero no las transiciones. La deduplicación evita repetir, no recuperar lo nunca publicado.

20. Se inicia si el modo es `AUTOMATICO`, el cerrojo está `DESBLOQUEADO`, el Reed está vigente (<3000 ms) y la puerta está `CERRADA`; el intervalo es 5–120 s (10 por defecto). Al vencer se cancela el temporizador y se solicita `SOLICITUD_ESTADO`; se espera hasta 750 ms una `RESPUESTA_ESTADO` correlacionada. Solo si llega a tiempo y dice `CERRADA` se bloquea. Se pide confirmación porque entre la última lectura y el bloqueo la puerta pudo abrirse; bloquear sin confirmación podría golpear a alguien o dañar el mecanismo.

### Parte III

21. **13**; **32**; `([1-9][0-9]{12})#([a-f0-9]{32})` (`chapa-almacenar-eventos:14`).
22. **10**; **5**; **120**; **3000** (`include/configuracion.h:18-21`).
23. **13**; **0**; **90**; **700** (`include/configuracion.h:13-23`).
24. **`desconocido`**; **`desconocido`**; **`automatico`**; **10**; **`false`** (`shadow-inicial.propuesto.json`).

---

### Autoevaluación

- 16/16 en Parte I: dominio de hechos.
- 3–4 en Parte II: puedes defender el diseño.
- 4/4 en Parte III: memorizaste los números clave.
- Si fallas en Shadow/DynamoDB, repasa `01_CONCEPTOS_AWS.md` y `05_BANCO_120_MC_VF.md` secciones C y D.
- Si fallas en flujos, repasa `03_FLUJOS_PUNTA_A_PUNTO.md` y `04_LIMITACIONES_HONESTAS.md`.
