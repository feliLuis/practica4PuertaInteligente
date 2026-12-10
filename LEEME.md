# Cerradura inteligente con dos ESP32

El ESP32 de sensores lee el RC522 y el contacto magnetico Reed. El ESP32 de control autoriza las credenciales, gestiona modos y autocierre, y emite PWM al SG90. Ambos se comunican por ESP-NOW; el control puede publicar telemetria por WiFi/MQTT con TLS en AWS IoT Core.

**Estado actual:** el firmware del entorno `demo_integral_banco` publica eventos y `reported`, y consume `desired.orden` desde `$aws/things/chapa-inteligente-01/shadow/update/delta` para repetir la orden PWM del SG90 del banco. Alexa permite siete consultas y una apertura experimental por voz; no cierra, no cambia modos ni autocierre, y no afirma movimiento fisico. La politica IoT ya autoriza la suscripcion al delta, la Lambda quedo desplegada y el usuario debe cargar manualmente el firmware en el ESP32 control. Las capturas y el inventario antiguo no acreditan por si solos el despliegue del codigo actual.

## Estructura actual

```text
programas_embebidos/
  esp32_control/       Controlador, servo, enlace y publicador AWS
    include/           Configuracion y cabeceras; ejemplos sin secretos
    src/               Codigo C++; main.cpp conserva setup y loop
    platformio.ini
  esp32_sensores/      Reed, RC522 y eventos ESP-NOW
    include/
    src/
    platformio.ini
compartido/Protocolo/src/
                       Protocolo, canal confiable, ESP-NOW, consola y registros
aws/
  configuracion/       Parametros, generador offline y plantillas AWS
  lambda/
    chapa-almacenar-eventos/funcion_lambda.py
    chapa-skill-alexa/funcion_lambda.py
  alexa/modelo_interaccion/es-MX.json
  dispositivo_virtual/ Sondeo MQTT/TLS de laboratorio, sin actuador
pruebas/               Pruebas existentes y dobles de hardware/servicios
                       No forman parte del firmware de produccion
documentacion/        Informes y evidencia de diseno ya existentes
evidencias/          Imagenes y video historicos
CONTRATO_DATOS.md      Campos, tipos, ejemplos y limites de cada mensaje
LEEME.md              Este README en espanol
```

Las carpetas principales son `programas_embebidos`, `compartido` y `pruebas`; las rutas antiguas `firmware`, `shared` y `tests` ya no son rutas de trabajo. Los nombres obligatorios de PlatformIO, AWS y Alexa permanecen sin traducir. `MonitorSerie.h` y `RegistroSerie.h` se comparten desde `compartido/Protocolo/src`, sin implementaciones alternativas con los nombres anteriores.

## Componentes y responsabilidades

- Sensores: `SensorPuerta` aplica 100 ms de estabilidad; `LectorRFID` valida y copia el UID; `GestorEnlaceSensores` envia cambios y latidos cada segundo.
- Salida local: HC-SR04 en el ESP32 de sensores; TRIG en GPIO25 y ECHO en GPIO32 mediante divisor resistivo hacia 3.3 V. VCC va a 5 V y GND debe ser comun con el ESP32. No conectes ECHO directamente al GPIO.
- Control: `ListaCredenciales` permite exclusivamente el desbloqueo configurado; `ControladorCerradura` conserva los modos manual, automatico y bloqueado; `GestorEnlaceControl` exige confirmacion Reed correlacionada para el autocierre; `ServoCerradura` emite las ordenes PWM existentes.
- Transporte: `EnlaceEspNow` admite solo la MAC configurada, usa una cola acotada y entrega al bucle; `CanalConfiable` gestiona sesiones, ACK y reintentos. La disponibilidad indica trafico aceptado reciente, no una asociacion de radio.
- AWS: `TelemetriaAWS` separa la tarea de red de la logica local, publica eventos/reported y consume el delta del Shadow; `ContenidoTelemetriaAWS` serializa el contrato, incluida `bancoRFID.marcaTiempoServo`. La Lambda de historial valida y hace una escritura condicional; la de Alexa resuelve la vinculacion persistente del usuario antes de operar sobre el unico Thing configurado.

El HC-SR04 detecta una mano a menos de 10 cm durante 300 ms y envia una solicitud de salida por el canal fiable ESP-NOW; no depende de AWS ni de una tarjeta. Se mide cada 60 ms con un timeout ECHO maximo de 6000 us y rango operativo de 2 a 100 cm. Para rearmar espera 3 s y una retirada observada: una lectura valida de al menos 15 cm o tres lecturas consecutivas sin eco. El control solo acepta la solicitud en modo automatico, si no conoce la puerta abierta y el cerrojo no figura ya desbloqueado; no requiere una lectura Reed vigente.

