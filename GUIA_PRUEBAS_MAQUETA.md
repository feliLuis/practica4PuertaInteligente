# Guía de pruebas de la maqueta y cierre del informe

## Preparación

- Registra fecha, hora local, responsable, versión Git o copia del código, entorno cargado en cada placa, Thing y versión del modelo de Alexa. Guarda un log de arranque de cada ESP32. Si el firmware incluye cambios sin commit, anótalo.
- Monta el SG90 de forma visible y prueba primero en la maqueta, con el recorrido libre. Verifica fuente, masa común y adaptación de nivel de ECHO con el circuito apagado antes de energizar. Registra los componentes y los valores medidos o identificados para dibujar el esquema.
- **Sensores:** `esp32dev` en todas las pruebas físicas. **Control:** `esp32dev` para Reed, servo, indicadores, reglas y RFID local. `telemetria_aws` agrega eventos y Shadow con lista local. `demo_integral_banco` para RFID autorizado en AWS, caché y apertura experimental por Alexa. Restaura el estado inicial de puerta, servo, modo y caché cuando cambies de prueba.
- Para perder Internet conservando ESP-NOW, mantén encendido el AP de 2,4 GHz y su canal. Interrumpe su salida a Internet. Registra por separado un ensayo apagando el AP si quieres evaluar la pérdida de Wi-Fi.
- Como evidencia física, graba puerta, servo y LEDs en un mismo encuadre con audio y cronómetro visible. Guarda también logs y exportaciones. Para la nube, guarda cada `idEvento`, el Thing, timestamps y versión del Shadow cuando apliquen. Usa alias y redacta UID, claves, certificados e identificadores personales.
- Fija por escrito las metas de latencia, exactitud y tolerancia que falten antes de medir. Usa **Pasa**, **Falla**, **No ejecutada** o **Sin implementar**. Registra también repeticiones fallidas, reinicios y causas. Si un criterio depende de más de un perfil, consigna el resultado de cada perfil por separado.

### Orden sugerido de sesión

1. **Maqueta local.** Alimentación y arranque, Reed, RFID, HC-SR04, indicadores y reglas F3–F8. Haz N2, N4–N6, N15 y N19 con el montaje estable.
2. **Banco y AWS.** Comprueba el Shadow y un evento de referencia antes de medir. Haz F1, F2 y F11 con una tarjeta conocida y una revocable. Continúa con la caché y reconexión F9–F10; después, Alexa F17–F18/F20 y DynamoDB F21.
3. **Corrida larga.** Captura N1, N7, N12 y N13 en una sola ventana de al menos 30 min. Deja registro del perfil y de cualquier interrupción planificada. Haz N16–N18 y N20 aparte.
4. **Funciones pendientes.** Ejecuta los casos de portal, alta por voz y cambios por voz cuando tengan implementación verificable. Para los reportes existentes, conserva el CSV y repite F22–F24.

## Pruebas funcionales

