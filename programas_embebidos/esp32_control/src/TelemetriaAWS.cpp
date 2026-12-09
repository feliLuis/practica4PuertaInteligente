#include "RegistroSerie.h"
#if defined(TELEMETRIA_AWS_HABILITADA) && TELEMETRIA_AWS_HABILITADA
#include "TelemetriaAWS.h"
#include "recursos_aws.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <inttypes.h>
#include <sys/time.h>

#if __has_include("configuracion_telemetria_aws.h")
#include "configuracion_telemetria_aws.h"
#else
#include "configuracion_telemetria_aws.ejemplo.h"
#endif

namespace {
constexpr uint32_t INTERVALO_REPORTE_MS = 30000;
constexpr uint32_t ESPERA_OBSERVACION_MS = 1000;
constexpr uint32_t REINTENTO_WIFI_MS = 30000;
constexpr uint32_t ESPERA_CONEXION_WIFI_MS = 8000;
constexpr int64_t EPOCA_MINIMA_MS = 1704067200000LL;
constexpr int LIMITE_BUZON_BYTES = 4096;
constexpr size_t CAPACIDAD_EVENTOS = 24;

int64_t epocaMs() {
  timeval reloj{};
  gettimeofday(&reloj, nullptr);
  const int64_t ms = static_cast<int64_t>(reloj.tv_sec) * 1000 + reloj.tv_usec / 1000;
  return ms >= EPOCA_MINIMA_MS ? ms : 0;
}

void crearIdEvento(char (&id)[47], int64_t marcaTiempo) {
  uint32_t aleatorio[4];
  esp_fill_random(aleatorio, sizeof(aleatorio));
  snprintf(id, sizeof(id), "%013" PRId64 "#%08" PRIx32 "%08" PRIx32 "%08" PRIx32 "%08" PRIx32,
           marcaTiempo, aleatorio[0], aleatorio[1], aleatorio[2], aleatorio[3]);
}
}

#ifdef DEMO_INTEGRAL
namespace {
const char* buscarBytes(const char* datos, size_t longitud, const char* buscado) {
  const size_t tamano = strlen(buscado);
  if (!tamano || longitud < tamano) return nullptr;
  for (size_t indice = 0; indice + tamano <= longitud; ++indice)
    if (memcmp(datos + indice, buscado, tamano) == 0) return datos + indice;
  return nullptr;
}

const char* saltarDosPuntos(const char* datos, size_t longitud, const char* clave) {
  char patron[64];
  if (snprintf(patron, sizeof(patron), "\"%s\"", clave) < 0) return nullptr;
  const char* encontrado = buscarBytes(datos, longitud, patron);
  if (!encontrado) return nullptr;
  size_t indice = static_cast<size_t>(encontrado - datos) + strlen(patron);
  while (indice < longitud && (datos[indice] == ':' || datos[indice] == ' ' ||
         datos[indice] == '\t' || datos[indice] == '\n' || datos[indice] == '\r')) ++indice;
  return indice < longitud ? datos + indice : nullptr;
}

bool textoJson(const char* datos, size_t longitud, const char* clave, char* destino, size_t capacidad) {
  const char* inicio = saltarDosPuntos(datos, longitud, clave);
  if (!inicio || *inicio != '"') return false;
  const size_t disponible = longitud - static_cast<size_t>(inicio - datos);
  size_t indice = 1;
  size_t destinoIndice = 0;
  while (indice < disponible && destinoIndice + 1 < capacidad) {
    const unsigned char caracter = static_cast<unsigned char>(inicio[indice]);
    if (caracter == '"') {
      destino[destinoIndice] = '\0';
      return destinoIndice > 0;
    }
    if (caracter < 0x20 || caracter == '\\' || caracter == 0x7f) return false;
    destino[destinoIndice++] = static_cast<char>(caracter);
    ++indice;
  }
  return false;
}

bool enteroJson(const char* datos, size_t longitud, const char* clave, int64_t* destino) {
  const char* inicio = saltarDosPuntos(datos, longitud, clave);
  if (!inicio) return false;
  const size_t disponible = longitud - static_cast<size_t>(inicio - datos);
  size_t indice = 0;
  bool negativo = false;
  if (indice < disponible && inicio[indice] == '-') {
    negativo = true;
    ++indice;
  }
  if (indice >= disponible || inicio[indice] < '0' || inicio[indice] > '9') return false;
  int64_t valor = 0;
  while (indice < disponible && inicio[indice] >= '0' && inicio[indice] <= '9') {
    const int digito = inicio[indice++] - '0';
    if (valor > (INT64_MAX - digito) / 10) return false;
    valor = valor * 10 + digito;
  }
  *destino = negativo ? -valor : valor;
  return true;
}

const char* objetoJson(const char* datos, size_t longitud, const char* clave) {
  const char* inicio = saltarDosPuntos(datos, longitud, clave);
  return inicio && *inicio == '{' ? inicio : nullptr;
}
}
#endif

