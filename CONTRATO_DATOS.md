# Contrato de datos de la cerradura inteligente

La [guia de Alexa](aws/alexa/LEEME.md) detalla como se distinguen en voz
los reportes, las solicitudes pendientes y la ausencia de confirmacion mecanica.

Los nombres y destinos de la infraestructura se parametrizan en
[parametros.ejemplo.json](aws/configuracion/parametros.ejemplo.json), con instrucciones
en la [guia AWS manual](aws/configuracion/LEEME.md). Los nombres de tabla indicados
aqui son las referencias actuales, no recursos cuya existencia se haya comprobado.

Contrato local unificado, 27 de noviembre de 2026. Se aplica a firmware, telemetria MQTT, Device Shadow, las dos Lambda, DynamoDB y las ranuras propias de Alexa. Todos los ejemplos son ficticios. En esta revision se actualizaron la politica IoT y la Lambda `chapa-skill-alexa` en AWS; no se migraron datos historicos ni se cargo firmware a los dispositivos.

## Reglas y significado

- Los nombres personalizados usan camelCase sin tildes y distinguen mayusculas. Los valores enumerados son cadenas minusculas sin tildes. No hay alias para los nombres antiguos.
- **El Reed mide la puerta, no el cerrojo.** `estadoCerrojo` es un estado estimado a partir de la ultima orden PWM emitida satisfactoriamente. `bloqueado` no demuestra enclavamiento mecanico; `desbloqueado` tampoco demuestra recorrido completo. Alexa debe explicar esta limitacion.
- `ejecutado` indica que el componente proceso el evento o emitio la orden correspondiente; no acredita movimiento fisico, entrega MQTT, aceptacion de Shadow ni escritura en DynamoDB. Esas confirmaciones pertenecen a capas diferentes.
- `sensoresDisponibles` es un booleano de alcance limitado: hay una lectura Reed valida y reciente en el control, con vigencia menor de 3000 ms. No agrega disponibilidad del RC522, AWS, WiFi o servo. Con `false`, `estadoPuerta` se publica como `desconocido`. El publicador lo deriva de la lectura vigente del controlador. El dispositivo virtual representa una lectura ficticia del objeto de laboratorio.
- `marcaTiempo` siempre es un numero entero UTC, milisegundos desde Unix Epoch. En un evento representa su ocurrencia; en `reported`, la captura/publicacion de la instantanea. `marcaTiempoIngreso` representa la recepcion por la regla IoT y usa el mismo tipo y unidad. Las horas se muestran como ISO 8601 solo en interfaces humanas y en la clave de ordenacion.
- El contrato describe la funcionalidad existente. El firmware del entorno `demo_integral_banco` publica `reported` y eventos, y **consume `desired.orden` desde `update/delta`** para repetir la orden PWM del SG90. La Lambda Alexa escribe solo la orden de apertura experimental. El sondeo virtual no actua sobre hardware; el actuador de las pruebas es un doble local. Ninguna orden remota cierra ni confirma posicion mecanica.

## Atributos principales

Los atributos de un evento no se copian todos a Shadow: los perfiles de cada mensaje se describen despues de la tabla. Un atributo opcional se omite; no se sustituye por una cadena `"null"`.