| ID | Entorno y procedimiento | Criterio y evidencia que debes guardar | Resultado |
| --- | --- | --- | --- |
| F1 | Banco. Con Internet y puerta cerrada, presenta una tarjeta con alias activo. | Abre, un pitido, LED de desbloqueo y evento `acceso/ejecutado`. Guarda video, solicitud correlacionada y fila. | |
| F2 | Banco. Prueba un alias denegado y una tarjeta sin mapeo por separado. | Sigue bloqueada, patrón de rechazo y motivo correspondiente por caso. Guarda video, log y evento si se publica. | |
| F3 | Local o banco. Desbloquea en automático con Reed cerrado y mantén la puerta cerrada. | Solicita bloqueo a los 10 s configurados y mueve el servo tras la confirmación Reed. Graba tiempos de orden y servo. | |
| F4 | Local o banco. Desbloquea, abre y cierra antes del autocierre. | Rebloqueo 2 s después del cierre confirmado, dentro de la tolerancia fijada. Guarda video y log. | |
| F5 | Local o banco. Mantén la puerta abierta y solicita bloqueo; repite con Reed sin lectura vigente si puedes hacerlo sin alterar el montaje. | El servo no bloquea sin confirmación fresca de puerta cerrada. Tras cerrar, observa el camino automático aplicable. Guarda video y log. | |
| F6 | Local o banco. Deja abierta más de 30 s, cierra y repite un segundo episodio. | Un evento `puerta_abierta_prolongada` por episodio. El buzzer puede repetir pitidos hasta cerrar. Guarda video con audio y captura de los dos eventos. | |
| F7 | Local o banco. Sostén la mano a 5–10 cm por al menos 300 ms, mantenla, retírala y vuelve a acercarla tras la pausa de 3 s. | Un desbloqueo por acercamiento válido y rearme tras retirar. Con telemetría, `acceso/borde/ejecutado`, motivo `salida_sensor`. Guarda video con regla y log. | |
| F8 | Prueba aparte del firmware si puedes configurar `bloqueado` localmente. La maqueta de entrega usa automático. | Ninguno abre; el sensor de salida no genera rechazo. Guarda estado inicial, video y log. Si no se prueba en la entrega, registra el alcance del perfil de ensayo. | |
| F9 | Banco. Autoriza un alias en nube, anota la hora y desconecta Internet. Preséntalo dentro de 180 s desde la última respuesta activa. | Abre desde caché ante un fallo contemplado, eventualmente tras timeout. Guarda tiempo, log y motivo `autorizacion_cache_offline`. Si publicas al reconectar, correlaciona la fila. | |
| F10 | Banco. Sin Internet, presenta un alias mapeado que nunca fue autorizado y luego uno cuya autorización superó 180 s. Repite uno tras reinicio como prueba adicional. | Ninguno abre. Guarda registro del último permiso, del corte y del tiempo transcurrido. | |
| F11 | Banco. Autoriza, revoca en el sistema de prueba y vuelve a presentar con Internet. | Se rechaza y se invalida la entrada cacheada. Para demostrar la invalidación, repite sin Internet dentro de la vigencia original. Guarda cambio de estado y motivos. | |
| F12 | Portal sin implementar. Arrancar sin credenciales cuando esté disponible. | Levanta el AP y el portal. Captura SSID y página, sin claves. | Sin implementar |
| F13 | Portal sin implementar. Configurar una red nueva. | Se conecta y publica. Guarda captura del portal, consola y MQTT. | Sin implementar |
| F14 | Portal sin implementar. Reiniciar tras guardar la red. | Se reconecta con la configuración guardada. Guarda log de arranque. | Sin implementar |
| F15 | Portal sin implementar. Arrancar con el pulsador de reapertura. | Reabre el portal sin reflashear. Graba pulsador, arranque y portal. | Sin implementar |
| F16 | Vinculación por voz sin implementar. Probar alta y selección con otro usuario/Thing cuando exista. | Vínculo persistente y acceso al Thing autorizado. Como prueba aparte, valida el vínculo preaprovisionado actual y rechazo sin vínculo en N16. | Sin implementar |
| F17 | Alexa. Ejecuta las siete consultas contra un reporte reciente después de provocar estados conocidos. | Respuestas coherentes para puerta, cerrojo, modo, autocierre, servo, alias y sensores. Guarda tabla de siete frases, respuestas y referencia al Shadow. | |
| F18 | Banco. Con reporte reciente y banco activo, pide «abre la puerta». | Correlaciona intento de Alexa, ID de orden, delta, servo, evento de voz y limpieza de `desired.orden`. La respuesta hablada por sí sola acredita recepción, no movimiento. | |
| F19 | Cierre, modo y autocierre por voz sin implementar. | Cuando existan los intents, comprobar efecto y nuevo `reported` para cada uno. Los cambios locales pueden registrarse como comprobación separada. | Sin implementar |
| F20 | Banco. Abre por voz, abre y cierra la puerta y verifica el rebloqueo; repite con una orden vencida o un estado de modo bloqueado si tienes una configuración que lo permita. | Se respeta Reed y la orden inválida no vuelve a activar el servo. Guarda orden, estados y video. Si algún escenario no se pudo preparar, individualízalo. | |
| F21 | Entorno con AWS. Cruza los eventos que correspondan a F1–F10 por ID, distinguiendo encolado local, publicación y persistencia. | Fila con Thing, tiempos, origen, resultado y motivo cuando aplique. Explica ausencias por perfil sin AWS, evento no emitido, cola o corte. Guarda la tabla de cruce. | |
| F22 | Importa `reportes/eventos.csv` en el notebook existente y vuelve a correr los tres análisis. | Uso por horario, rechazos y puerta abierta prolongada a partir de filas rastreables. Guarda gráficos y archivo fuente. | Por reproducir |
| F23 | Prueba al menos dos Things o un filtro vacío y rangos con límites conocidos. | La salida coincide con el filtro y la zona horaria declarados. Guarda conteos de control. | Por reproducir |
| F24 | Ejecuta exportación → `reportes/eventos.csv` → notebook con tiempos registrados. | Procedimiento reproducible y actualización observada. Guarda parámetros anonimizados, CSV y fecha de ejecución. | Por reproducir |

