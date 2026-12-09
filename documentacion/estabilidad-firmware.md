# Revision de estabilidad del firmware

> Infraestructura a reconstruir: seguir la [configuracion AWS manual](../aws/configuracion/LEEME.md). Los ARN, mediciones y despliegues descritos como historicos no se han recreado.


> Contrato vigente: [CONTRATO_DATOS.md](../CONTRATO_DATOS.md). Los nombres de los ejemplos se actualizan localmente; las capturas y el inventario de AWS son historicos y no han sido migrados.


Fecha: 27 de noviembre de 2026. Revision del codigo local y comprobaciones con dobles; sin pruebas fisicas, carga a placas ni despliegues. Se conservan los dos ESP32, ESP-NOW, las credenciales autorizadas, los modos de operacion y los angulos y tiempos del servo.

## Hallazgos y correcciones

| Prioridad | Evidencia en el codigo | Correccion y archivos |
| --- | --- | --- |
| Alta | Al vencer el autocierre se desactivaba el temporizador. Un latido o la respuesta Reed cerrada podia activarlo otra vez antes de emitir el bloqueo. | Inhibicion del temporizador mientras se espera confirmacion; liberar la espera despues de procesar el bloqueo. `programas_embebidos/esp32_control/src/ControladorCerradura.cpp`, `include/ControladorCerradura.h`, `src/GestorEnlaceControl.cpp`. |
| Alta | Una confirmacion automatica pendiente podia sobrevivir a un cambio de modo o intervalo. | Cancelarla antes de procesar respuestas cuando cambia la configuracion que origino el autocierre. `GestorEnlaceControl.cpp` e `include/GestorEnlaceControl.h`. |
| Alta | La primera sesion recibida borraba todos los pendientes, incluida la solicitud de estado inicial del control. Los latidos salian sin pendiente y los ACK no establecian sesion; el nodo de sensores podia recibir confirmaciones sin descubrir al control. | Conservar los pendientes durante el primer descubrimiento; latidos con confirmacion y reintentos existentes; descubrir al par mediante ACK correlacionado. `compartido/Protocolo/src/CanalConfiable.cpp`, `programas_embebidos/esp32_sensores/src/GestorEnlaceSensores.cpp`. |
| Alta | Cualquier trama valida renovaba la disponibilidad antes de comprobar sesion y correlacion. | Solo mensajes nuevos aceptados o ACK de un pendiente de la sesion vigente actualizan la recepcion reciente. Un ACK viejo no recupera disponibilidad. `CanalConfiable.cpp`. |
| Alta | El UID se copiaba antes de validar su longitud, en un campo de diez bytes. | Rechazar longitud excesiva y puntero nulo antes de copiar. No cambia la lista ni la decision de autorizacion. `CanalConfiable.cpp`. |
| Media | `Serial.readBytesUntil` podia detener el bucle de sensores esperando un salto de linea. Tampoco admitia correctamente CRLF. | Analizador incremental compartido, ASCII, bufer fijo de 80 bytes y limite de 64 caracteres por ciclo. `esp32_sensores/src/main.cpp`; `MonitorSerie.h` se traslada de `esp32_control/include` a `compartido/Protocolo/src`. |
| Media | El vaciado sin limite de la cola ESP-NOW podia prolongarse si llegaban mas mensajes desde la tarea WiFi. Sus contadores se modificaban desde distintas tareas. | Procesar como maximo seis tramas por ciclo y usar contadores atomicos. `compartido/Protocolo/src/EnlaceEspNow.cpp` y `.h`. |
| Media | La inicializacion ESP-NOW no comprobaba el registro de callbacks ni liberaba el SDK tras un fallo parcial. | Comprobar retornos, registrar el codigo del SDK y liberar una inicializacion incompleta. Deshabilitar el ahorro de energia WiFi durante ESP-NOW. `EnlaceEspNow.cpp`. |
| Media | Mensajes con tildes, categorias distintas y escrituras simultaneas del bucle, WiFi y MQTT. Una presentacion RFID tenia varios registros de la misma decision. | Literales ASCII; categorias comunes; una escritura por mensaje con exclusion entre tareas, bufer de 512 bytes y espera de mutex de hasta 20 ms. Se conserva un evento de acceso y el evento de orden nueva, con diferente significado. `compartido/Protocolo/src/RegistroSerie.h` y emisores de registros de ambos nodos. |
| Media | Reintentos fallidos del RC522 repetian el mismo mensaje cada cinco segundos. | Registrar primera comprobacion y cambios de disponibilidad; conservar los reintentos. `esp32_sensores/src/LectorRFID.cpp`. |
| Media | Tras detectar un AP en otro canal se desconectaba WiFi sin restaurar el canal ESP-NOW en ese mismo camino. Faltaban causas de errores MQTT/TLS. | Intentar restaurar el canal inmediatamente, comprobar ese resultado y registrar intentos WiFi, vencimientos y codigos de error MQTT/TLS. `esp32_control/src/TelemetriaAWS.cpp`. |