El Reed no verifica la posicion del pestillo. `estadoCerrojo` describe la ultima orden estimada, no confirmacion mecanica. Un ACK de ESP-NOW, un PUBACK MQTT, la aceptacion de Shadow y la persistencia en DynamoDB son confirmaciones diferentes.

## Configuracion y compilacion

Requisitos: Python compatible con el codigo (se utilizo Python 3.11 en las revisiones locales), PlatformIO y las dependencias fijadas en cada `platformio.ini`. Para el sondeo opcional, instalar `aws/dispositivo_virtual/requisitos.txt`; la prueba TLS existente tambien necesita OpenSSL. Las Lambda usan boto3/botocore del entorno AWS o de su entorno de desarrollo.

Ambos proyectos usan `espressif32@7.1.3`, framework Arduino fijado y monitor serie a **115200**. Los entornos son:

| Nodo | Entorno | Uso |
| --- | --- | --- |
| Control | `esp32dev` | Operacion local normal, sin publicacion AWS |
| Control | `telemetria_aws` | Operacion local y publicador AWS habilitado en compilacion |
| Control | `simulacion` | Consola simulada, sin PWM ni acceso fisico alternativo |
| Control | `calibracion` | Ordenes de calibracion existentes; no usar durante operacion normal |
| Control | `diagnostico_aws` | Comprobacion MQTT/TLS del publicador |
| Control | `diagnostico_integracion` | Comprobacion local de la integracion Shadow/controlador |
| Control | `demo_integral` | Integracion completa con AWS y controlador, sin servo fisico |
| Control | `demo_integral_banco` | **Entorno a cargar**: SG90 de banco, voz, indicadores y respaldo RFID offline de 3 min |
| Sensores | `esp32dev` | Lecturas normales, UID oculto por USB |
| Sensores | `diagnostico` | UID completo solo en USB para diagnostico |

En `demo_integral_banco`, cada alias RFID autorizado por AWS se conserva solo en RAM durante 3 minutos desde la ultima respuesta `credencial_activa`. Si no se puede iniciar la consulta, llega `error_comunicacion` o vence el plazo de respuesta, se permite usar esa autorizacion vigente sin renovar su tiempo; una denegacion explicita por credencial inexistente, revocada o vencida la invalida. Las tarjetas desconocidas o sin autorizacion vigente se rechazan con tres pitidos cortos. La alarma de puerta abierta ahora repite el pitido cada segundo.

Comandos de compilacion, sin carga a dispositivos:

```powershell
pio run -d programas_embebidos/esp32_control -e esp32dev
pio run -d programas_embebidos/esp32_control -e demo_integral_banco
pio run -d programas_embebidos/esp32_sensores -e esp32dev
```

En operacion normal la consola del control ofrece `ayuda`, `estado` y `enlace estado`; la de sensores, `enlace estado`. Las ordenes de simulacion y calibracion siguen restringidas a sus compilaciones respectivas. Se conservan los pines, angulos, tiempos de PWM y credenciales configuradas.

Para preparar AWS, seguir exclusivamente la [guia manual](aws/configuracion/LEEME.md) y [parametros.ejemplo.json](aws/configuracion/parametros.ejemplo.json). El generador solo crea archivos locales. Referencias: region `us-east-2`, Thing `chapa-inteligente-01`, politica `PoliticaChapaInteligente`, regla `ReglaEventosChapa`, Lambda `chapa-almacenar-eventos` y `chapa-skill-alexa`, tablas `HistorialChapa` y `VinculacionesAlexa`. Cuenta, endpoint ATS, habilidad, WiFi y certificados se completan manualmente en los archivos indicados; los secretos no van en el generador.

La [guia de Alexa](aws/alexa/LEEME.md) conserva la invocacion **chapa inteligente** y el idioma **es-MX**; el modelo definitivo esta en `aws/alexa/modelo_interaccion/es-MX.json` y la Lambda desplegada ofrece siete consultas y la orden **DesbloquearCerrojo** para abrir experimentalmente el SG90 del banco. La vinculacion del usuario autorizado ya esta persistida; no hay ordenes de cierre, cambio de modo, autocierre ni vinculacion por voz. La politica IoT autoriza el delta del Shadow; IAM, regla y Lambda se limitan al Thing configurado y esa restriccion no se amplia para aparentar cumplimiento multiobjeto.