## Pruebas no funcionales

| ID | Procedimiento y criterio | Dato/evidencia que debes guardar | Resultado |
| --- | --- | --- | --- |
| N1 | Opera 30 min o más con tráfico representativo. Criterio local: sin reinicios ni bloqueos. Registra por separado si los datos llegan a AWS y, cuando existan, al reporte. | Inicio/fin, veces que se accionó cada entrada, log continuo y ventana del histórico. | |
| N2 | Diez pasadas por perfil. Mide desde presentar la tarjeta hasta inicio de movimiento. Aplica el umbral acordado a media y máximo; cuenta los intentos sin movimiento. | Diez tiempos en ms, perfil, media, máximo y fallos. | |
| N3 | Diez frases válidas en el banco. Toma un origen consistente, por ejemplo fin de la frase, hasta inicio del servo. | Diez tiempos, media, máximo, fallos, video e IDs de orden. | |
| N4 | Veinte ciclos completos de apertura/cierre. Anota cada transición y estado correcto esperado luego de estabilizar. | Aciertos/40 transiciones, errores/desconocidos y criterio porcentual declarado. | |
| N5 | Veinte presentaciones separadas, retirando la tarjeta entre intentos; respeta supresión de repetición. | Aciertos/20 y resultado de autorización aparte del resultado de lectura. | |
| N6 | Prueba 5, 10, 15 y 20 cm con regla, mismo tiempo de presencia y rearme entre intentos. Repite y documenta el número por distancia. | Esperado: detección a 5/10 cm y sin nueva solicitud a 15/20 cm. Anota falsos disparos, fallos y repetición con mano sostenida. | |
| N7 | Con MQTT y reloj sincronizado, calcula diferencias entre lecturas periódicas consecutivas. | Número de intervalos, media, mínimo, máximo y tolerancia acordada alrededor de 30 s. Marca huecos o congestión de cola. | |
| N8 | Con portal implementado, cronometra diez altas de red desde inicio de configuración a primera publicación. | Media, máximo, intentos fallidos y evidencia del portal. | Sin implementar |
| N9 | Con el firmware actual, prueba SSID/clave inválidos y pérdida del AP por separado. Verifica reintentos y funcionamiento local. El caso de retorno al portal sigue pendiente. | Log con duración por intento y separación entre reintentos. Referencia de código: 8 s y 30 s. | |
| N10 | En banco, prepara una orden de prueba válida antes del corte o dentro de la vigencia del último reporte. Confirma que llegó a `desired` mientras el banco aún no la consumió. Restablece en una corrida antes de vencer y en otra después. | Orden, vencimiento, hora de restauración, deltas y video. Alexa puede rechazar la creación si el reporte ya está vencido; esa corrida mide rechazo de la skill, no reconexión. | |
| N11 | Ejecuta F9/F10. Incluye dos alias cacheados, acceso repetido sin renovar TTL y reinicio. Aísla el fallo específico que activó el fallback. | Alias, última autorización activa, hora de cada intento y resultado; vigencia de 180 s y límite de dos alias. | |
| N12 | Cruza por ID los eventos publicados/confirmados y las filas de DynamoDB. Si retransmites en un entorno de pruebas, usa el mismo ID para evaluar deduplicación. | Totales generados, publicados, persistidos, faltantes y duplicados. Explica cada diferencia y conserva la exportación del rango. | |
| N13 | Calcula `marcaTiempoIngreso − marcaTiempo` en ms para filas correlacionadas con reloj válido y `diferido=false`. | Datos crudos, tamaño de muestra, media, máximo y valores atípicos; etiqueta latencia captura→ingreso. | |
| N14 | Registra la hora de persistencia y la primera actualización del gráfico del notebook que incluye ese dato. | Tiempo en minutos, método de exportación y comparación con el objetivo declarado. | Por reproducir |
| N15 | Diez ciclos sin abrir y diez abriendo y cerrando. Mide desde desbloqueo o cierre Reed, según caso, hasta inicio del bloqueo. | Dos series, medias, máximos y desviación respecto a 10 s y 2 s. Registra el retardo de confirmación Reed. | |
| N16 | Intenta consulta y apertura con usuario sin vínculo. Revisa fuentes, logs y anexos. | Rechazo y Shadow sin cambios; registrar hallazgo de UID de laboratorio en fuente y salida completa en perfil diagnóstico. Redacta los valores. | |
| N17 | Exporta desde la cuenta autorizada política IoT, regla y roles vigentes con recursos y acciones, sanitizando identificadores. Compáralos con los temas y operaciones usados. | Tabla de mínimo privilegio con versión, fecha y desviaciones justificadas. | |
| N18 | Proyecta mensajes IoT, invocaciones Lambda, lecturas/escrituras DynamoDB y costo de la herramienta de reporte. | Hoja de cálculo o tabla con región, fecha, hipótesis, precios oficiales vigentes y capa gratuita aplicable. | |
| N19 | Prueba ciclos de servo, buzzer y LEDs juntos durante tráfico normal. | Video, log de arranque/reinicios y tensión observada si tienes instrumento. Documenta la fuente y el cableado. | |
| N20 | Ejecuta `python pruebas/ejecutar_pruebas.py` y `python -m unittest discover -s pruebas -p "test_*.py" -v`. | Consola completa, versión Git, entorno, aprobadas, fallidas y omitidas con motivo. Conserva por separado las cifras históricas. | |

