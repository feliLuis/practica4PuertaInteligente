# Skill chapa inteligente: modelo y Lambda

Revisión final del 27 de noviembre de 2026. Se conserva el nombre de invocación **chapa inteligente**, el idioma **es-MX**, la vinculación persistente por usuario y el endpoint de la Lambda **chapa-skill-alexa** en **us-east-2**. La habilidad ofrece siete consultas y una apertura **experimental** del SG90 del banco; no cierra, no cambia modos ni autocierre, no vincula objetos por voz y no afirma movimiento físico.

Archivos principales:

- Modelo definitivo para Alexa Developer Console: `modelo_interaccion/es-MX.json`.
- Implementación única: `../lambda/chapa-skill-alexa/funcion_lambda.py`.
- Recursos y permisos: [configuración AWS manual](../configuracion/LEEME.md) y `../configuracion/parametros.ejemplo.json`.
- Política IoT con suscripción al delta: `../configuracion/politica-iot.propuesta.json`.
- Datos: [CONTRATO_DATOS.md](../../CONTRATO_DATOS.md).

## Intents y ranuras

| Intent personalizado | Ranura | Comportamiento |
| --- | --- | --- |
| `ConsultarPuerta` | Ninguna | Informa el estado del Reed desde `reported.estadoPuerta`; exige reporte vigente y `sensoresDisponibles=true`. No deduce el estado del cerrojo. |
| `ConsultarCerrojo` | Ninguna | Describe la última orden estimada de `reported.estadoCerrojo` y, por separado, `desired.orden`, su vencimiento y un resultado correlacionado reciente. |
| `ConsultarModo` | Ninguna | Informa `reported.modoOperacion`; avisa si `desired.modoOperacion` difiere y sigue sin reflejarse. |
| `ConsultarAutocierre` | Ninguna | Informa `reported.segundosAutocierre`; distingue `desired.segundosAutocierre` pendiente. |
| `ConsultarServo` | Ninguna | Informa `reported.bancoRFID.posicionOrdenadaSG90` (0 o 90) con `bancoRFID.marcaTiempoServo`, con respaldo en `bancoRFID.marcaTiempo`. No afirma posición mecánica. |
| `ConsultarTarjeta` | Ninguna | Informa `reported.bancoRFID.ultimoAlias` y `resultadoAutorizacion` con `bancoRFID.marcaTiempo`. Nunca menciona UID. |
| `ConsultarSensores` | Ninguna | Informa `reported.sensoresDisponibles` y su relación con la lectura Reed reciente. No evalúa WiFi, MQTT, RC522 ni servo. |
| `DesbloquearCerrojo` | Ninguna | Ordena la apertura experimental del SG90 al usuario autorizado. No cierra ni confirma movimiento físico. |

El modelo no incluye `VincularObjeto`, `DesvincularObjeto`, `BloquearCerrojo`, `CambiarModo` ni `CambiarAutocierre`. Si una invocación compilada anteriormente alcanza la Lambda, responde «No entendí esa opción. Puedes pedir ayuda.» No se crearon alias paralelos ni una segunda implementación. Las propiedades reservadas `desired`, `reported`, `state`, `request`, `intent`, `slots` y `userId` conservan su nombre en inglés.

Se mantienen sin traducir `AMAZON.HelpIntent`, `AMAZON.FallbackIntent`, `AMAZON.StopIntent`, `AMAZON.CancelIntent` y `AMAZON.NavigateHomeIntent`. `LaunchRequest` y la ayuda son informativos y no leen ni escriben el Shadow; las siete consultas y la orden requieren `IntentRequest`.

## Consulta y orden del Shadow

Todas las respuestas usan campos actuales del `state.reported` del Thing `chapa-inteligente-01`:

- Reed: `estadoPuerta`, `sensoresDisponibles` y `marcaTiempo`.
- Cerrojo: `estadoCerrojo`, `resultadoOrden`, `desired.orden`, `venceEn` y `marcaTiempo`.
- Modo: `modoOperacion` y `desired.modoOperacion`.
- Autocierre: `segundosAutocierre` y `desired.segundosAutocierre`.
- Servo: `bancoRFID.posicionOrdenadaSG90`, `bancoRFID.marcaTiempoServo` y `bancoRFID.posicionMecanicaConfirmada`.
- Tarjeta: `bancoRFID.ultimoAlias`, `bancoRFID.resultadoAutorizacion` y `bancoRFID.marcaTiempo`.
- Banco: `bancoRFID.activo` para autorizar la apertura experimental.

No se consultan `puerta`, `cerradura`, `modo`, `autocierre_s`, `reportado_ms`, `vence_ms` ni `ordenResultado`. La frescura general es de 60 s con tolerancia futura de 5 s. Las consultas de servo y tarjeta usan marcas propias del bloque `bancoRFID` porque representan eventos reportados, no mediciones instantáneas. Ninguna respuesta afirma movimiento físico: `posicionMecanicaConfirmada` se publica como `false` y `resultadoAutorizacion` solo describe la decisión lógica del lector.

`DesbloquearCerrojo` exige reporte vigente, `bancoRFID.activo=true` y modo no bloqueado ni pendiente de bloqueo. Si el SG90 ya tiene ordenada 90 grados con marca vigente, no repite la apertura. También evita repetir un `requestId` ya presente en `desired.orden.id` o `reported.resultadoOrden.id`. Escribe:

```json
{
  "state": {
    "desired": {
      "estadoCerrojo": null,
      "orden": {
        "id": "identificador-de-la-solicitud",
        "accion": "desbloquear",
        "venceEn": 1795550030000
      }
    }
  },
  "version": 1162
}
```

El firmware del entorno `demo_integral_banco` recibe `$aws/things/chapa-inteligente-01/shadow/update/delta`, aplica la orden reutilizando `ControladorCerradura` y `ServoCerradura`, publica un evento `origen=voz` sin `idCredencial`, actualiza `bancoRFID.marcaTiempoServo` y limpia `desired.orden` y `desired.estadoCerrojo` con la versión leída. El `reported.estadoCerrojo` sigue siendo una estimación; `resultadoOrden` no es publicado por el firmware real y solo aparece en el doble de pruebas.

## Vinculación, autorización y permisos

La identidad entrante es `context.System.user.userId`. El vínculo persistido en `VinculacionesAlexa` usa PK `idUsuario`, con `nombreObjeto=chapa-inteligente-01` y `fechaVinculacion` ISO UTC. La Lambda exige además que `idUsuario` sea exactamente `ALEXA_USUARIO_AUTORIZADO`. Un usuario no autorizado o sin vínculo recibe una respuesta de restricción antes de leer el Shadow. `LaunchRequest` y ayuda son públicos pero no exponen datos del dispositivo.

No hay OAuth ni account linking. `requestId` correlaciona la orden y `version` controla escrituras optimistas. La política IoT `PoliticaChapaInteligente` quedó en su versión 3 para permitir `iot:Subscribe` e `iot:Receive` sobre `$aws/things/chapa-inteligente-01/shadow/update/delta`, además de los topics RFID y de publicación ya existentes. IAM, regla IoT, tablas y el resto de recursos no se ampliaron.

## Modelo definitivo y comprobación manual

Cargar `modelo_interaccion/es-MX.json` en Alexa Developer Console, compilar el modelo es-MX y verificar que el endpoint siga apuntando a la Lambda **chapa-skill-alexa**. Después habilitar las pruebas de desarrollo y comprobar:

| Frase | Comprobación esperada |
| --- | --- |
| «abre chapa inteligente» | Bienvenida con la apertura experimental y las consultas; sin anunciar apertura física. |
| «abre la chapa» / «abre el banco experimental» | Orden enviada al SG90; sin confirmación de movimiento físico. |
| «cómo está la puerta» / «qué dice el Reed» | Última lectura válida del Reed o falta de datos recientes. |
| «cuál fue la última posición del servo» | Ángulo ordenado 0 o 90 desde `marcaTiempoServo`; sin confirmación mecánica. |
| «en qué modo está la chapa» | Modo reportado, con aviso si hay uno pendiente. |
| «cuál es el tiempo de autocierre» | Segundos reportados, con aviso si hay un intervalo pendiente. |
| «cuál fue la última tarjeta utilizada» | Alias reportado y resultado de autorización; sin UID. |
| «hay lectura del Reed» / «disponibilidad de sensores» | Estado de `sensoresDisponibles` sin inferir otros dispositivos. |
| «ayuda» | Lista de opciones y aviso de que no se pueden cerrar, cambiar modos ni confirmar movimiento. |
| «cierra la chapa» / «cambia el modo a manual» | Respuesta de opción no entendida; sin escritura en Shadow. |

La comprobación en el simulador confirma el contrato de voz y la ruta Shadow→actuador virtual, no el movimiento físico del SG90 ni la precisión del Reed.

## Validación local y despliegue

Pasaron 42 pruebas Python de integración con clientes AWS sustituidos (1 omitida) y 113 pruebas C++ con hardware simulado. Los entornos `demo_integral_banco` y `demo_integral` completaron compilación y enlace; el usuario debe cargar manualmente `demo_integral_banco` en el ESP32 control. Las consultas, la deduplicación, la expiración, el modo bloqueado y la separación entre `marcaTiempo` y `marcaTiempoServo` quedan cubiertas localmente.

La Lambda se desplegó conservando handler `funcion_lambda.atender_solicitud`, runtime `python3.13`, rol, tiempo de espera, memoria y variables de entorno. `CodeSha256=Ug2LRU96Uj00maGQXoWkG9omWYCPDLNayTHyOaeq6E0=`, `State=Active`, `LastUpdateStatus=Successful`. Las invocaciones de verificación confirmaron bienvenida, consulta del servo, rechazo de `BloquearCerrojo` y rechazo de usuario no autorizado; el Shadow real siguió en `version=1162` con `desired` vacío. No se invocó la apertura en vivo porque el firmware actualizado todavía no está cargado y el Shadow reportado no contiene `bancoRFID.activo` ni `marcaTiempoServo`.

Al cierre de esta revisión el reporte general del dispositivo era más antiguo que la ventana de 60 s, por lo que las consultas de Reed, cerrojo, modo, autocierre y sensores responden que todavía no tienen un dato reciente. Servo y tarjeta responden desde el último bloque `bancoRFID`. Esa diferencia es una limitación de frescura del reporte publicado, no un fallo del modelo ni del despliegue.