## Contrato y seguridad

El [contrato de datos](CONTRATO_DATOS.md) es la referencia de nombres y significados: `estadoPuerta`, `estadoCerrojo`, `modoOperacion`, `segundosAutocierre`, `sensoresDisponibles`, `tipoEvento`, `origen`, `resultado`, `motivo`, `marcaTiempo`, `marcaTiempoServo`, `secuencia`, `idEvento` e `idCredencial`. `marcaTiempo`, `marcaTiempoServo` y `marcaTiempoIngreso` son enteros UTC en milisegundos; el TTL `caducidad` usa segundos. `state`, `desired`, `reported`, `delta` y propiedades de las API conservan sus nombres reservados.

El historico usa PK `nombreObjeto` y SK `claveEvento`. El ID estable del mensaje permite deduplicar reenvios con `PutItem` condicional mientras exista la fila. El firmware mantiene su politica de no publicar UID ni alias local de credencial. Un resultado ejecutado no acredita movimiento fisico.

Se conservan los controles de modo bloqueado, lectura de puerta para bloqueo, correlacion, vigencia y aislamiento de objeto/usuario. Los UID autorizados siguen siendo identificadores fijos visibles en `esp32_control/include/configuracion.h`; no son claves criptograficas ni proporcionan autenticacion RFID resistente a clonacion. No se cambian en esta auditoria.

Los archivos privados estan ignorados: `configuracion_esp_now.h`, `configuracion_telemetria_aws.h`, `configuracion_recursos_aws.local.h`, `secretos.h`, parametros `*.local.json`, `.env`, `.aws/` y formatos comunes de claves/certificados. `.gitignore` no protege secretos que ya estuvieran versionados. El barrido textual de archivos versionables no detecto claves privadas, access keys ni passwords WiFi literales; no sustituye una revision de historial Git, imagenes o video. No se eliminaron certificados ni credenciales locales.

## Auditoria final: RF1 a RF15

Comparacion con los enunciados de Practica 3 y Practica 4. **Implementado** se refiere a codigo/diseno local revisado; no certifica funcionamiento fisico ni despliegue. **Parcial** indica una parte implementada y una dependencia o capacidad pendiente.

| RF | Estado | Evidencia y pendiente principal |
| --- | --- | --- |
| RF1 | Implementado | Reed y RC522; falta revalidacion fisica tras los cambios. |
| RF2 | Parcial | Publicador periodico y por cambios; AWS y certificados nuevos pendientes. |
| RF3 | Implementado en `demo_integral_banco` | El firmware suscribe `update/delta`, aplica `desired.orden.id` y limpia la orden; requiere carga manual y revalidacion fisica. |
| RF4 | Implementado(local) | Alexa consulta la puerta reportada y su vigencia; pendiente comprobacion en consola real. |
| RF5 | Implementado(local) | Alexa escribe la orden de apertura experimental y el actuador virtual completa la ruta Shadow→PWM→historial; no hay confirmacion fisica. |
| RF6 | Implementado(local) | Consulta estimacion del cerrojo sin inventar confirmacion mecanica. |
| RF7 | Parcial | Vinculacion persistente por usuario; solo un Thing habilitado por configuracion. |
| RF8 | Implementado | Resolucion por `context.System.user.userId`, rechazo de no vinculados y objetos fuera de alcance. |
| RF9 | Parcial | Valida existencia y permite eliminar; no permite cambiar a otro Thing con el alcance actual. |
| RF10 | Implementado | Regla exacta y politica IoT con permiso de suscripcion al delta; IAM de Alexa corregido con `iot:UpdateThingShadow` acotado al Thing unico. |
| RF11 | Implementado(local) | Validacion, enriquecimiento, TTL y almacenamiento condicional cubiertos por pruebas; persistencia fisica no comprobada. |
| RF12 | Implementado(local) | Eventos de orden con `origen=voz` y sin `idCredencial`; no equivalen a posicion mecanica. |
| RF13 | Implementado | Autocierre Edge con confirmacion Reed; revalidacion fisica y temporal pendiente. |
| RF14 | Parcial | Modo e intervalo siguen reportados por voz; la placa no aplica cambios de `desired`, solo la orden de apertura experimental. |
| RF15 | Implementado | Dos bocetos y consultas por objeto/rango en [reportes existentes](documentacion/bocetos-reportes.md); no se exige panel implementado. |