| Atributo | Tipo de dato | Valores permitidos | Responsable | Significado | Ejemplo | Limitaciones |
| --- | --- | --- | --- | --- | --- | --- |
| `estadoPuerta` | cadena | `abierta`, `cerrada`, `desconocido` | Sensores leen Reed; control valida vigencia y publica | Estado de la hoja de la puerta | `"cerrada"` | Antirrebote 100 ms; desconocido sin lectura reciente. No confirma pestillo. |
| `estadoCerrojo` | cadena | `bloqueado`, `desbloqueado`, `desconocido` | Control del actuador; virtual conserva desconocido | Estimacion segun ultima orden PWM aceptada | `"desbloqueado"` | Sin realimentacion mecanica; desconocido antes de una orden aceptada. No inferirlo del Reed en los consumidores. |
| `modoOperacion` | cadena | `manual`, `automatico`, `bloqueado` | Control; Alexa solo lo consulta y verifica | Modo actual en `reported` | `"automatico"` | La voz no cambia el modo. El modo bloqueado impide la apertura experimental. |
| `segundosAutocierre` | entero | 5 a 120 inclusive | Control; Alexa solo lo consulta | Duracion configurada en segundos | `10` | La voz no cambia el intervalo; no es tiempo restante ni garantiza cierre. |
| `sensoresDisponibles` | booleano JSON | `true`, `false` | Control, derivado de la lectura Reed vigente | Disponibilidad de datos de puerta para las comprobaciones locales | `true` | No es una lista de dispositivos ni un estado de conexion de radio; no confirma RC522 o cerrojo. |
| `origen` | cadena | `rfid`, `voz`, `borde`, `nube` | Componente que origina el evento | Causa logica de la operacion | `"rfid"` | No identifica al usuario ni es una prueba de autenticidad. `diagnostico` se queda local, sin publicacion AWS. |
| `tipoEvento` | cadena | `acceso`, `desbloqueo`, `bloqueo`, `puerta`, `sensor`, `modo`, `autocierre`, `lectura`, `solicitud` | Control/serializador o dispositivo virtual | Clase del evento | `"acceso"` | `bloqueo/desbloqueo` registran orden PWM emitida, no posicion confirmada. Un rechazo se clasifica como solicitud cuando corresponde. |
| `resultado` | cadena | `ejecutado`, `rechazado` | Componente que procesa la operacion | Resultado logico del evento | `"ejecutado"` | No significa confirmacion fisica ni persistencia. |
| `motivo` | cadena | Texto/codigo en espanol de hasta 64 caracteres; firmware emite codigos ASCII minusculos, numeros y `_` | Control o productor | Explicacion del resultado | `"orden_pwm_emitida"` | Opcional en ingesta. Firmware dispone de 47 caracteres utiles y omite de AWS eventos de simulacion/diagnostico. No usar como autorizacion. |
| `marcaTiempo` | entero | Epoch UTC en ms, de 0 a menos de 4102444800000; en eventos, igual al prefijo temporal de `idEvento` | Productor; control tras sincronizar hora | Ocurrencia del evento o captura de la instantanea y marca de la ultima tarjeta RFID | `1795550000000` | Eventos tienen prefijo de 13 digitos y primer digito distinto de cero. Antes de SNTP se reconstruye la hora desde reloj monotonico; no es medicion fisica exacta. Alexa admite instantaneas de hasta 60 s y tolerancia futura de 5 s, sin cambios de esos limites. |
| `marcaTiempoServo` | entero | Epoch UTC en ms, mismo rango que `marcaTiempo` | `ordenarServoBanco` en el entorno `demo_integral_banco` | Ultima orden PWM emitida al SG90, por RFID o por voz | `1795550001000` | Se publica dentro de `bancoRFID`; no sustituye `bancoRFID.marcaTiempo`. Alexa la usa para `ConsultarServo` y para evitar repetir una apertura ya ordenada. No confirma posicion mecanica. |
| `secuencia` | entero | 0 a 4294967295 | Control | Numero del evento durante el arranque actual | `8` | Opcional; se reinicia al arrancar y no sustituye `idEvento`. La secuencia de transporte ESP-NOW es independiente. |
| `idEvento` | cadena | `13 digitos Epoch ms#32 caracteres hexadecimales minusculos` | Publicador | Identidad estable del mensaje que se reenvia para deduplicacion | `"1795550000000#0123456789abcdef0123456789abcdef"` | No reconstruir al reenviar el mismo mensaje. Un nuevo evento genera otro ID. El colector valida coherencia temporal y tolera hasta 5 s de futuro respecto al ingreso. |
| `idCredencial` | cadena | Alias opaco en espanol de hasta 32 caracteres | Lista local de credenciales; colector si el productor lo envia | Alias de credencial, nunca UID crudo | `"tarjeta-demo"` | Opcional. Por privacidad, el firmware conserva su politica de omitirlo en MQTT; alias local de hasta 23 caracteres utiles. No identifica por si solo a una persona ni habilita acceso. |

