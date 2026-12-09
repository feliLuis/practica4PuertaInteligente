# Configuracion AWS manual

Para el modelo, las respuestas y la configuracion pendiente del simulador, ver
la [guia de Alexa](../alexa/LEEME.md).

Estos archivos son plantillas locales, no un despliegue. El generador usa solo Python estandar, no importa boto3, no usa red y no ejecuta comandos AWS. Los marcadores de ejemplo no son valores validos para crear recursos reales. El contrato de los mensajes es [CONTRATO_DATOS.md](../../CONTRATO_DATOS.md).

## Fuente de los valores

`parametros.ejemplo.json` centraliza nombres, region, destino MQTT y parametros sin secretos. Copiarlo a `parametros.local.json`, completar los campos pendientes y ejecutar **solo el renderizado local**:

```powershell
python aws/configuracion/generar_plantillas.py
```

El resultado queda en `aws/configuracion/generado/`, ignorado por Git. El generador valida identificadores sin comodines, cuenta, region/endpoint, puerto TLS, numero de chapa, retencion y canal. No habilita recursos ni verifica su existencia. Las copias propuestas junto a este documento se obtuvieron del ejemplo; para regenerarlas sin datos locales:

```powershell
python aws/configuracion/generar_plantillas.py --parametros aws/configuracion/parametros.ejemplo.json --salida aws/configuracion --ejemplo
```

No usar `--ejemplo` para preparar la configuracion definitiva. No introducir passwords ni PEM en el archivo de parametros; sus campos describen identidad y destino.

| Parametro | Referencia local | Completar o comprobar manualmente |
| --- | --- | --- |
| `region` | `us-east-2` | Misma region para IoT, funciones, tablas, grupos y endpoint ATS. |
| `idCuenta` | `<ID_CUENTA>` | Los 12 digitos de la cuenta propia. |
| `nombreObjeto` / `numeroSerieObjeto` | `chapa-inteligente-01` / `1` | Unico Thing habilitado y numero que Alexa acepta para vincularlo. No se construyen nombres de otros objetos desde la voz. |
| `politicaIoT` | `PoliticaChapaInteligente` | Adjuntar al certificado de esta placa `politica-iot.propuesta.json`: publicacion, respuestas RFID y suscripcion al delta del Shadow. |
| `reglaIoT` | `ReglaEventosChapa` | Topico exacto `chapa/chapa-inteligente-01/eventos`; sin `+` ni `#`. |
| `lambdaAlmacenamiento` | `chapa-almacenar-eventos` | Codigo de `aws/lambda/chapa-almacenar-eventos/funcion_lambda.py`. |
| `lambdaAlexa` | `chapa-skill-alexa` | Codigo de `aws/lambda/chapa-skill-alexa/funcion_lambda.py`. |
| `tablaHistorial` | `HistorialChapa` | PK `nombreObjeto` cadena, SK `claveEvento` cadena, TTL `caducidad` numero Epoch segundos. |
| `tablaVinculaciones` | `VinculacionesAlexa` | PK `idUsuario` cadena. Los vinculos deben apuntar al Thing configurado. |
| `rolAlmacenamiento` / `rolAlexa` | `RolAlmacenarEventosChapa` / `RolSkillAlexaChapa` | Roles separados, confianza Lambda y permisos generados para cada funcion. |
| `endpointDatosIoT` | vacio | Host ATS de IoT Core, sin `mqtts://`, puerto ni ruta. El generador comprueba que corresponde a la region. |
| `idHabilidadAlexa` | `<ID_HABILIDAD_ALEXA>` | ID real `amzn1.ask.skill...` de la habilidad propia; restringe su permiso de invocacion Lambda. |
| `retencionDias` | `30` | Retencion de eventos desde el ingreso; 1 a 3650 dias. La eliminacion TTL es eventual. |
| `canalEspNow` | `1` | Canal fijo 2.4 GHz del AP y el mismo configurado en los dos ESP32. |
| `puertoMQTT` | `8883` | MQTT con TLS y certificado de cliente. |

## Archivos y orden de configuracion manual