bool TelemetriaAWS::iniciar(uint8_t canalEspNow) {
  if (!ConfiguracionAWS::HABILITADO) return false;
  if (canalEspNow != RecursosAWS::CANAL_ESP_NOW ||
      strcmp(ConfiguracionAWS::NOMBRE_OBJETO, RecursosAWS::NOMBRE_OBJETO) != 0 ||
      strcmp(ConfiguracionAWS::URI_MQTT, RecursosAWS::URI_MQTT) != 0) {
    registrarLinea("[ERROR] WiFi/MQTT no coincide con los recursos AWS configurados; telemetria deshabilitada.");
    return false;
  }
  const auto& bssid = ConfiguracionAWS::BSSID_PUNTO_ACCESO;
  bool bssidValido = false;
  for (auto octeto : bssid) bssidValido |= octeto != 0;
  if (!bssidValido || (bssid[0] & 1) || canalEspNow < 1 || canalEspNow > 13 ||
      !ConfiguracionAWS::SSID_WIFI[0] || strncmp(ConfiguracionAWS::URI_MQTT, "mqtts://", 8) != 0 ||
      !ConfiguracionAWS::NOMBRE_OBJETO[0] || !ConfiguracionAWS::CA_RAIZ[0] ||
      !ConfiguracionAWS::CERTIFICADO_CLIENTE[0] || !ConfiguracionAWS::CLAVE_CLIENTE[0]) {
    registrarLinea("[AWS] Configuracion local de telemetria invalida.");
    return false;
  }
  for (char caracter : ConfiguracionAWS::NOMBRE_OBJETO) {
    if (caracter == '\0') break;
    if (!isalnum(static_cast<unsigned char>(caracter)) && caracter != '-' && caracter != '_')
      return false;
  }
  int longitudEvento = snprintf(topicoEventos_, sizeof(topicoEventos_), "chapa/%s/eventos", ConfiguracionAWS::NOMBRE_OBJETO);
  int longitudShadow = snprintf(topicoShadow_, sizeof(topicoShadow_), "$aws/things/%s/shadow/update",
                              ConfiguracionAWS::NOMBRE_OBJETO);
  if (longitudEvento < 0 || static_cast<size_t>(longitudEvento) >= sizeof(topicoEventos_) ||
      longitudShadow < 0 || static_cast<size_t>(longitudShadow) >= sizeof(topicoShadow_)) return false;

  canal_ = canalEspNow;
  eventos_ = xQueueCreate(CAPACIDAD_EVENTOS, sizeof(Pendiente));
  instantaneas_ = xQueueCreate(1, sizeof(Observacion));
#ifdef DEMO_INTEGRAL
  snprintf(topicoSolicitudRFID_, sizeof(topicoSolicitudRFID_), "chapa/%s/rfid/solicitud", ConfiguracionAWS::NOMBRE_OBJETO);
  snprintf(topicoRespuestaRFID_, sizeof(topicoRespuestaRFID_), "chapa/%s/rfid/respuesta", ConfiguracionAWS::NOMBRE_OBJETO);
  snprintf(topicoDelta_, sizeof(topicoDelta_), "$aws/things/%s/shadow/update/delta", ConfiguracionAWS::NOMBRE_OBJETO);
  solicitudesRFID_ = xQueueCreate(1, sizeof(SolicitudRFID));
  respuestasRFID_ = xQueueCreate(2, sizeof(RespuestaRFID));
  ordenes_ = xQueueCreate(2, sizeof(OrdenDelta));
#endif
  if (eventos_ && instantaneas_
#ifdef DEMO_INTEGRAL
      && solicitudesRFID_ && respuestasRFID_ && ordenes_
#endif
      && xTaskCreate(tareaPublicacion, "telemetria-aws", 6144, this, 1, nullptr) == pdPASS) {
    habilitado_ = true;
    return true;
  }
  if (eventos_) vQueueDelete(eventos_);
  if (instantaneas_) vQueueDelete(instantaneas_);
#ifdef DEMO_INTEGRAL
  if (solicitudesRFID_) vQueueDelete(solicitudesRFID_);
  if (respuestasRFID_) vQueueDelete(respuestasRFID_);
  if (ordenes_) vQueueDelete(ordenes_);
#endif
  return false;
}