`desconocido` se escribe igual para puerta y cerrojo: no se alterna con `desconocida`. Las frases habladas pueden usar gramatica natural y tildes; los datos conservan los valores canonicos.

Motivos actuales incluyen `puerta_abierta`, `puerta_cerrada`, `sensor_conectado`, `sensor_sin_conexion`, `sesion_sensor_cambiada`, `credencial_autorizada`, `uid_desconocido`, `modo_bloqueado`, `datos_sensor_no_disponibles`, `puerta_no_cerrada`, `fallo_orden_servo`, `orden_pwm_emitida`, `sin_cambio`, `temporizador_autocierre_iniciado`, `modo_actualizado`, `autocierre_actualizado`, `autocierre_fuera_de_rango`, `confirmacion_bloqueo_no_disponible`, `lectura_periodica`, `salida_sensor`, `voz_sin_cambio`, `orden_sg90_90_emitida` y `fallo_orden_sg90`. Son diagnosticos, no comprobaciones adicionales de autorizacion.

## Campos auxiliares y de almacenamiento

| Atributo | Tipo / valores | Responsable | Significado y ejemplo | Limitaciones |
| --- | --- | --- | --- | --- |
| `nombreObjeto` | cadena de 1 a 128 caracteres, `[A-Za-z0-9:_-]` en ingesta | Regla IoT desde `topic(2)`; tabla de vinculos | Objeto propietario, `"chapa-demo-01"` | La regla lo deriva del topico; no confiar en un campo enviado por el dispositivo. El firmware limita su configuracion a letras, numeros, `_` y `-`. |
| `marcaTiempoIngreso` | entero Epoch UTC ms, rango anterior | Regla IoT | Momento de ingreso, `1795550000200` | No es hora del sensor ni de la escritura final en DynamoDB. |
| `claveEvento` | cadena ISO UTC de ocurrencia con milisegundos + `#` + sufijo de `idEvento` | Lambda de historial | SK, `"2026-11-24T19:53:20.000Z#0123456789abcdef0123456789abcdef"` | No cambia cuando se reenvia el mismo evento. |
| `caducidad` | entero Epoch UTC en **segundos** | Lambda de historial | TTL: ingreso/1000 truncado + `RETENCION_DIAS` (30 por defecto), `1798142000` | Es la excepcion explicita de unidad; la eliminacion TTL no es inmediata. |
| `diferido` | booleano | Publicador | Evento enviado mas de 1000 ms despues de capturarse, `true` | Opcional; no mide latencia total ni confirma perdida. |
| `simulado` | booleano | Control/colector | Marca de diagnostico local, `true` | Si se incluye en ingesta de historial, solo se acepta `false`; simulacion y diagnostico del firmware no se publican. El objeto virtual de laboratorio se distingue por su identidad y no prueba un sensor real. |
| `idUsuario` | cadena opaca | Contexto obligatorio Alexa `userId`, adaptado por Lambda | PK de `VinculacionesAlexa`, `"usuario-ficticio"` | No publicar en telemetria ni considerar prueba de posesion fisica del dispositivo. |
| `fechaVinculacion` | cadena ISO 8601 UTC | Lambda Alexa | Fecha de vinculacion administrativa | No es `marcaTiempo` de un evento y conserva su tipo documental. |
| `orden` | objeto con `id`, `accion`, `venceEn` | Lambda Alexa en `desired`; consumida por `demo_integral_banco` | Solicitud activa: `{"id":"orden-demo","accion":"desbloquear","venceEn":1795550030000}` | La validacion acepta historico `bloquear/desbloquear`, pero la habilidad activa solo escribe `desbloquear`. `venceEn` es Epoch ms. El firmware aplica la orden si no vencio y limpia `desired.orden` con `version`. |
| `resultadoOrden` | objeto con `id`, `resultado` | Doble de actuador de pruebas, leido por Alexa | Correlacion de la solicitud, `{"id":"orden-demo","resultado":"ejecutado"}` | No publicado por el firmware real ni por el sondeo virtual de telemetria; tampoco confirma mecanica. El firmware real usa la limpieza de `desired.orden` como seguimiento. |