## Interpretacion del diagnostico

Ambos `platformio.ini` y ambas constantes `VELOCIDAD_SERIE` coinciden en **115200**. No hay evidencia en el codigo revisado que permita atribuir los caracteres ilegibles observados a reinicios o alimentacion. Existian literales UTF-8 y emisiones desde varias tareas, dos causas de software posibles que se han corregido. La configuracion efectiva de cada terminal USB queda por comprobar.

`traficoReciente` expresa recepcion valida en menos de 3000 ms; no acredita una asociacion ni una desconexion de radio. Los latidos del sensor siguen enviandose cada 1000 ms; ahora usan la misma cola de confirmacion y hasta tres intentos que el resto de mensajes confiables. La disponibilidad se recupera con trafico aceptado. El ACK confirma transporte, no una lectura del Reed.

`estadoPuerta` representa exclusivamente el contacto magnetico reciente. `ultimaOrdenCerrojo` expresa la orden aceptada por el actuador; **no confirma la posicion mecanica del cerrojo**. Se conserva el campo interno y externo `estadoCerrojo` por compatibilidad con el esquema actual; su significado continua siendo estimado. La orden inicial segun el Reed conserva el comportamiento existente y se describe como orden, no como verificacion mecanica.

Categorias: `[INICIO]`, `[COMUNICACION]`, `[SENSOR]`, `[RFID]`, `[SERVO]`, `[EVENTO]`, `[AUTOCIERRE]`, `[WIFI]`, `[MQTT]`, `[AWS]`, `[ERROR]`. No se inventan mensajes `[SHADOW]` de aceptacion: el publicador no consume `update/accepted` ni `update/rejected`. El entorno final `demo_integral_banco` si consume `update/delta`, pero solo para la orden de apertura experimental del SG90; no aplica cambios de modo ni autocierre desde la nube.

## Memoria, bloqueos y limites conservados

- Colas fijas: seis tramas de recepcion, cuatro envios pendientes y, cuando AWS esta habilitado, 24 eventos y una instantanea sobrescribible. No se ampliaron. Se valida el UID antes de copiarlo.
- La consola utiliza memoria fija y no espera lineas. `enlace estado` muestra heap libre y minimo observado, ademas de contadores del enlace. No hay mediciones reales de heap o pila en esta revision.
- El registro utiliza 512 bytes de pila por llamada y un mutex compartido. Puede truncar una linea larga o descartar un registro si el mutex no esta disponible en 20 ms; esto no descarta el evento de negocio ni modifica su envio a AWS. La escritura UART puede esperar al controlador; no se afirma que todo el firmware sea libre de bloqueos.
- MFRC522 `PCD_Init/PCD_Reset` contiene esperas sincronas en la biblioteca instalada. Los reintentos siguen separados cinco segundos. Se mantiene esta integracion; medir su duracion con el lector desconectado y su efecto sobre los ACK.
- La red AWS trabaja en una tarea separada, con reconexion WiFi cada 30 s y MQTT cada 10 s. La tarea tiene 6144 bytes de pila; verificar su margen con TLS activo. Los eventos en RAM se pierden si se reinicia el dispositivo o se llenan las colas; no se agrego almacenamiento persistente.
- ESP-NOW y WiFi comparten radio: el AP debe mantener el canal configurado y el BSSID previsto. AWS solo se compila en `telemetria_aws`; no explica sintomas de una compilacion `esp32dev` sin telemetria. Una configuracion ESP-NOW invalida requiere correccion local y nuevo arranque; no se agregan canales alternativos ni nuevos pares.
- Actualizacion posterior de transporte: se elimina el adelantamiento de pendientes mediante una cola FIFO con un envio en vuelo. Las tramas atrasadas no entregadas se rechazan sin ACK; los duplicados conocidos se reconfirman. Sus contadores y ACK no equivalen a persistencia en AWS. Ver detalle al final.

## Validacion acotada