RF7/RF9 y la exigencia general de distintos usuarios con objetos propios no quedan completos con una Lambda limitada a un solo Thing. Resolverlo requiere un diseno de autorizacion multiobjeto, no agregar comodines o aceptar un destino dictado por voz. No se implementa esa ampliacion en esta fase.

## Comprobacion final y pendientes

En esta auditoria no se ejecutaron pruebas existentes ni se creo una bateria nueva. Se revisaron sintaxis Python/JSON, referencias, includes, clases de produccion, contratos y plantillas. Se corrigio el import del auxiliar MQTT para que funcione tanto como modulo del paquete `pruebas` como con descubrimiento desde esa carpeta; la comprobacion fue estatica.

Revisión de calidad y compilación del 27/11/2026: **ambos firmwares normales completaron compilación, enlace y generación de `firmware.bin`**. No se ejecutaron pruebas ni se cargaron imágenes a los dispositivos.

| Proyecto | Entorno | Resultado | RAM estática | Flash |
| --- | --- | --- | --- | --- |
| Control | `esp32dev` | SUCCESS, salida 0 | 45 036 / 327 680 bytes (13,7 %) | 764 609 / 1 310 720 bytes (58,3 %) |
| Sensores | `esp32dev` | SUCCESS, salida 0 | 44 496 / 327 680 bytes (13,6 %) | 753 345 / 1 310 720 bytes (57,5 %) |
| Control con código AWS | `telemetria_aws` | SUCCESS, salida 0 | 45 356 / 327 680 bytes (13,8 %) | 765 501 / 1 310 720 bytes (58,4 %) |

Los tres entornos completaron el enlace y generaron ELF/BIN. No se observaron errores ni advertencias de compilación en sus registros finales. Estos tamaños no miden el uso máximo de pila o memoria dinámica durante el funcionamiento. Los registros locales están en `.pio/compilacion_control_final.log`, `.pio/compilacion_sensores.log` y `.pio/compilacion_telemetria_aws.log`; los ELF y BIN están en `.pio/build/esp32dev/` dentro de cada proyecto. Son artefactos ignorados por Git. La variante AWS genera sus imágenes en `.pio/build/telemetria_aws/` del control. Se compiló con la plantilla sin secretos y `ConfiguracionAWS::HABILITADO=false`; no acredita conexión MQTT/TLS, permisos ni recursos reales. Se reutilizó la dependencia ESP32Servo ya instalada en la caché local de ese entorno. Los entornos de simulación, calibración y diagnóstico no se compilaron en esta fase.

La causa comprobada del bloqueo anterior es el permiso de escritura: `C:/Users/HP/.platformio` pertenece a HP y concede a la cuenta aislada únicamente lectura/ejecución. PlatformIO intenta abrir `platforms.lock` en modo escritura y también necesita escribir en `.cache`; no se demostró un bloqueo retenido por otro proceso. No se borró ningún lock ni se modificaron ACL, propietarios o protecciones del sistema.

Para compilar en esta sesión se preparó un core independiente en `%TEMP%/p4_core_revision`, con una copia de la plataforma instalada y uniones de directorio hacia los paquetes existentes. `PLATFORMIO_CORE_DIR` se estableció solo para los procesos de compilación; no se cambiaron los `platformio.ini`. Un primer core dentro de la ruta larga del repositorio superó el permiso pero produjo `CreateProcess: No such file or directory`; con la ruta temporal corta las compilaciones concluyeron. No se ha determinado el límite exacto que causó ese segundo error.

Se conservaron `espressif32@7.1.3`, `framework-arduinoespressif32@4.20017.260907`, ESP32Servo 0.13.0 y MFRC522 1.4.12. Se verificaron ambos INI, las rutas de bibliotecas compartidas, los includes propios y la sintaxis Python de AWS sin ejecutar sus módulos. No hubo dependencias propias sin resolver.

Se aplicó `.clang-format` a trece archivos: `CanalConfiable.h/.cpp`, `EnlaceEspNow.h/.cpp`, `Protocolo.h/.cpp` y `ConfiguracionEspNow.h` en la biblioteca compartida; `GestorEnlaceControl.h/.cpp` en control; `GestorEnlaceSensores.h/.cpp`, `LectorRFID.cpp` y `main.cpp` en sensores. Se separaron instrucciones y declaraciones, con indentación de dos espacios, conservando tokens, comentarios y literales. No se eliminó código cuya falta de uso no estuviera demostrada. Las configuraciones privadas y las pruebas existentes se conservaron.