Los documentos `state`, `desired`, `reported`, `delta`, `version`, `metadata`, `timestamp` y `clientToken`, las propiedades del protocolo Alexa (`request`, `type`, `intent`, `slots`, `userId`, etc.), las operaciones del SDK y los sufijos MQTT `accepted/rejected` conservan sus nombres reservados. `timestamp()` es la funcion SQL de AWS; su resultado se adapta al atributo propio `marcaTiempoIngreso`.

## Perfiles y ejemplos ficticios

### Evento MQTT de orden emitida

Topico: `chapa/chapa-demo-01/eventos`. La apertura de la puerta y la posicion real del pestillo no se deducen de este mensaje. El firmware omite `idCredencial` por privacidad; otros productores ya admitidos pueden enviarlo como alias opcional.

```json
{
  "idEvento": "1795550000000#0123456789abcdef0123456789abcdef",
  "marcaTiempo": 1795550000000,
  "tipoEvento": "bloqueo",
  "origen": "borde",
  "resultado": "ejecutado",
  "motivo": "orden_pwm_emitida",
  "estadoPuerta": "cerrada",
  "estadoCerrojo": "bloqueado",
  "modoOperacion": "automatico",
  "segundosAutocierre": 10,
  "sensoresDisponibles": true,
  "secuencia": 8,
  "diferido": false
}
```

La ingesta exige `nombreObjeto` y `marcaTiempoIngreso` anadidos por la regla, mas `idEvento`, `marcaTiempo`, `tipoEvento`, `origen` y `resultado`. Ademas exige `estadoPuerta` para lectura/puerta, `estadoCerrojo` para bloqueo/desbloqueo, `modoOperacion` para modo y `segundosAutocierre` para autocierre. Los eventos de bloqueo/desbloqueo deben tener resultado ejecutado y el estado estimado correspondiente. Los demas atributos son opcionales en ingesta; el publicador fisico envia una instantanea mas completa como en el ejemplo.

Una lectura periodica usa `tipoEvento="lectura"`, `origen="borde"`, `resultado="ejecutado"`, `motivo="lectura_periodica"` y los cinco atributos de instantanea; no inventa una secuencia de evento del controlador.

### Actualizacion de Device Shadow

```json
{
  "state": {
    "reported": {
      "estadoPuerta": "cerrada",
      "estadoCerrojo": "bloqueado",
      "modoOperacion": "automatico",
      "segundosAutocierre": 10,
      "sensoresDisponibles": true,
      "marcaTiempo": 1795550000000,
      "bancoRFID": {
        "activo": true,
        "ultimoAlias": "tarjeta-2",
        "resultadoAutorizacion": "autorizada",
        "posicionOrdenadaSG90": 90,
        "posicionMecanicaConfirmada": false,
        "marcaTiempo": 1795550000000,
        "marcaTiempoServo": 1795550001000
      }
    }
  }
}
```

`bancoRFID` se publica cuando el banco experimental esta activo e incluye siempre `activo=true`. `resultadoAutorizacion="sin_lectura"` significa que no hubo lectura RFID en la sesion actual; no es una autorizacion. `ultimoAlias` y `marcaTiempo` se envian como `null` mientras no exista una lectura vigente: AWS Shadow elimina esas claves del documento leido, por lo que su ausencia es esperada y no debe interpretarse como un valor caducado. No se rellenan con la hora de publicacion. `marcaTiempoServo` se reconstruye desde el reloj monotónico cuando la orden PWM ocurrio antes de SNTP; esa marca estima la hora de la orden, nunca la de publicacion ni sustituye a `marcaTiempo`. Tras arrancar con el SG90 en 0 grados pueden publicarse juntos `posicionOrdenadaSG90=0` y `posicionMecanicaConfirmada=false`: el primero es la orden PWM emitida y el segundo niega la confirmacion fisica.

