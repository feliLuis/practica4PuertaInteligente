# 04 — Limitaciones honestas (lo que el sistema NO hace)

> En una defensa, reconocer un límite con precisión vale más que exagerar una función. Estas frases están listas para usar.

## 1. La cerradura no tiene confirmación física

- El **Reed mide la puerta**, no el pestillo. No hay sensor que diga si el cerrojo alcanzó su posición.
- `estadoCerrojo` es la **última orden PWM estimada**, no una medición (`CONTRATO_DATOS.md`, `documentacion/revision-shadow.md:62-66`).
- `ejecutado` (`ResultadoEvento::EJECUTADO`) significa **orden emitida/procesada**, no movimiento completado (`ControladorCerradura.cpp:132-140`).
- `posicionMecanicaConfirmada` **nunca** se afirma `true`.
- Frase defendible: *"Puedo demostrar que el servo recibió la orden; no puedo demostrar que el pestillo se movió. Por eso el estado se llama 'última orden' y no 'cerrojo bloqueado'."*

## 2. La tarjeta solo desbloquea; no bloquea

- `ListaCredenciales::agregar` rechaza cualquier acción distinta de `DESBLOQUEAR` (`ListaCredenciales.cpp:13-17`).
- Bloquear exige **Reed reciente (<3000 ms)** y **puerta cerrada** (`ControladorCerradura.cpp:120-124`).
- Si no hay lectura de puerta, el bloqueo se rechaza con `datos_sensor_no_disponibles`; si está abierta, `puerta_no_cerrada`.
- Frase defendible: *"Una tarjeta no puede cerrar por seguridad: cerrar a ciegas podría golpear a alguien. El bloqueo automático solo ocurre con puerta cerrada confirmada por el Reed."*

## 3. Alexa no controla todo

- Alcance: **7 consultas + 1 apertura experimental** del SG90 (`aws/alexa/LEEME.md`).
- **No** cierra, **no** cambia modo, **no** cambia autocierre, **no** vincula usuarios por voz.
- La apertura por voz solo existe en `demo_integral_banco`; es experimental.
- Frase defendible: *"La skill consulta el Shadow y, en el banco, registra una orden de apertura. No es un control remoto de producción ni un sistema de seguridad certificado."*

## 4. No hay pruebas físicas ni despliegue verificado

- `documentacion/estabilidad-firmware.md` y `revision-shadow.md` dicen explícitamente: revisión de código y dobles, **sin pruebas físicas, sin carga a placas, sin despliegues**.
- Las pruebas locales usan dobles de AWS; no publican en servicios reales (`revision-shadow.md:51-58`).
- **No verificado en consola AWS**: política asociada, regla desplegada, tablas creadas, certificados y variables de entorno reales.
- Frase defendible: *"El repositorio demuestra el diseño y la compilación; la validación física y el despliegue quedan como trabajo pendiente y así se documenta."*

## 5. La nube no reconstruye todo el historial

- La cola de eventos es **RAM, 24 elementos**; al llenarse se descartan los nuevos (`estabilidad-firmware.md:81`).
- Un reinicio del control **pierde** la cola: no hay flash ni persistencia.
- La instantánea del Shadow es **una sola, sobrescribible**; no es un histórico (`:82`).
- Un latido recupera el estado actual, pero **no reconstruye transiciones** perdidas (`:68`).
- Frase defendible: *"La nube es best-effort: puedo perder eventos durante cortes largos. La deduplicación evita repetir un evento publicado, no inventa uno que nunca se publicó."*

## 6. QoS 1 no es entrega garantizada a DynamoDB

- `PUBACK` confirma el intercambio MQTT; no la escritura en la tabla (`estabilidad-firmware.md:87`).
- `update/accepted` confirma que Shadow **almacenó** el documento, no que el servo se movió.
- La Lambda de historial **relanza** ante un fallo de DynamoDB para que Lambda reintente; si se agotan los reintentos y no hay DLQ, el evento puede perderse (`:87`).
- Frase defendible: *"Hay al-menos-una-vez en MQTT y escritura condicional en DynamoDB, pero no un exactly-once extremo a extremo."*

## 7. La deduplicación tiene una ventana

- Se usa `attribute_not_exists(claveEvento)`: si la fila existe, el duplicado se rechaza.
- DynamoDB **TTL es diferido**: la fila puede desaparecer después de 30 días; un reenvío muy tardío del mismo `idEvento` podría insertarse de nuevo.
- `claveEvento` depende de `marcaTiempo` del `idEvento`; si el reloj del dispositivo está mal, el evento se rechaza (`marca_tiempo_ocurrencia_invalida`) o se ordena mal.
- Frase defendible: *"La idempotencia es práctica mientras la fila exista; no es una garantía criptográfica eterna."*