Pendientes tecnicos conservados:

- Carga manual de `demo_integral_banco` y revalidacion fisica de RF3/RF5; soporte multiobjeto de RF7/RF9 sin ampliar acceso indebidamente.
- La correccion posterior de transporte serializa los pendientes y no confirma tramas atrasadas desconocidas. El limite de intentos, el vencimiento y las colas volatiles siguen permitiendo perdidas; ver la seccion de transporte de la revision de estabilidad.
- Colas de telemetria en RAM, perdidas por reinicio/saturacion y ausencia de destino persistente de fallos tras agotar reintentos AWS. La deduplicacion no garantiza entrega completa ni dura despues de eliminarse el item por TTL.
- Esperas sincronas internas del RC522, margen de pila/heap con TLS y coexistencia real de WiFi/ESP-NOW. Los picos de latencia y los caracteres ilegibles observados necesitan mediciones; no se atribuyen automaticamente a reinicios o alimentacion.
- ESP-NOW sin cifrado si la configuracion privada mantiene ese modo; los UID fijos no son secretos criptograficos. Calibracion, posicion del pestillo, tolerancia mecanica y funcionamiento offline necesitan comprobacion fisica.

Las [pruebas existentes](pruebas/ejecutar_pruebas.py) y los modulos `test_*.py` se conservan. Algunas pruebas historicas de control/consola usan un timeout simulado de 30 s; produccion utiliza 3 s y las pruebas de enlace usan ese limite real. En la revision definitiva de la fase de voz pasaron 42 pruebas Python (1 omitida) y 113 pruebas C++ con hardware simulado; no se hicieron pruebas fisicas.

Los [documentos historicos](documentacion/Informe-Final-Practica-4-Grupo-7.md), la [revision de estabilidad](documentacion/estabilidad-firmware.md) y las evidencias se conservan. Los resultados de fases anteriores no deben leerse como ejecuciones realizadas en esta auditoria.

## Correccion de transporte posterior a la auditoria

`CanalConfiable` conserva cuatro pendientes en RAM, pero transmite solo la cabeza hasta recibir su ACK o agotarla. Reed, RFID, latidos y respuestas usan esa misma cola; un latido ya no adelanta a un Reed pendiente. El ACK se emite despues de entregar el mensaje al consumidor local, o al reconocer un duplicado entre las ocho entregas recientes. No se confirma una trama atrasada que nunca se entrego ni una sesion retirada. La secuencia admite desbordamiento y puede tener huecos por los ACK y envios no aceptados.

El presupuesto de envio es de 600 ms desde la creacion, incluida la espera en cola, con hasta tres intentos separados 200 ms. No se acumulan ordenes de acceso para reproducirlas tras una desconexion larga. Esto limita los reenvios del emisor; no permite conocer la edad fisica exacta de una trama ya en vuelo, pues los relojes de las placas no estan sincronizados. Las reglas de autorizacion, los pines y el controlador fisico no se modifican.

`enlace estado` muestra pendientes, entregados, duplicados, obsoletos, rechazos sin ACK y cancelaciones por cambio de sesion. Son contadores de transporte, no prueba de escritura en DynamoDB. En AWS, el ID de la cabeza de la cola de eventos se conserva mientras se reintenta encolar el mismo evento en MQTT.

La revision del transporte ejecuto solo los doce casos del grupo de estabilidad: seis existentes y seis regresiones acotadas. No se ejecuto la bateria completa ni se hicieron pruebas fisicas. Esta validacion es posterior a la auditoria que no ejecuto pruebas. Los limites de historico y desconexion se detallan en [estabilidad-firmware.md](documentacion/estabilidad-firmware.md).

La [auditoría de Device Shadow](documentacion/revision-shadow.md) detalla RF2, RF3, RF5 y RF14, las confirmaciones de MQTT/Shadow y la validación con actuador simulado. Esa auditoría es histórica: en la fase definitiva `demo_integral_banco` habilitó el consumo remoto de la orden de apertura experimental, sin cierre ni cambios de configuración por voz.

El [diseño de vinculación multiobjeto](documentacion/vinculacion-multiobjeto.md) identifica las dependencias del Thing fijo y propone autorización por usuario y objeto. Es una propuesta pendiente: conocer la serie no demuestra propiedad y la vinculación actual no ofrece esa garantía.

## Fase definitiva de apertura por voz (27/11/2026)