Un periodo sin lectura Reed se representa con `estadoPuerta="desconocido"` y `sensoresDisponibles=false`; la ultima estimacion del cerrojo puede conservarse. Un reporte reciente en AWS no demuestra por si solo un Reed reciente si su estado es desconocido. El publicador encola actualizaciones, pero no consume `update/accepted` o `update/rejected`: no afirmar aceptacion de Shadow desde el retorno local del envio. En `demo_integral_banco` el publicador si consume `update/delta` para la orden de apertura experimental.

Orden de apertura experimental escrita por la Lambda Alexa y consumida por el firmware:

```json
{
  "state": {
    "desired": {
      "estadoCerrojo": null,
      "orden": {
        "id": "solicitud-alexa-123",
        "accion": "desbloquear",
        "venceEn": 1795550030000
      }
    }
  },
  "version": 1162
}
```

`delta` entrega `state.desired.orden` al firmware. El firmware no accepta `modoOperacion` ni `segundosAutocierre` desde la voz, no escribe estado del sensor en `desired` y no trata un valor deseado como estado observado. Tras aplicar o descartar la orden publica `{"state":{"desired":{"orden":null,"estadoCerrojo":null}},"version":...}`; la accion ejecutada se reporta como evento `origen=voz` y como `bancoRFID.marcaTiempoServo`, nunca como confirmacion mecanica.

### Item de DynamoDB

Tabla local propuesta: `HistorialChapa`, PK `nombreObjeto`, SK `claveEvento`, TTL `caducidad`. Las marcas de tiempo siguen siendo numeros DynamoDB, no cadenas ISO.

```json
{
  "nombreObjeto": "chapa-demo-01",
  "claveEvento": "2026-11-24T19:53:20.000Z#0123456789abcdef0123456789abcdef",
  "idEvento": "1795550000000#0123456789abcdef0123456789abcdef",
  "marcaTiempo": 1795550000000,
  "marcaTiempoIngreso": 1795550000200,
  "caducidad": 1798142000,
  "tipoEvento": "bloqueo",
  "origen": "borde",
  "resultado": "ejecutado",
  "motivo": "orden_pwm_emitida",
  "estadoPuerta": "cerrada",
  "estadoCerrojo": "bloqueado",
  "modoOperacion": "automatico",
  "segundosAutocierre": 10,
  "sensoresDisponibles": true,
  "secuencia": 8,
  "diferido": false
}
```

La escritura condicional por clave evita duplicados con el mismo objeto e ID aun cuando cambie la hora de ingreso. No garantiza que se hayan publicado todos los eventos ni resuelve perdidas antes de llegar al broker.

## Adaptaciones entre componentes

| Componente | Adaptacion local |
| --- | --- |
| Sensores y ESP-NOW | El protocolo binario v2 conserva la trama de 34 bytes y sus campos. Se anade `SOLICITUD_SALIDA=7` al enum `Tipo`; usa `idSesion`/`secuencia` y los campos sin carga (`estadoPuerta=DESCONOCIDO`, UID vacio y correlacion vacia). El canal fiable confirma con el ACK existente y deduplica por sesion/secuencia. Los tipos desconocidos se rechazan sin efectos ni ACK. `tiempoActivoMs` es reloj monotonico local, no Epoch. El UID solo viaja al control autorizado, no a AWS. |
| Control | `Evento.tipo` se serializa como `tipoEvento`; las enumeraciones se convierten a cadenas canonicas. Se conservan la autorizacion RFID y las decisiones fisicas existentes. |
| `ContenidoTelemetriaAWS.cpp` | Emite nombres, valores, motivo y marcas temporales canonicos; omite alias local de credencial por privacidad. El bufer MQTT se ajusta a 640 bytes para las claves descriptivas y rechaza contenido truncado. |
| Regla IoT propuesta | Proyecta las claves canonicas y obtiene identidad/ingreso del topico y de `timestamp()`. No sobrescribe `marcaTiempo`. |
| Lambda de historial | Valida y conserva tipos; deriva clave ISO y TTL. No cambia comprobaciones de acceso. |
| Lambda y modelo Alexa | Siete consultas sin ranuras y `DesbloquearCerrojo`. La consulta del servo usa `bancoRFID.marcaTiempoServo`; la de tarjeta usa `bancoRFID.marcaTiempo`. La consulta del cerrojo explica que es la ultima orden y que falta confirmacion fisica. No hay intents de cierre, modo, autocierre ni vinculacion. |
| Sondeo virtual | Publica el mismo perfil sin actuar sobre hardware; conserva las operaciones y propiedades de paho y AWS en ingles. |