#ifdef DEMO_INTEGRAL
bool TelemetriaAWS::solicitarRFID(uint32_t id, const char* alias) {
  if (!habilitado_ || !rfidDisponible_.load()) return false;
  SolicitudRFID solicitud{id, millis(), {}};
  snprintf(solicitud.alias, sizeof(solicitud.alias), "%s", alias);
  return xQueueSend(solicitudesRFID_, &solicitud, 0) == pdTRUE;
}

bool TelemetriaAWS::recibirRFID(RespuestaRFID& respuesta) {
  return habilitado_ && xQueueReceive(respuestasRFID_, &respuesta, 0) == pdTRUE;
}

bool TelemetriaAWS::recibirOrden(OrdenDelta& orden) {
  return habilitado_ && xQueueReceive(ordenes_, &orden, 0) == pdTRUE;
}

bool TelemetriaAWS::limpiarOrden(int64_t version) {
  if (!habilitado_ || !mqtt_) return false;
  char contenido[128];
  const int longitud = version > 0
    ? snprintf(contenido, sizeof(contenido), "{\"state\":{\"desired\":{\"orden\":null,\"estadoCerrojo\":null}},\"version\":%" PRId64 "}", version)
    : snprintf(contenido, sizeof(contenido), "{\"state\":{\"desired\":{\"orden\":null,\"estadoCerrojo\":null}}}");
  return longitud > 0 && static_cast<size_t>(longitud) < sizeof(contenido) && encolar(topicoShadow_, contenido);
}

void TelemetriaAWS::procesarDelta(const char* datos, size_t longitud) {
  if (!datos || !longitud || longitud >= sizeof(datosDelta_)) return;
  const char* inicioOrden = objetoJson(datos, longitud, "orden");
  if (!inicioOrden) return;
  const size_t restante = longitud - static_cast<size_t>(inicioOrden - datos);
  OrdenDelta orden{};
  if (!textoJson(inicioOrden, restante, "id", orden.id, sizeof(orden.id)) ||
      !textoJson(inicioOrden, restante, "accion", orden.accion, sizeof(orden.accion)) ||
      !enteroJson(inicioOrden, restante, "venceEn", &orden.venceEn) ||
      strcmp(orden.accion, "desbloquear") != 0) return;
  orden.version = 0;
  enteroJson(datos, longitud, "version", &orden.version);
  xQueueSend(ordenes_, &orden, 0);
}
#endif

void TelemetriaAWS::registrar(const Evento& evento, uint32_t segundosAutocierre) {
  if (!habilitado_ || evento.simulado || evento.origen == Origen::DIAGNOSTICO) return;
  Pendiente pendiente{evento, segundosAutocierre, epocaMs(), esp_timer_get_time() / 1000};
  if (xQueueSend(eventos_, &pendiente, 0) != pdTRUE) ++descartados_;
}

void TelemetriaAWS::observar(const ContenidoAWS::Instantanea& instantanea) {
  const uint32_t ahora = millis();
  if (!habilitado_ || ahora - ultimaObservacion_ < 100) return;
  ultimaObservacion_ = ahora;
  const Observacion observacion{instantanea, ahora};
  xQueueOverwrite(instantaneas_, &observacion);
}