## 8. Dependencia del reloj

- Publicar exige hora UTC válida ≥ **2024-01-01** (`EPOCA_MINIMA_MS`); sin SNTP no hay telemetría.
- La Lambda tolera **±5000 ms** entre `marcaTiempo` y el prefijo del `idEvento`; y `marcaTiempo` no puede adelantar más de 5 s al ingreso.
- Alexa exige instantánea de hasta **60 s**; una orden vence a los **30 s**.
- Frase defendible: *"Sin hora razonable no se publica; es una decisión de integridad, no un olvido."*

## 9. Inconsistencias de configuración reales

1. **Canal ESP-NOW**: la copia local declara `5`; la plantilla, `RecursosAWS::CANAL_ESP_NOW` y `parametros.ejemplo.json` declaran `1`. `DiagnosticoIntegracion.cpp:37-38` exige igualdad con `static_assert`. Debe corregirse localmente antes de cargar.
2. **Regla RFID → Lambda**: no está versionada en el repo; solo el contrato dice que añade `origenIoT`.
3. **Partición de credenciales**: el dispositivo es `chapa-inteligente-01`, pero la Lambda busca en `chapa-inteligente-9000` (`CONTRATO_DATOS.md:186-189`).
4. **`CredencialesChapa`**: usada por la Lambda pero ausente de `tablas-dynamodb.propuestas.json`.
5. **JSON histórico**: `desplegado-sanitizado.json` no coincide con los nombres actuales; no es fuente de verdad.

## 10. ESP-NOW: límites de radio y seguridad

- ESP-NOW y WiFi **comparten radio**; el AP debe mantener canal y BSSID (`estabilidad-firmware.md:43-44`).
- La configuración de laboratorio usa **cifrado ESP-NOW deshabilitado** (`ESPNOW_CIFRADO_HABILITADO=0`); no es un enlace seguro de producción.
- El canal fiable recuerda **8 secuencias**; no es una garantía criptográfica contra reproducción (`:72`).
- No se añaden canales alternativos ni almacenamiento persistente (`:44`).

## 11. Bloqueos y tiempo real

- `PCD_Init/PCD_Reset` del MFRC522 tienen esperas **síncronas**; la biblioteca puede bloquear (`estabilidad-firmware.md:42`).
- La escritura UART puede esperar al controlador; el firmware **no** se declara libre de bloqueos (`:41`).
- El registro serie usa 512 bytes de pila y un mutex con espera máxima de 20 ms; puede truncar una línea, pero **no descarta el evento de negocio** (`:41`).
- Frase defendible: *"Es un prototipo funcional; no es un sistema de tiempo real duro."*

## 12. El servidor no consume `desired` salvo el banco

- El firmware físico **no** consume `update/delta`; solo `demo_integral_banco` lo hace para apertura (`estabilidad-firmware.md:35`).
- Por eso cambiar `desired.modoOperacion` o `segundosAutocierre` desde la nube **no** se aplica en el dispositivo físico: la skill solo consulta y, en el banco, abre.
- Frase defendible: *"La reconciliación de configuración existe en el consumidor virtual de pruebas, no en el firmware físico."*

## 13. Cierre y modo: decisiones de seguridad

- Modo `BLOQUEADO` rechaza desbloqueos (`ControladorCerradura.cpp:118-119`).
- El temporizador se cancela si cambia el modo o el intervalo mientras hay una confirmación pendiente (`GestorEnlaceControl.cpp:44-51`).
- No hay reintento automático de bloqueo tras un fallo: se evita un bucle de órdenes (`ControladorCerradura.cpp:202`).
- Frase defendible: *"Prefiero no bloquear a bloquear sin confirmación; el fallo es visible en el evento y en la consola."*

## 14. Tabla de "no lo hace / sí lo hace"

| Pregunta típica | Respuesta honesta |
|---|---|
| ¿Confirma que el cerrojo se movió? | No; solo la orden PWM. El Reed confirma puerta. |
| ¿Alexa puede cerrar? | No. Solo consulta y apertura experimental. |
| ¿Se probó en hardware real? | No en esta revisión; hay compilación y dobles. |
| ¿Se pierde un evento si se cae WiFi? | Se retiene en RAM hasta 24; luego se descarta. |
| ¿Se duplica si MQTT reintenta? | La Lambda deduplica por `claveEvento`. |
| ¿El histórico es eterno? | No; TTL de 30 días (diferido). |
| ¿La tarjeta puede bloquear? | No; solo desbloquear. |
| ¿El modo se cambia por voz? | No. |
| ¿La política del dispositivo permite todo? | No; mínimo privilegio por tópico. |
| ¿El sistema es de producción? | No; es una práctica académica con límites documentados. |