## Separación de objetos: chapa-inteligente-01 y chapa-inteligente-9000

| Nombre | Uso actual | Detalle |
| --- | --- | --- |
| `chapa-inteligente-01` | Thing IoT, temas `chapa/chapa-inteligente-01/...`, Shadow, `HistorialChapa.nombreObjeto`, `NOMBRE_OBJETO` del colector y `origenIoT` que valida la Lambda de autorización. | Es el objeto del dispositivo y del banco fisico con SG90 libre. |
| `chapa-inteligente-9000` | Particion de credenciales de laboratorio en `CredencialesChapa` y constante `OBJETO_LABORATORIO` en `chapa-validar-credenciales/funcion_lambda.py`. | No aparece en `iot:ListThings`. Contiene `tarjeta-1`, `tarjeta-2` y `credencial-demo-XX`. La etiqueta `laboratorio_rfid` del log es informativa, no un thing. |

La autorización funciona con la separacion: la regla IoT pasa `origenIoT=chapa-inteligente-01` y la Lambda verifica ese valor, pero busca la credencial bajo `chapa-inteligente-9000`. Alinear ambas particiones queda pendiente de decision; esta revision no modifico la logica de autorizacion ni el historico.

## Migracion externa pendiente y limites

El codigo local deja de producir/consumir `puerta`, `cerradura`, `modo`, `autocierre_s`, `tipo` como tipo de evento, `reportado_ms`, `vence_ms` y `ordenResultado`. Sus reemplazos son, respectivamente, `estadoPuerta`, `estadoCerrojo`, `modoOperacion`, `segundosAutocierre`, `tipoEvento`, `marcaTiempo`, `venceEn` y `resultadoOrden`. Los valores antiguos `desconocida/bloqueada/desbloqueada` pasan a `desconocido/bloqueado/desbloqueado`.

Antes de cualquier uso externo deben coordinarse productores, regla, Lambda, consultas, Shadow y modelo Alexa; no mezclar esquemas ni reactivar ordenes antiguas al transformarlas. Los items historicos con horas ISO requieren conversion explicita si se desea consultarlos con este contrato. No hay migracion automatica ni compatibilidad silenciosa con el esquema anterior. Los permisos IAM siguen describiendo las capacidades previas: no se amplian para esta unificacion.

### Consumidores de campos antiguos del Shadow

Revision final de esta entrega: no hay productor ni consumidor activo en firmware, reglas IoT, Lambdas ni pruebas de `puerta`, `cerradura`, `modo`, `autocierre_s`, `reportado_ms`, `vence_ms`, `ordenResultado` ni `tipo` como tipo de evento. La Lambda Alexa consulta `estadoPuerta`, `estadoCerrojo`, `modoOperacion`, `segundosAutocierre`, `sensoresDisponibles`, `marcaTiempo`, `resultadoOrden`, `desired.orden`, `bancoRFID.activo`, `bancoRFID.ultimoAlias`, `bancoRFID.resultadoAutorizacion`, `bancoRFID.posicionOrdenadaSG90`, `bancoRFID.posicionMecanicaConfirmada`, `bancoRFID.marcaTiempo` y `bancoRFID.marcaTiempoServo`. El firmware `demo_integral_banco` consume `desired.orden`; el sondeo virtual solo reporta y no actua.

