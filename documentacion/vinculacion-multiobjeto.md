# Vinculación multiobjeto: auditoría y diseño propuesto

Estado: **diseño pendiente de implementación**. No modifica Lambda, tablas,
modelo desplegable ni permisos actuales. No habilita control físico remoto.

## Hallazgos verificables

| Archivo | Dependencia o problema |
|---|---|
| `aws/lambda/chapa-skill-alexa/funcion_lambda.py` | `objeto_vinculado` y `verificar_objeto` comparan con `NOMBRE_OBJETO`. `vincular_usuario` acepta únicamente `NUMERO_SERIE_OBJETO`, comprueba existencia y escribe la asociación sin comprobar titularidad o autorización. |
| `aws/configuracion/parametros.ejemplo.json` y `generar_plantillas.py` | Un solo `nombreObjeto` y `numeroSerieObjeto` alimentan entorno, ARN y permisos. El mismo parámetro se comparte con componentes que legítimamente siguen siendo por dispositivo. |
| `aws/configuracion/roles-lambda.propuestos.json` | Alexa tiene DescribeThing/GetThingShadow/UpdateThingShadow sobre un Thing exacto. DynamoDB permite leer/escribir/borrar cualquier fila de VinculacionesAlexa desde el rol compartido; IAM no identifica al usuario de Alexa. |
| `aws/configuracion/tablas-dynamodb.propuestas.json` | VinculacionesAlexa tiene clave `idUsuario`; almacena una selección activa por usuario, no autorizaciones ni prueba de propiedad. Puede almacenar usuarios con Things distintos sin cambiar su clave. |
| `aws/alexa/modelo_interaccion/es-MX.json` | VincularObjeto acepta un `numeroSerie` público. No existe paso de autorización independiente. DesvincularObjeto elimina la selección del usuario. |
| `pruebas/test_integracion_aws.py` | `test_vincular_solo_objeto_configurado_y_aislar` espera que usuario-2 consiga acceso al Thing configurado conociendo su serie. Documenta el comportamiento actual, no demuestra aislamiento por propietario. |

La restricción al Thing fijo limita el alcance del servicio, pero **no separa a
los usuarios respecto de ese Thing**. `DescribeThing` prueba existencia, no propiedad.
No se debe usar este mecanismo actual como prueba de autorización entre propietarios.
El enunciado de RF7 exige asociación persistente; RF9 exige existencia y cambio o
eliminación. Ambos quedan parciales: persistencia, existencia y eliminación están
implementadas, pero cambiar a otro objeto autorizado no está soportado y falta la
autorización independiente requerida para una solución multiobjeto segura.

## Modelo elegido

Varios usuarios y varios objetos en el servicio; cada usuario puede tener varias
autorizaciones y **un objeto activo** persistente. Seleccionar otro objeto autorizado
sustituye la selección anterior. No se necesita añadir slots a todas las consultas
ni modificar la distribución de responsabilidades de los ESP32.

Se separan tres conceptos:

| Tabla propuesta | Claves | Atributos propios y significado |
|---|---|---|
| ObjetosAutorizables | `numeroSerie` (S, partición) | `nombreObjeto` (S), `estadoRegistro` (activo/retirado), `versionRegistro` (N). Catálogo administrado; nunca una tabla de propietarios. Serie canónica de dígitos, única e inmutable; no reutilizar nombres ni series tras una transferencia. |
| AutorizacionesObjetos | `idUsuario` (S, partición), `nombreObjeto` (S, ordenación) | `estadoAutorizacion` (activa/revocada), `versionAutorizacion` (N), `fechaAutorizacion` (ISO UTC), `venceEn` (N, UTC ms), `idAprobacion` (S). Un permiso explícito para ese par; no creado por la skill. |
| VinculacionesAlexa (existente) | `idUsuario` (S, partición) | `nombreObjeto`, `fechaVinculacion`, más `versionVinculacion` (N), `versionAutorizacion` (N), `idSolicitudVinculacion` (S). Selección, nunca fuente suficiente de autorización. |

La autorización habilita únicamente las operaciones que ya soporta la skill y
sus comprobaciones actuales; no concede propiedad ni permisos de administración.
La selección debe coincidir con la versión de autorización vigente: revocar y
conceder de nuevo no reactiva silenciosamente una selección anterior.
No se migran filas antiguas como autorizaciones: deben revisarse y aprobarse.

### Cómo se obtiene una autorización

Para esta práctica se propone **aprovisionamiento administrativo autenticado**,
separado de Alexa. El responsable verifica por un canal de confianza quién está
autorizado a usar cada objeto y registra la aprobación. Ni la serie, ni el nombre,
ni el certificado del ESP32 publicado como supuesto código prueban esa relación.