void TelemetriaAWS::tareaPublicacion(void* instancia) {
  auto& telemetria = *static_cast<TelemetriaAWS*>(instancia);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  telemetria.ultimoIntento_ = millis() - REINTENTO_WIFI_MS;
  for (;;) {
    telemetria.procesarCiclo();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

bool TelemetriaAWS::wifiListo(uint32_t ahora) {
  if (WiFi.status() == WL_CONNECTED) {
    if (WiFi.channel() == canal_) {
#if defined(DIAGNOSTICO_AWS) || defined(DIAGNOSTICO_INTEGRACION)
      if (conectando_) registrarSerie("[WIFI] Conexion establecida en canal %u.\n", unsigned(canal_));
#endif
      conectando_ = false;
      return true;
    }
    registrarLinea("[WIFI] El canal del punto de acceso no coincide. Telemetria pausada; se conserva el canal ESP-NOW.");
    WiFi.disconnect(false, false);
    if (esp_wifi_set_channel(canal_, WIFI_SECOND_CHAN_NONE) != ESP_OK)
      registrarLinea("[ERROR] No se pudo restaurar el canal ESP-NOW tras desconectar WiFi.");
    conectando_ = false;
    ultimoIntento_ = ahora;
    return false;
  }

  if (conectando_ && ahora - ultimoIntento_ >= ESPERA_CONEXION_WIFI_MS) {
    WiFi.disconnect(false, false);
    conectando_ = false;
    registrarLinea("[WIFI] Conexion agotada; siguiente intento espaciado 30 s.");
  }
  if (!conectando_) {
    uint8_t canalActivo;
    wifi_second_chan_t secundario;
    if (esp_wifi_get_channel(&canalActivo, &secundario) == ESP_OK && canalActivo != canal_)
      esp_wifi_set_channel(canal_, WIFI_SECOND_CHAN_NONE);
    if (ahora - ultimoIntento_ >= REINTENTO_WIFI_MS) {
      ultimoIntento_ = ahora;
      conectando_ = true;
      registrarLinea("[WIFI] Iniciando conexion al punto de acceso configurado.");
      WiFi.begin(ConfiguracionAWS::SSID_WIFI, ConfiguracionAWS::CLAVE_WIFI, canal_, ConfiguracionAWS::BSSID_PUNTO_ACCESO);
    }
  }
  return false;
}

void TelemetriaAWS::eventoMQTT(void* instancia, esp_event_base_t, int32_t evento, void* datos) {
  auto& telemetria = *static_cast<TelemetriaAWS*>(instancia);
  if (evento == MQTT_EVENT_CONNECTED) {
    telemetria.conectado_.store(true);
    telemetria.refrescar_.store(true);
#ifdef DEMO_INTEGRAL
    telemetria.suscripcionRFID_ = esp_mqtt_client_subscribe(telemetria.mqtt_, telemetria.topicoRespuestaRFID_, 1);
    telemetria.suscripcionDelta_ = esp_mqtt_client_subscribe(telemetria.mqtt_, telemetria.topicoDelta_, 1);
    registrarLinea("[MQTT] MQTT/TLS conectado. Suscribiendo respuestas RFID y ordenes de voz.");
  } else if (evento == MQTT_EVENT_SUBSCRIBED) {
    const auto dato = static_cast<esp_mqtt_event_handle_t>(datos);
    if (dato && dato->msg_id == telemetria.suscripcionRFID_)
      telemetria.rfidDisponible_.store(true);
    if (dato && dato->msg_id >= 0 && dato->msg_id == telemetria.suscripcionDelta_)
      registrarLinea("[MQTT] Suscrito a update/delta para ordenes de voz.");
  } else if (evento == MQTT_EVENT_DATA) {
    const auto dato = static_cast<esp_mqtt_event_handle_t>(datos);
    RespuestaRFID respuesta{};
    if (dato && dato->topic && dato->data && dato->current_data_offset == 0 &&
        dato->topic_len == int(strlen(telemetria.topicoRespuestaRFID_)) &&
        memcmp(dato->topic, telemetria.topicoRespuestaRFID_, dato->topic_len) == 0 &&
        dato->data_len == dato->total_data_len && dato->data_len > 0 &&
        dato->data_len < int(sizeof(respuesta.texto)) && !memchr(dato->data, 0, dato->data_len)) {
      memcpy(respuesta.texto, dato->data, dato->data_len);
      xQueueSend(telemetria.respuestasRFID_, &respuesta, 0);
    }
    if (dato && dato->topic && dato->data && dato->topic_len == int(strlen(telemetria.topicoDelta_)) &&
        memcmp(dato->topic, telemetria.topicoDelta_, dato->topic_len) == 0 &&
        dato->total_data_len > 0 && dato->total_data_len < int(sizeof(telemetria.datosDelta_))) {
      if (dato->current_data_offset == 0) {
        telemetria.longitudDelta_ = 0;
        telemetria.datosDelta_[0] = '\0';
      }
      const size_t offset = static_cast<size_t>(dato->current_data_offset);
      const size_t longitud = static_cast<size_t>(dato->data_len);
      if (offset == telemetria.longitudDelta_ && offset + longitud < sizeof(telemetria.datosDelta_)) {
        memcpy(telemetria.datosDelta_ + offset, dato->data, longitud);
        telemetria.longitudDelta_ = offset + longitud;
        telemetria.datosDelta_[telemetria.longitudDelta_] = '\0';
        if (offset + longitud == static_cast<size_t>(dato->total_data_len))
          telemetria.procesarDelta(telemetria.datosDelta_, telemetria.longitudDelta_);
      }
    }
#else
    registrarLinea("[MQTT] MQTT/TLS conectado (solo publicacion).");
#endif
  } else if (evento == MQTT_EVENT_DISCONNECTED) {
#ifdef DEMO_INTEGRAL
    telemetria.rfidDisponible_.store(false);
    telemetria.longitudDelta_ = 0;
    telemetria.datosDelta_[0] = '\0';
#endif
    if (telemetria.conectado_.exchange(false)) registrarLinea("[MQTT] MQTT desconectado.");
  } else if (evento == MQTT_EVENT_ERROR) {
    auto informacion = static_cast<esp_mqtt_event_handle_t>(datos);
    if (informacion && informacion->error_handle) {
      const auto& error = *informacion->error_handle;
      if (error.error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT)
        registrarSerie("[ERROR] MQTT transporte tipo=%d esp=%d tls=%d socket=%d.",
          int(error.error_type), int(error.esp_tls_last_esp_err), error.esp_tls_stack_err, error.esp_transport_sock_errno);
      else registrarSerie("[ERROR] MQTT tipo=%d.", int(error.error_type));
    }
  } else if (evento == MQTT_EVENT_DELETED) {
    ++telemetria.descartados_;
#if defined(DIAGNOSTICO_AWS) || defined(DIAGNOSTICO_INTEGRACION)
  } else if (evento == MQTT_EVENT_PUBLISHED) {
    const auto publicado = static_cast<esp_mqtt_event_handle_t>(datos);
    if (publicado) registrarSerie("[MQTT] PUBACK id=%d.\n", publicado->msg_id);
#endif
  }
}

bool TelemetriaAWS::iniciarMQTT() {
  esp_mqtt_client_config_t configuracion{};
  configuracion.uri = ConfiguracionAWS::URI_MQTT;
  configuracion.client_id = ConfiguracionAWS::NOMBRE_OBJETO;
  configuracion.cert_pem = ConfiguracionAWS::CA_RAIZ;
  configuracion.client_cert_pem = ConfiguracionAWS::CERTIFICADO_CLIENTE;
  configuracion.client_key_pem = ConfiguracionAWS::CLAVE_CLIENTE;
  configuracion.reconnect_timeout_ms = 10000;
  configuracion.network_timeout_ms = 4000;
  mqtt_ = esp_mqtt_client_init(&configuracion);
  if (!mqtt_) return false;
  if (esp_mqtt_client_register_event(mqtt_, MQTT_EVENT_ANY, eventoMQTT, this) == ESP_OK &&
      esp_mqtt_client_start(mqtt_) == ESP_OK) return true;
  esp_mqtt_client_destroy(mqtt_);
  mqtt_ = nullptr;
  return false;
}

bool TelemetriaAWS::encolar(const char* topico, const char* contenido) {
  return esp_mqtt_client_get_outbox_size(mqtt_) < LIMITE_BUZON_BYTES &&
         esp_mqtt_client_enqueue(mqtt_, topico, contenido, 0, 1, 0, true) >= 0;
}

void TelemetriaAWS::procesarCiclo() {
  if (xQueueReceive(instantaneas_, &observacion_, 0) == pdTRUE) tieneInstantanea_ = true;
  const uint32_t descartes = descartados_.load();
  if (descartes != descartesRegistrados_) {
    descartesRegistrados_ = descartes;
    registrarSerie("[AWS] Telemetria descartada: %lu\n", static_cast<unsigned long>(descartes));
  }
  const uint32_t ahora = millis();
  if (!wifiListo(ahora)) return;
  if (!horaSolicitada_) {
    configTime(0, 0, "pool.ntp.org");
    horaSolicitada_ = true;
#if defined(DIAGNOSTICO_AWS) || defined(DIAGNOSTICO_INTEGRACION)
    registrarLinea("[SNTP] Esperando hora UTC.");
#endif
  }
  const int64_t utc = epocaMs();
  if (!utc) return;
#if defined(DIAGNOSTICO_AWS) || defined(DIAGNOSTICO_INTEGRACION)
  static bool horaRegistrada = false;
  if (!horaRegistrada) {
    registrarSerie("[SNTP] Hora UTC disponible ms=%" PRId64 ".\n", utc);
    horaRegistrada = true;
  }
#endif
  if (!mqtt_) {
    static uint32_t ultimoInicio = ahora - 10000;
    if (ahora - ultimoInicio >= 10000) {
      ultimoInicio = ahora;
      if (!iniciarMQTT()) registrarLinea("[ERROR] Fallo el inicio de MQTT.");
    }
    return;
  }
  if (!conectado_.load()) return;
  if (refrescar_.exchange(false)) {
    estadoEncolado_ = false;
    ultimaLectura_ = ahora - INTERVALO_REPORTE_MS;
  }

  char contenido[640];
#ifdef DEMO_INTEGRAL
  SolicitudRFID solicitud{};
  if (xQueueReceive(solicitudesRFID_, &solicitud, 0) == pdTRUE &&
      rfidDisponible_.load() && millis() - solicitud.creada < 4000) {
    snprintf(contenido, sizeof(contenido), "{\"idSolicitud\":%" PRIu32 ",\"idCredencial\":\"%s\"}",
             solicitud.id, solicitud.alias);
    if (!encolar(topicoSolicitudRFID_, contenido))
      registrarLinea("[MQTT] No se pudo encolar la consulta RFID.");
  }
#endif
  const bool vigente = tieneInstantanea_ && ahora - observacion_.observadoEn <= ESPERA_OBSERVACION_MS;
  const auto& instantanea = observacion_.instantanea;
#ifndef DIAGNOSTICO_AWS
  if (vigente && (!estadoEncolado_ || ahora - ultimoEncoladoShadow_ >= INTERVALO_REPORTE_MS || !ContenidoAWS::mismoEstado(instantanea, ultimoEstadoEncolado_)) &&
      ContenidoAWS::estadoReportado(contenido, sizeof(contenido), instantanea, utc) && encolar(topicoShadow_, contenido)) {
    ultimoEstadoEncolado_ = instantanea;
    ultimoEncoladoShadow_ = ahora;
    estadoEncolado_ = true;
  }
#endif

  char id[47];
  Pendiente pendiente{};
  if (xQueuePeek(eventos_, &pendiente, 0) == pdTRUE) {
    const int64_t antiguedad = esp_timer_get_time() / 1000 - pendiente.tiempoActivoCapturaMs;
    // Antes de SNTP, reconstruye la hora de captura con el reloj monotónico de arranque.
    if (!idPendiente_[0]) crearIdEvento(idPendiente_, pendiente.capturadoMs ? pendiente.capturadoMs : utc - antiguedad);
    if (!ContenidoAWS::evento(contenido, sizeof(contenido), pendiente.evento, pendiente.segundosAutocierre, idPendiente_, antiguedad > 1000)) {
      xQueueReceive(eventos_, &pendiente, 0);
      idPendiente_[0] = '\0';
      ++descartados_;
    } else if (encolar(topicoEventos_, contenido)) {
      xQueueReceive(eventos_, &pendiente, 0);
      idPendiente_[0] = '\0';
    }
  } else if (vigente && ahora - ultimaLectura_ >= INTERVALO_REPORTE_MS) {
    crearIdEvento(id, utc);
    if (ContenidoAWS::lectura(contenido, sizeof(contenido), instantanea, id) && encolar(topicoEventos_, contenido)) {
      ultimaLectura_ = ahora;
#ifdef DIAGNOSTICO_AWS
      registrarSerie("[AWS] Lectura sintetica encolada idEvento=%s.\n", id);
#endif
    }
  }
}
#endif