1. **DynamoDB.** `tablas-dynamodb.propuestas.json` separa los parametros de creacion de tablas de la activacion TTL. Los atributos no clave del contrato no se agregan a `AttributeDefinitions`: DynamoDB no requiere definirlos alli. No se necesita indice secundario para escribir o deduplicar.
2. **Registros y roles.** Crear antes los dos grupos `/aws/lambda/<funcion>` indicados en `errores-y-registros.propuestos.json`. Luego crear los roles con la confianza y permisos de `roles-lambda.propuestos.json`. Las funciones no reciben permiso para crear grupos; solo crean streams y escriben dentro de su propio grupo. No hay `dynamodb:Scan`, borrado de historial ni acceso IoT a comodines.
3. **Funciones.** Crear manualmente las dos Lambda, seleccionar un runtime Python compatible y configurar `funcion_lambda.atender_solicitud` como handler. `funciones-lambda.propuestas.json` da nombre, rol y variables de entorno; no es por si solo una solicitud completa de creacion porque no incluye runtime ni paquete de codigo. Cada carpeta contiene su unica implementacion. AWS proporciona la region de ejecucion al SDK; no establecer variables reservadas del runtime.
4. **Regla y permiso de invocacion.** `regla-iot.propuesta.json` recibe exclusivamente el topico de la chapa y proyecta el contrato, derivando `nombreObjeto` del topico y `marcaTiempoIngreso` del servidor. Conservar ambas procedencias. `permisos-invocacion.propuestos.json` restringe la invocacion de almacenamiento al ARN de esa regla y cuenta. La regla Lambda no necesita un rol IAM adicional para escribir en DynamoDB: usa el permiso de invocacion y el rol de ejecucion de la funcion.
5. **Thing y certificado.** Crear el Thing, registrar/activar su certificado propio y adjuntarle el Thing y la politica. `recursos.propuestos.json` indica los nombres. El cuerpo de `politica-iot.propuesta.json` corresponde a `PoliticaChapaInteligente` para la placa fisica: conectar con client ID identico al Thing, publicar eventos/RFID/`shadow/update` y suscribirse a respuestas RFID y a `$aws/things/chapa-inteligente-01/shadow/update/delta`. Conservar la clave privada local; nunca copiarla a esta documentacion ni al generador.
6. **Shadow clasico.** Se conserva el Shadow sin nombre. `shadow-inicial.propuesto.json` ilustra la forma del reporte desconocido, sin inventar fecha reciente. No usarlo para aparentar una lectura fisica; el firmware debe producir `reported` con su hora y vigencia. `demo_integral_banco` consume `desired.orden` de `update/delta` solo para la apertura experimental del SG90; no aplica `modoOperacion`, `segundosAutocierre` ni ordenes de cierre remotas.
7. **Alexa.** Cargar el modelo `aws/alexa/modelo_interaccion/es-MX.json`, configurar la Lambda propia y el permiso restringido por `EventSourceToken` del ID de habilidad. El modelo tiene siete consultas sin ranuras y `DesbloquearCerrojo`; no hay ranuras de modo, autocierre ni numero de serie. Se mantienen vinculacion, interbloqueos, vigencia y correlacion; IAM y codigo solo permiten el objeto configurado. Un vinculo antiguo hacia otra chapa no autoriza leerla ni actuar sobre ella.

La seccion `confianza`, los documentos de permisos por rol, las definiciones de tabla, TTL, permisos de invocacion y ajustes de errores son **operaciones separadas** para completar en consola. No pegar el contenedor de varias operaciones como si fuera una politica IAM unica.

## Variables de entorno de las Lambda

Se generan en `funciones-lambda.propuestas.json`; no hay valores antiguos de respaldo en el codigo.

| Funcion | Variables obligatorias |
| --- | --- |
| Almacenamiento | `NOMBRE_OBJETO`, `TABLA_HISTORIAL`, `RETENCION_DIAS` |
| Alexa | `NOMBRE_OBJETO`, `NUMERO_SERIE_OBJETO`, `TABLA_VINCULOS`, `ENDPOINT_DATOS_IOT` |

Una variable ausente es un error de configuracion: no se intenta localizar otra tabla o endpoint. Se retiro `iot:DescribeEndpoint`. La Lambda de almacenamiento valida el objeto exacto y su rol restringe `dynamodb:LeadingKeys` a ese mismo objeto.

## WiFi, MQTT y archivos privados del ESP32

1. Copiar `generado/configuracion_recursos_aws.h` a `programas_embebidos/esp32_control/include/configuracion_recursos_aws.local.h`. Esta copia privada adapta el firmware a los parametros locales. La cabecera de ejemplo sin secretos, `aws/configuracion/configuracion_recursos_aws.h`, sirve de respaldo deshabilitado.
2. Crear o actualizar **manualmente y sin sobrescribir certificados existentes** `programas_embebidos/esp32_control/include/configuracion_telemetria_aws.h` a partir de `.ejemplo.h`. El ejemplo importa `recursos_aws.h`: `NOMBRE_OBJETO` y `URI_MQTT` vienen del renderizado central. Si existe una cabecera privada antigua con esos valores duplicados, reemplazar solo esas definiciones por los `using` del ejemplo y conservar sus credenciales. El firmware comprueba la coherencia de nombre, URI y canal antes de habilitar telemetria.
3. Completar en esa cabecera privada `SSID_WIFI`, `CLAVE_WIFI`, `BSSID_PUNTO_ACCESO`, CA raiz, certificado de cliente y clave privada PEM. Mantener `HABILITADO=false` hasta completar la preparacion manual. El SSID/password no se toma de un `secretos.h` independiente: el publicador consume exclusivamente `ConfiguracionAWS`.
4. Configurar el AP en canal fijo y comprobar que los dos `configuracion_esp_now.h` privados usan ese canal. Conservar MAC STA del par, distribucion de responsabilidades y cifrado existente de ESP-NOW. El nodo de sensores no requiere certificados AWS ni cuenta de WiFi del AP para operar su enlace local.
5. Para la integracion definitiva, seleccionar el entorno PlatformIO `demo_integral_banco`; compila y enlaza localmente, pero la carga al ESP32 control la hace el usuario. El entorno normal `esp32dev` no publica AWS. Esta revision no carga fisicamente las placas para probar conectividad.