Para asociar el `idUsuario` correcto, la skill puede generar una solicitud de
vinculación pendiente con identificador aleatorio de al menos 128 bits, caducidad
corta y destino concreto. No concede acceso. El solicitante presenta esa solicitud
por el canal administrativo autenticado; el responsable verifica identidad y derecho
sobre el destino antes de aprobar el par exacto `idUsuario`/`nombreObjeto`.
La aprobación consume la solicitud una sola vez, de forma condicional y atómica
con la creación de la autorización. Un identificador filtrado no permite aprobar.

La futura tabla SolicitudesVinculacion usaría `idSolicitudVinculacion` como clave y
guardaría `idUsuario`, `nombreObjeto`, `venceEn`, `estadoSolicitud`
(pendiente/aprobada/rechazada) e `idAprobacion`. La skill solo puede crear solicitudes
pendientes; el rol administrativo es el único que aprueba y concede autorizaciones.
Aplicar límites por usuario y límites globales; no registrar identificadores completos
en logs ni devolver existencia o propietario de objetos ajenos. TTL solo limpia datos:
el código debe comprobar `venceEn` aunque la fila siga presente.

No se implementa un portal ni OAuth en esta fase. En un servicio comercial se
necesitaría una fuente de identidad y titularidad mantenida; el `userId` de Alexa
no identifica necesariamente a la persona que habla ni demuestra propiedad.
[Documentación de identidad y personalización de Alexa](https://developer.amazon.com/en-US/docs/alexa/custom-skills/personalization-and-account-linking.html).

## Flujo de selección y uso

1. Validar solicitud procedente de la skill permitida y obtener `idUsuario` del
   contexto de Alexa, nunca de un slot ni de una asociación enviada por el cliente.
2. Resolver la serie canónica en el catálogo y comprobar alcance configurado.
   Sin autorización vigente, responder de forma genérica y conservar la selección
   anterior. No buscar Things por prefijos ni enumerar el inventario.
3. Con autorización vigente, ejecutar DescribeThing sobre el destino exacto.
   Un error, Thing ausente o retirado impide vincular; no borrar la selección previa.
4. Usar una transacción DynamoDB: ConditionCheck del catálogo activo y su versión,
   ConditionCheck de autorización activa, versión y vencimiento, y Put condicional
   de la selección sobre la versión anterior leída (o ausencia). Mantener claves
   separadas para esas acciones. Una carrera con otra selección o revocación falla
   sin sustituir parcialmente el vínculo. Correlacionar reintentos con requestId
   mediante `idSolicitudVinculacion`; el token idempotente de la API se deriva a su
   formato permitido. Ante timeout ambiguo, releer y comparar antes de anunciar éxito.
5. En cada consulta o cambio: leer selección y volver a verificar autorización
   vigente, versión, catálogo y alcance; no confiar en una autorización almacenada
   en caché entre invocaciones. Una revocación debe impedir nuevas operaciones,
   aunque VinculacionesAlexa conserve una selección antigua. Después se ejecutan
   las comprobaciones actuales de Shadow, disponibilidad, modo, puerta y vencimiento.
6. Desvincular elimina solo la selección del usuario, con condición de versión;
   debe funcionar aunque su autorización haya vencido. No revoca otros usuarios,
   no borra el Thing, no altera Shadow ni concede permisos nuevos.

Las transacciones son atómicas entre las tablas DynamoDB de la misma cuenta y
región; no incluyen DescribeThing ni la escritura de Shadow. Existe una ventana
entre validar autorización y llamar a IoT: una operación ya iniciada puede terminar
durante una revocación. No prometer revocación instantánea de operaciones en curso.
Ante error de autorización o de lectura, detener la operación. No intentar compensar
con un movimiento físico. [Transacciones DynamoDB](https://docs.aws.amazon.com/amazondynamodb/latest/developerguide/transaction-apis.html).

## IAM y configuraciones futuras

- Separar `objetosHabilitadosAlexa` (lista finita de nombres exactos) de la
  configuración individual de cada ESP32. Parametrizar `tablaAutorizaciones`,
  `tablaCatalogo`, `tablaSolicitudesVinculacion` y plazos de solicitud/autorización.
  La lista limita alcance del servicio; no sustituye autorizaciones por usuario.
- Generar DescribeThing/GetThingShadow/UpdateThingShadow únicamente para los ARN
  exactos aprobados de esa lista. No usar `thing/*`, ListThings, iot:* ni permisos
  para crear Things, certificados o políticas. Añadir un objeto requerirá revisión
  administrativa de catálogo, configuración y ARN; no bastará una frase de Alexa.
- La skill tendrá lectura y comprobación condicional de catálogo y autorizaciones;
  no escritura de estas. Mantener escritura/borrado de selecciones solo en
  VinculacionesAlexa y creación de solicitudes pendientes solo en su tabla exacta.
  Restringir también atributos escribibles para no permitir estados aprobados.
  Resolver las acciones IAM necesarias para las operaciones transaccionales con
  el simulador IAM antes de generar una política final; no añadir acciones globales.
- El rol administrativo separado concede/revoca y consume solicitudes; no debe
  poder escribir Shadow ni invocar órdenes físicas. La skill no puede asumirlo.
  Logs limitados a su grupo, sin tokens, identidad completa ni payloads de acceso.
- Un rol Lambda compartido **no tiene automáticamente el idUsuario de Alexa como
  principal IAM**. No usar `${aws:username}` como supuesto aislamiento por usuario.
  Las comprobaciones en aplicación son obligatorias. Las condiciones LeadingKeys
  requieren un contexto IAM real que corresponda a la clave; no lo inventa el JSON
  de Alexa. [Control detallado en DynamoDB](https://docs.aws.amazon.com/amazondynamodb/latest/developerguide/specifying-conditions.html).
- Conservar las políticas de certificados por dispositivo. Este diseño no añade
  Subscribe/Receive al ESP32 ni resuelve el consumidor físico de desired/delta.
  La Lambda histórica sigue con su alcance actual; ampliarla a otros dispositivos
  exige revisar por separado validación, regla y particiones autorizadas.

## Simulación de diseño con datos ficticios

Escenarios analíticos, **no resultados de pruebas ejecutadas**. Supóngase catálogo
de laboratorio 9001 → chapa-inteligente-9001 y 9002 → chapa-inteligente-9002.
ana-ficticia tiene autorización vigente para ambos; bruno-ficticio, solo para 9002.

| Solicitud o condición | Resultado exigido |
|---|---|
| Ana selecciona 9001 y luego 9002 | Cambia su selección persistente tras comprobar cada autorización y existencia. |
| Bruno conoce la serie y nombre de 9001 | Rechazo genérico; ninguna selección nueva ni llamada a su Shadow. |
| Bruno copia una solicitud pendiente de Ana | No obtiene autorización: aprobación ligada a identidad verificada y par original. |
| Bruno selecciona 9002 | Permitido; compartir requiere autorización explícita para cada usuario. |
| Revocar a Ana sobre 9002 | Sus nuevas operaciones fallan; Bruno conserva acceso. |
| Catálogo activo pero Thing eliminado | DescribeThing falla; conserva selección previa y no anuncia éxito. |
| Autorización vencida todavía presente por TTL | Rechazo por comparación explícita de vencimiento. |
| Dos selecciones concurrentes o aprobación duplicada | Una escritura condicional gana; conflicto/reintento no concede permisos adicionales. |
| Ana se desvincula o se reautoriza con nueva versión | Desvincular solo afecta a Ana; nueva autorización requiere nueva selección. |

Ejemplo futuro de VinculacionesAlexa, ficticio y sin secretos:

```json
{
  "idUsuario": "ana-ficticia",
  "nombreObjeto": "chapa-inteligente-9002",
  "fechaVinculacion": "2026-11-27T16:00:00Z",
  "versionVinculacion": 2,
  "versionAutorizacion": 1,
  "idSolicitudVinculacion": "solicitud-ficticia-002"
}
```

## Cambios necesarios y verificación posterior

Modificar las funciones `vincular_usuario`, `objeto_vinculado`, `verificar_objeto`
y la desvinculación para usar autorización y versiones, sin eliminar comprobaciones
de acceso existentes. Sustituir el test que concede acceso solo por serie por los
escenarios negativos anteriores; conservar las demás pruebas. El catálogo, las
autorizaciones y el flujo administrativo todavía no existen.

Mantener invocación **chapa inteligente**, idioma **es-MX**, VincularObjeto con
numeroSerie como selector y los intents obligatorios de Amazon. Añadir respuesta de
aprobación pendiente y, si se implementa ese flujo, ConsultaVinculacion; ajustar
RANURAS_POR_INTENCION y el modelo juntos. Nunca incorporar códigos secretos como
valores de slots ni interpretar una confirmación de voz como prueba de propiedad.

En AWS se deberán verificar cuenta/región, existencia real de cada Thing, coincidencia
de ARN y endpoints, claves y condiciones de las tablas, permisos transaccionales,
separación de roles, caducidad, revocación y límites de solicitudes. Restringir el
origen de invocación al ID real de la skill; comprobar aislamiento en el simulador
de Alexa con identidades distintas, no solo con distintas frases de una misma cuenta.
No importar automáticamente vínculos históricos ni activar este diseño con solo
ampliar la lista de ARN. La implementación y esa validación quedan pendientes.