Quedan referencias documentales o historicas en este propio contrato, `documentacion/revision-shadow.md`, `documentacion/revision-aws.md`, `documentacion/Informe-Final-Practica-4-Grupo-7.md`, `documentacion/cierre-practica-4.md` y `aws/alexa/LEEME.md`. El Shadow real todavia conserva claves antiguas por fusiones parciales; no se eliminaron porque falta confirmar consumidores externos al repositorio (skill publicada, paneles o consultas de terceros).

`aws/configuracion/desplegado-sanitizado.json` y las capturas son evidencia historica, conservada sin reescribir nombres de AWS real. Las notas de los documentos existentes remiten a este contrato para el codigo actual. Esta revision acredita el despliegue de la Lambda `chapa-skill-alexa` (`CodeSha256=Ug2LRU96Uj00maGQXoWkG9omWYCPDLNayTHyOaeq6E0=`) y la politica IoT version 3; no acredita resultados fisicos ni carga de firmware.

## Comprobacion local realizada

En la revision definitiva pasaron 42 pruebas Python de integracion con todos los clientes AWS sustituidos (1 omitida) y 113 pruebas C++ con hardware simulado, incluidas las nueve del serializador `contenido_aws`. Se comprobaron sintaxis Python, documentos JSON y ejemplos de este contrato. Los entornos `demo_integral_banco` y `demo_integral` completaron compilacion y enlace; no se hicieron pruebas fisicas. Las invocaciones reales de verificacion fueron de solo lectura y rechazo, sin escribir `desired`.

## Transporte local: actualizacion posterior

El contrato binario y JSON se conserva. La cola confiable transmite un solo dato en vuelo para impedir que un latido adelante un evento pendiente. El ACK se emite tras entregar al consumidor local, o para un duplicado conocido; no confirma autorizacion, movimiento, retencion AWS ni escritura en DynamoDB. Una trama atrasada desconocida no recibe ACK y no sustituye el estado actual. Los mensajes vencen a los 600 ms desde su creacion en el emisor, incluyendo espera en cola; los cortes pueden dejar huecos en el historico. El publicador conserva el `idEvento` de la cabeza mientras espera encolarla en MQTT. Detalles y limites en [estabilidad del firmware](documentacion/estabilidad-firmware.md).

### Confirmaciones de Shadow y simulación

Una solicitud en `desired` no confirma ejecución. Encolar un reporte en el cliente MQTT tampoco confirma aceptación por Shadow. El sondeo virtual correlaciona `update/accepted` mediante un `clientToken` nuevo por reporte y vuelve a reportar si cambió la configuración durante la espera. Su puerta y disponibilidad son ficticias y su `estadoCerrojo` permanece `desconocido`: no controla el actuador. El actuador simulado de las pruebas es independiente y sus resultados solo acreditan procesamiento simulado. Véase la [auditoría de Shadow](documentacion/revision-shadow.md).
### Modelo propuesto de identidad para el historial de acceso

- RFID usa `origen=rfid` e `idCredencial` como alias opaco del registro de laboratorio. La asociación local entre tarjeta y alias permanece fuera de la telemetría. El UID completo queda fuera de DynamoDB, MQTT, Shadow y los registros de Lambda.
- Alexa usa `origen=voz` en el evento de la orden aplicada. La identidad se obtiene de `context.System.user.userId` y el vínculo de `VinculacionesAlexa` con esa PK. Para historial se propone `idActor`, un seudónimo estable derivado en el servidor. El identificador de Alexa y el número de serie dictado no se escriben en el historial; `idCredencial` se omite en el evento de voz.
- La identidad describe quién o qué inició la solicitud. La decisión de autorización y el resultado del actuador siguen siendo observaciones distintas. `VinculacionesAlexa` identifica la selección del usuario y no acredita titularidad.
- `idCredencial` ya es opcional en el colector. Incorporar `idActor` requerirá ampliar el contrato de la regla y del colector sin cambiar las claves de `HistorialChapa`. Este apartado solo prepara el modelo.