`dispositivo.ejemplo.json` es una ficha de conexion con rutas locales vacias; el firmware no la lee directamente. `dispositivo-virtual.ejemplo.json` corresponde al sondeo aislado anterior y exige completar un Thing exclusivo de laboratorio `chapa-inteligente-9xxx`. No usar el Thing fisico para ese sondeo. Para ese laboratorio se requiere otro conjunto de parametros y permisos exactos generado expresamente; **no se agregan ambos objetos a una politica ni se crea infraestructura de laboratorio aqui**.

`politica-iot.propuesta.json` es la politica definitiva de la placa fisica, con un solo objeto exacto y permisos de publicacion, RFID y delta del Shadow. Adjuntarla al certificado del Thing configurado. La variante `politica-iot.solo-telemetria.propuesta.json` se conserva como plantilla historica para el laboratorio aislado; no usarla en la placa definitiva.

## Validacion, duplicados y errores

- Se conservan los tipos, enumeraciones, limites temporales, prohibicion de simulacion publicada y comprobaciones del [contrato](../../CONTRATO_DATOS.md). El campo de un payload no puede ampliar el objeto permitido. Se descartan eventos invalidos antes de escribir y se registra el motivo sin imprimir payloads o credenciales. El retorno `statusCode=400` de esta funcion no es una respuesta MQTT al dispositivo.
- `claveEvento` se deriva de `idEvento`, no de la hora de ingreso. `PutItem` usa `attribute_not_exists(claveEvento)` de forma atomica dentro de la PK del objeto: un reenvio con el mismo ID devuelve duplicado y conserva la primera fila. La Lambda no recibe permiso de actualizar o borrar esa fila. La deduplicacion dura mientras exista la fila; tras TTL no es una garantia perpetua.
- Un error de almacenamiento distinto de la condicion de duplicado se registra por codigo y se propaga. No se responde exito falso. Configurar manualmente los reintentos asincronos propuestos, observar `Errors`, `Throttles` y `AsyncEventsDropped`, y filtrar el mensaje de descartes de validacion en CloudWatch. La regla tambien requiere vigilancia de invocaciones fallidas.
- No se ha provisionado un destino persistente de fallos. Agotados los reintentos o la edad maxima, pueden perderse eventos; si se requiere retencion duradera de fallos, decidir y configurar un destino especifico con permisos exactos en una fase posterior. Los eventos en RAM del ESP32 tambien pueden perderse si se reinicia o llena la cola. Un PUBACK no demuestra almacenamiento historico.
- El cambio no certifica existencia del endpoint, validez/vigencia de certificados, cuotas, roles realmente adjuntados ni funcionamiento de TLS. Esas verificaciones quedan para la configuracion manual y las pruebas posteriores autorizadas.

## Secretos y evidencia historica

`.gitignore` cubre parametros locales, salida generada, cabeceras privadas, archivos `.env`, claves y formatos comunes de certificados. Ignorar no elimina archivos ni deja de rastrear secretos ya versionados: revisar el estado de Git antes de cualquier publicacion futura. Esta fase no borra, reemplaza ni publica certificados reales.

`desplegado-sanitizado.json` y las imagenes se conservan como evidencia antigua, no como configuracion para reutilizar. No reconstruir nuevos recursos a partir de sus ARN o nombres: partir de `parametros.local.json`. Los documentos anteriores remiten a esta guia para la nueva configuracion y conservan sus advertencias de validacion historica.

## Comprobaciones de esta fase

Pasaron ocho pruebas puntuales offline: tres del generador y cinco de validacion de eventos, deduplicacion, propagacion de fallos y aislamiento del objeto en ambas Lambda. Se comprobo que las doce plantillas renderizadas coinciden con el ejemplo central y que el Python y el JSON son validos. `TelemetriaAWS.cpp` compila con el compilador ESP32 y la nueva cabecera de recursos; no se realizo enlace final ni carga. No se ejecuto la bateria completa ni se hicieron llamadas a AWS, despliegues o cambios de recursos reales.

## Alcance de la vinculación

Las plantillas conservan el único Thing autorizado por el servicio actual. El [diseño multiobjeto](../../documentacion/vinculacion-multiobjeto.md) documenta los cambios futuros de catálogo, autorizaciones, Lambda y roles. No sustituir el ARN exacto por comodines: una lista de recursos habilitados tampoco autoriza por sí misma a cada usuario. Las plantillas no implementan todavía ese diseño.