`demo_integral_banco` consume `$aws/things/chapa-inteligente-01/shadow/update/delta`, aplica `desired.orden.id` con `accion=desbloquear` mediante el `ControladorCerradura` y el `ServoCerradura` existentes, publica un evento `origen=voz` sin `idCredencial`, actualiza `bancoRFID.marcaTiempoServo` y limpia `desired.orden` con la versión leída. No hay orden de cierre, cambio de modo ni confirmación mecánica.

| Entorno del control | Resultado | RAM estática | Flash |
| --- | --- | --- | --- |
| `demo_integral_banco` | SUCCESS, salida 0 | 48 584 / 327 680 bytes (14,8 %) | 943 057 / 1 310 720 bytes (71,9 %) |
| `demo_integral` | SUCCESS, salida 0 | 48 148 / 327 680 bytes (14,7 %) | 924 089 / 1 310 720 bytes (70,5 %) |

Pasaron 42 pruebas Python (1 omitida) y 113 pruebas C++ con hardware simulado. La política IoT `PoliticaChapaInteligente` quedó en versión 3 con `iot:Subscribe`/`iot:Receive` para el delta del Shadow, y la Lambda `chapa-skill-alexa` quedó activa con `CodeSha256=Ug2LRU96Uj00maGQXoWkG9omWYCPDLNayTHyOaeq6E0=`. Tras la corrección IAM del 28/11/2026 las verificaciones reales incluyeron una escritura autorizada de `desired.orden` en el Shadow del banco; el firmware actualizado debe ser cargado manualmente por el usuario antes de probar la apertura por voz en el banco físico.

## Corrección de `ForbiddenException` en el banco experimental (28/11/2026)

Con el perfil `puerta-inteligente` en `us-east-2`, los registros de `/aws/lambda/chapa-skill-alexa` mostraron `No se pudo confirmar la operacion AWS: ForbiddenException` y la habilidad respondió `No pude confirmar la operación con el servicio`. La operación rechazada era la escritura `iot-data:UpdateThingShadow` de `desired.orden` por `DesbloquearCerrojo`. Una invocación de solo lectura (`ConsultarPuerta`) con el mismo usuario y vínculo devolvió la lectura del Reed, lo que confirma que `dynamodb:GetItem` e `iot:GetThingShadow` funcionaban y que el fallo era exclusivamente de escritura.

El rol `RolSkillAlexaChapa` tenía la política en línea `PermisosSkillAlexaChapa` con `iot:DescribeThing` e `iot:GetThingShadow`, pero sin `iot:UpdateThingShadow`. La plantilla `aws/configuracion/roles-lambda.propuestos.json` ya incluía esa acción. La corrección aplicada fue añadir únicamente `iot:UpdateThingShadow` a la sentencia IoT existente, conservando el ARN exacto `arn:aws:iot:us-east-2:086473580300:thing/chapa-inteligente-01`. No se añadieron comodines, permisos globales ni permisos administrativos; tampoco se cambiaron firmware, modelo de Alexa, DynamoDB ni el código desplegado de la Lambda. `iam-policy-autopilot` sobre `aws/lambda/chapa-skill-alexa/funcion_lambda.py` confirmó de forma determinista que `iot:GetThingShadow` e `iot:UpdateThingShadow` son las acciones IoT que el código utiliza.

Verificación efectiva: `get-role-policy` muestra las tres acciones IoT sobre el único Thing permitido. Tras la propagación IAM y la creación de un entorno de ejecución nuevo de Lambda, una invocación real de `DesbloquearCerrojo` devolvió `Envié la orden experimental de apertura al SG90...` y no aparecieron nuevos `ForbiddenException` en CloudWatch Logs. El consumidor del banco limpió `desired.orden` y avanzó la versión del Shadow; no hay cerradura ni mecanismo físico conectado, por lo que eso no confirma movimiento mecánico.

Pruebas: `python -m unittest discover -s pruebas -p "test_*.py" -v` terminó con 43 pruebas, 1 omitida (TLS MQTT opcional). No se repitieron las pruebas C++ porque el firmware no se modificó. Limitación: `iam simulate-principal-policy` devolvió `explicitDeny` con `OrganizationsDecisionDetail.AllowedByOrganizations=false` incluso para lecturas que sí funcionan en vivo; la sesión no tiene permisos de lectura de Organizations, por lo que el simulador no pudo evaluar las SCP y la comprobación efectiva se hizo con invocaciones reales. No se realizó commit ni push.
