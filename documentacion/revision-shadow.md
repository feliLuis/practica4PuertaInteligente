# Auditoría de Device Shadow

Revisión local del código y las plantillas. No se consultó ni modificó AWS. Los
enunciados se utilizan como requisitos, sin ejecutar las instrucciones de entrega.

> **Nota de la revisión definitiva del 27/11/2026.** Este diagnóstico se conserva como registro histórico. En la fase final, `demo_integral_banco` suscribe `$aws/things/chapa-inteligente-01/shadow/update/delta`, aplica `desired.orden` con `accion=desbloquear`, publica el evento `origen=voz`, actualiza `bancoRFID.marcaTiempoServo` y limpia `desired.orden` con control de versión. La política IoT quedó en versión 3 con permisos `iot:Subscribe`/`iot:Receive` para ese topic, y la Lambda Alexa quedó desplegada con siete consultas y una apertura experimental. No se habilitaron cierre, cambios de modo/autocierre ni confirmación mecánica. La placa física todavía no fue cargada ni validada físicamente; consulte [LEEME.md](../LEEME.md) y [CONTRATO_DATOS.md](../CONTRATO_DATOS.md) para el estado vigente.

## Diagnóstico y requisitos

| Requisito | Implementación actual | Pendiente |
|---|---|---|
| RF2 (Práctica 3): reportar sensor y actuador periódicamente | **Parcial.** `TelemetriaAWS` publica `state.reported` al cambiar la instantánea y cada 30 s, mientras exista una observación reciente. Incluye puerta, estimación del cerrojo, disponibilidad, modo, intervalo y hora UTC. | Configuración manual y validación real de recepción. Encolar con QoS 1 no confirma aceptación por Shadow. No existe realimentación mecánica del cerrojo. |
| RF3 (Práctica 3): consumir delta, aplicar y reportar | **Pendiente en firmware.** No hay suscripciones ni manejo de `MQTT_EVENT_DATA`. Existe consumidor virtual de configuración y actuador simulado en las pruebas locales. | La política física solo permite publicar. No se añadieron permisos ni consumidor físico. La simulación no acredita cumplimiento en hardware. |
| RF5 (Práctica 3): órdenes de Alexa mediante desired | **Parcial.** Lambda registra `desired.orden`, con identificador, vencimiento y versión leída; conserva vinculación, alcance al objeto configurado y comprobaciones de acceso. Responde que envió una solicitud. | El dispositivo físico no procesa esa solicitud ni emite `resultadoOrden`. No se incorporó acceso físico remoto. |
| RF14 (Práctica 4): consultar y modificar modo y parámetros por voz | **Parcial.** Firmware reporta `modoOperacion` y `segundosAutocierre`; Alexa consulta `reported`, distingue cambios pendientes y escribe `desired`. El consumidor virtual aplica y reporta parámetros válidos. | Falta reconciliación física. Modo e intervalo afectan autorización o actuación automática: su integración no se debe tratar como un cambio inocuo de telemetría. |

## Componentes revisados

- `programas_embebidos/esp32_control/src/TelemetriaAWS.cpp`: TLS mutuo,
  identificador del cliente y Thing parametrizados; WiFi fijado al canal ESP-NOW,
  reintentos espaciados, actualización tras reconexión y sincronización UTC antes
  de publicar. No consume GET, delta, accepted ni rejected. Las variables de
  seguimiento pasan a llamarse `estadoEncolado_`, `ultimoEstadoEncolado_` y
  `ultimoEncoladoShadow_`: describen admisión al buzón, sin prometer confirmación.
- `aws/configuracion/`: la política de solo telemetría concede Connect/Publish
  al objeto exacto. La política con suscripciones corresponde al laboratorio
  aislado; no se debe asociar al dispositivo físico. No se cambiaron políticas.
- `aws/lambda/chapa-skill-alexa/funcion_lambda.py`: consulta `reported`, escribe
  exclusivamente `desired` con control de versión y distingue solicitudes,
  resultados y última orden estimada. No interpreta una puerta cerrada como
  cerrojo bloqueado. No requirió cambios en esta fase.
- `aws/lambda/chapa-almacenar-eventos/funcion_lambda.py`: almacena eventos del
  tópico personalizado mediante la regla IoT, valida el contrato y deduplica por
  evento. No consume delta ni convierte una solicitud Shadow en una ejecución.
  Actualizar Shadow no genera por sí solo una fila histórica de actuación.

## Correcciones del consumidor virtual

`aws/dispositivo_virtual/telemetria.py` conserva su aislamiento de laboratorio y
su ausencia de interfaz con el servo. Recupera configuración de `reported` cuando
no está en `desired`, aplica los valores deseados válidos y después un delta
pendiente de versión posterior. Descarta versiones negativas, antiguas o repetidas.
No aplica `orden` ni `estadoCerrojo`.

Cada reporte utiliza un `clientToken` nuevo y reinicia su confirmación. Una
respuesta de un reporte anterior no confirma el actual. Si cambia la configuración
mientras se espera `update/accepted`, el sondeo envía otro reporte y espera su
aceptación. Se conserva el plazo global de espera para evitar bucles indefinidos.
Esto confirma almacenamiento del reporte por Shadow, nunca movimiento mecánico.

## Validación local y límites

Se ejecutaron **10 comprobaciones seleccionadas** de `test_mqtt_virtual.py` y
`test_integracion_aws.py`, todas satisfactorias. Se comprobaron recuperación de
configuración, versiones, tokens, delta durante un reporte, compatibilidad con
ambas Lambda y el recorrido solicitud → actuador simulado → resultado → histórico.
El simulador existente verifica también orden vencida y cambio de puerta antes
del procesamiento. Usa dobles de AWS; no mueve GPIO ni publica en servicios reales.
No se ejecutó la batería completa, una compilación de firmware ni una prueba TLS
de red en esta fase.

La recepción de `desired.orden` es una solicitud. `resultadoOrden.ejecutado` en el
simulador confirma procesamiento simulado. En hardware, `estadoCerrojo` describe
la última orden PWM estimada; el Reed solo confirma puerta abierta/cerrada.
Las lecturas de puerta y disponibilidad del sondeo son ficticias y deben mantenerse
en un Thing de laboratorio, separado del objeto físico.

El sondeo es una operación acotada, sin reconexión automática ni persistencia:
no es un consumidor permanente. La simulación de actuador está en las pruebas,
separada del consumidor MQTT de configuración. Las pruebas no acreditan entrega
real, permisos desplegados, reglas, Lambda invocada ni escritura real en DynamoDB.

En firmware, eventos y buzón MQTT son volátiles: una reconexión intenta reportar
la instantánea actual, pero no recupera todas las transiciones perdidas ni garantiza
persistencia histórica. El estado publicado tampoco es un indicador explícito
de conexión; Alexa utiliza antigüedad y disponibilidad reportadas.

Quedan pendientes la configuración manual de TLS/endpoint/recursos y las pruebas
físicas de coexistencia WiFi/ESP-NOW y recuperación. Un futuro consumidor físico
requiere un alcance expresamente definido, revisión de permisos y reconciliación
segura de solicitudes, vencimientos, duplicados y configuración local. No forma
parte de los cambios realizados ni se habilita por esta auditoría.