Se ejecutaron seis casos de regresion en `pruebas/pruebas_estabilidad.cpp`: temporizador unico, conservacion de la solicitud inicial, disponibilidad con latidos confirmados y rechazo de ACK obsoleto, limites del UID, consola fragmentada/CRLF y cancelacion de autocierre al cambiar a manual. Resultado: **6 correctos, 0 fallos**. Los dobles existentes se comparten mediante `pruebas/SoporteEnlace.h`.

Se compilaron nueve unidades con el compilador Xtensa ESP32 instalado, incluyendo ambos `main.cpp`, ESP-NOW y telemetria AWS. Esto comprueba tipos y cabeceras, no el enlace final, el consumo final de memoria ni el funcionamiento fisico. No se ejecuto la bateria completa ni se cargaron placas.

Para repetir solo los casos puntuales: `python pruebas/ejecutar_pruebas.py estabilidad`. El ejecutor ahora permite seleccionar grupos por nombre.

## Comprobaciones fisicas pendientes

1. En cada ordenador, configurar el puerto correcto a 115200, 8N1 y sin control de flujo; capturar los bytes recibidos si reaparecen caracteres ilegibles. Comparar terminal y captura, sin inferir un reinicio por el aspecto del texto. Conservar la salida de arranque y el instante del problema.
2. Mantener las placas sin actividad fisica durante varios minutos: comprobar recepcion de latidos y disponibilidad en ambos sentidos; registrar `enlace estado` antes y despues. Repetir con AWS deshabilitado y habilitado.
3. Abrir con cada credencial autorizada, cerrar la puerta y comprobar un unico inicio del temporizador y una unica orden de bloqueo tras confirmacion. Abrir durante la espera y cambiar de modo/intervalo: no debe ejecutarse la confirmacion anterior.
4. Desconectar temporalmente comunicacion o lector RFID y observar recuperacion, reintentos, agotados y obsoletos. Medir la duracion de las llamadas del RC522 y los intervalos reales entre latidos.
5. Con AWS activo, interrumpir/restaurar el AP, comprobar su canal y confirmar que sigue funcionando ESP-NOW. Registrar heap minimo y comprobar margen de pila durante TLS y reconexiones. No introducir credenciales en las capturas compartidas.
6. Verificar recorrido y enclavamiento del SG90 por observacion directa. El Reed solo confirma puerta abierta/cerrada; ninguna lectura actual confirma que el pestillo haya alcanzado su posicion.

## Correccion posterior: orden de entrega y significado del ACK

**Causa exacta.** El canal anterior enviaba cuatro pendientes concurrentes, confirmaba cada trama antes de comprobar su secuencia y usaba una unica secuencia maxima para todas las clases de datos. Ejemplo: se perdia Reed 21 (abierta), llegaba latido 22 (cerrada), y la retransmision de Reed 21 recibia ACK pero se descartaba. El emisor retiraba su pendiente creyendo que habia llegado, y el controlador nunca recibia ese cambio. Con el mismo patron, una presentacion RFID podia desaparecer sin generar el evento de acceso correspondiente.

**Efecto sobre integridad.** Los latidos pueden recuperar el estado mas reciente de puerta, pero no reconstruyen transiciones intermedias. Si el controlador nunca recibe una apertura/cierre, no genera su evento para `TelemetriaAWS`, la regla y DynamoDB; ninguna deduplicacion en Lambda recupera un mensaje que nunca se publico. El resultado puede ser una instantanea actual correcta con un historico incompleto.

**Correccion acotada.** Se conservan ESP-NOW, protocolo v2 de 34 bytes y cuatro posiciones de envio. Solo se transmite la cabeza FIFO. Los siguientes datos no salen hasta confirmar o agotar esa cabeza. El receptor recuerda ocho secuencias realmente entregadas: reconfirma sus duplicados sin ejecutar otra vez el consumidor. Una secuencia atrasada desconocida, una sesion retirada o un mensaje sin consumidor no recibe ACK. El ACK nuevo sale despues de la llamada de entrega local. Si esa entrega contiene un rechazo de autorizacion, se confirma igualmente su recepcion, no su autorizacion. No se modifica el controlador de acceso ni se entrega una lectura antigua por encima de una posterior.

La comparacion de secuencias es modular y admite pasar de UINT32_MAX a 1; cero sigue reservado. No se exige continuidad: los ACK tambien consumen secuencias. La comparacion supone diferencias menores que medio espacio de 32 bits dentro de una sesion. La memoria de sesiones retiradas sigue acotada a cuatro; no se introduce una garantia criptografica o persistente contra reproducciones.

**Desconexiones y limites de memoria.**