## Plantilla para cada corrida

| Campo | Valor |
| --- | --- |
| ID, repetición y fecha/hora | |
| Entorno de sensores/control, versión y Thing | |
| Condición inicial y cambio aplicado | |
| Hora inicial, hora final y unidad | |
| Resultado esperado y observado | |
| IDs de orden/evento y evidencia | |
| Veredicto y causa si falla o se omite | |

Nombres sugeridos: `F04-r03-video.mp4`, `F04-r03-control.log`, `F21-eventos.csv`, `N15-mediciones.csv`. En el informe, cada fila debe enlazar al archivo que permita comprobar el veredicto.

## Qué falta para cerrar el informe

- **Montaje.** Fotos generales y de detalle (ambas placas, conexión de sensores y actuadores, fuente), esquema eléctrico legible, valores de componentes y versión de firmware instalada.
- **Pruebas.** Completar la matriz de veredictos con mediciones y evidencias reales. Priorizar F1–F11, F17–F18/F20–F21 y N1–N7/N9–N13/N15/N19–N20 según lo que funcione en la maqueta. Confirmar ESP-NOW y sus indicadores de cifrado en ambos logs de arranque.
- **AWS y Alexa.** Guardar evidencia fechada del Thing, política y regla activas, Lambda/handler, tablas/TTL, modelo Alexa y permisos. Verificar en especial la regla RFID, la tabla de credenciales y el rol que permite contestar por MQTT. Incorporar al informe solo lo identificado en la cuenta que se usó.
- **Entregables de software.** RF16 (portal), F16 (vinculación por voz) y F19 (cierre/cambios por voz) siguen abiertos. RF17–RF18 cuentan con notebook; el CSV fuente está adjunto y falta reejecutar los gráficos y documentar la exportación. Si entran en la entrega, requieren código y evidencia. Si quedan fuera del alcance alcanzado, conserva el estado explícito en resultados y conclusiones.
- **Trazabilidad académica.** Cotejar consignas originales RF1–RF15 y observaciones del docente de P4. Completar metas RNF y costos con fecha, actualizar matriz RF/RNF y redactar conclusiones con los datos obtenidos.

[Informe del repositorio](Informe-Proyecto-Final-Grupo-7.md) · [Auditoría técnica](AUDITORIA_PROYECTO_FINAL.md)