| Tramo | Cola / limite | Recuperacion y perdida posible |
| --- | --- | --- |
| Recepcion ESP-NOW | Seis tramas RAM | Si se llena, la trama no llega al canal ni recibe ACK. El emisor puede reintentar dentro de su presupuesto; el desbordamiento se contabiliza. |
| Envio confiable | Cuatro mensajes, uno en vuelo | Hasta tres intentos, intervalo de 200 ms. Vencen a los 600 ms desde crearse, incluida la espera en cola. Los pendientes aun no enviados tambien pueden vencer. No se prometen cuatro entregas por cada ventana ni retencion durante una desconexion larga. |
| Cambio de arranque del par | Cancelacion de pendientes previos | Se conserva la cancelacion para no reproducir solicitudes sobre otro arranque, ahora con contador `canceladosSesion`. El primer descubrimiento conserva los pendientes iniciales. |
| Eventos de negocio hacia AWS | 24 eventos RAM | Cuando no hay WiFi/MQTT/SNTP, se conservan hasta llenar la cola. Al llenarse, se descartan eventos nuevos y aumenta el contador AWS. Reiniciar el control pierde esa cola. |
| Instantanea AWS | Una observacion sobrescribible | Se conserva solo el estado mas reciente. No es un historico de todas las lecturas ni permite reconstruir aperturas perdidas. |
| Buzon MQTT QoS 1 | Umbral previo de 4096 bytes | Presion de memoria retrasa el encolado. Se mantiene el ID del evento de cabeza entre intentos, incluso si cambia el reloj; solo se libera tras encolar o descartar esa cabeza. El umbral no es persistencia en disco ni una garantia de entrega a DynamoDB. |

Un enlace que vuelve antes del vencimiento solo recupera pendientes si algun intento o ACK alcanza el otro lado; no hay garantia por la mera duracion de la desconexion. Pasado el presupuesto, un latido nuevo vuelve a aportar el estado actual, pero lo que ocurrio durante el corte puede quedar sin registro. No se agregan almacenamiento flash, colas ilimitadas ni reenvios tardios de RFID. Una trama ya en vuelo puede demorarse: `tiempoActivoMs` pertenece al reloj del emisor y no se compara con el del receptor para inventar una edad exacta.

Un ACK significa entrega al consumidor local, no retencion duradera en la cola AWS. La funcion de notificacion actual devuelve `void`: el transporte no conoce si el publicador pudo retener el evento en su cola. PUBACK y aceptacion del encolado MQTT tampoco confirman la escritura DynamoDB. Tras agotar reintentos de Lambda sin un destino persistente de fallos puede perderse otro evento. La escritura condicional evita duplicados de un mismo ID mientras exista la fila; no asegura integridad del 100 %.

**Diagnostico sin repeticion.** `enlace estado` en cada placa muestra `pendientes`, `entregados`, `duplicados`, `obsoletos`, `rechazadosSinACK`, `canceladosSesion`, `reintentos`, `agotados` y desbordamientos. No se imprime una linea por cada latido, reintento o duplicado. Comparar ambos lados con los descartes AWS para localizar en que tramo se pierde informacion; los contadores solo viven durante ese arranque.

**Compatibilidad y validacion.** Actualizar ambos firmwares para obtener la correccion de orden de envio; mantener un emisor antiguo con cuatro vuelos concurrentes conserva el riesgo de adelantamiento. No cambio el formato binario ni el contrato JSON. Pasaron los doce casos puntuales de estabilidad, incluyendo perdida inicial de Reed, duplicado conocido, atrasado desconocido sin ACK, saturacion/vencimiento, ACK de un mensaje aun no enviado, desbordamiento de secuencia y cambio de sesion. Los dobles y las expectativas de las pruebas de enlace se ajustaron al orden FIFO; la bateria completa no se ejecuto. No se realizaron pruebas fisicas ni operaciones AWS.

Pendiente fisico: provocar una perdida breve controlada, observar Reed abierto/cerrado y comprobar que `entregados` conserva el orden y no se repite una orden RFID. Repetir con corte mayor que el presupuesto y verificar agotados y recuperacion de la ultima lectura, sin esperar un historico completo. No atribuir retrasos o caracteres ilegibles a una causa electrica sin medirla.

Comprobacion de compilacion de esta correccion: tres unidades modificadas del control y dos de sensores compilaron con el compilador Xtensa instalado, incluyendo el canal compartido en cada nodo y el publicador AWS. No se enlazaron imagenes completas ni se cargaron dispositivos.
