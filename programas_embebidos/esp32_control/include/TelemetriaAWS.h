#pragma once

#include "ContenidoTelemetriaAWS.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <mqtt_client.h>

class TelemetriaAWS {
public:
  bool iniciar(uint8_t canalEspNow);
  void registrar(const Evento& evento, uint32_t segundosAutocierre);
  void observar(const ContenidoAWS::Instantanea& instantanea);
#ifdef DEMO_INTEGRAL
  struct RespuestaRFID { char texto[80]; };
  struct OrdenDelta { char id[96]; char accion[24]; int64_t venceEn; int64_t version; };
  bool solicitarRFID(uint32_t id, const char* alias);
  bool recibirRFID(RespuestaRFID& respuesta);
  bool recibirOrden(OrdenDelta& orden);
  bool limpiarOrden(int64_t version);
#endif

private:
  struct Pendiente {
    Evento evento;
    uint32_t segundosAutocierre;
    int64_t capturadoMs;
    int64_t tiempoActivoCapturaMs;
  };
  struct Observacion {
    ContenidoAWS::Instantanea instantanea;
    uint32_t observadoEn;
  };

  static void tareaPublicacion(void* instancia);
  static void eventoMQTT(void* instancia, esp_event_base_t base, int32_t evento, void* datos);
#ifdef DEMO_INTEGRAL
  void procesarDelta(const char* datos, size_t longitud);
#endif
  void procesarCiclo();
  bool wifiListo(uint32_t ahora);
  bool iniciarMQTT();
  bool encolar(const char* topico, const char* contenido);

  QueueHandle_t eventos_ = nullptr;
  QueueHandle_t instantaneas_ = nullptr;
#ifdef DEMO_INTEGRAL
  struct SolicitudRFID { uint32_t id; uint32_t creada; char alias[16]; };
  QueueHandle_t solicitudesRFID_ = nullptr;
  QueueHandle_t respuestasRFID_ = nullptr;
  std::atomic<bool> rfidDisponible_{false};
  int suscripcionRFID_ = -1;
  int suscripcionDelta_ = -1;
  char topicoSolicitudRFID_[112]{};
  char topicoRespuestaRFID_[112]{};
  char topicoDelta_[120]{};
  QueueHandle_t ordenes_ = nullptr;
  char datosDelta_[512]{};
  size_t longitudDelta_ = 0;
#endif
  esp_mqtt_client_handle_t mqtt_ = nullptr;
  std::atomic<bool> conectado_{false};
  std::atomic<bool> refrescar_{false};
  std::atomic<uint32_t> descartados_{0};
  uint32_t descartesRegistrados_ = 0;
  uint32_t ultimoIntento_ = 0;
  uint32_t ultimoEncoladoShadow_ = 0;
  uint32_t ultimaLectura_ = 0;
  uint32_t ultimaObservacion_ = 0;
  uint8_t canal_ = 0;
  bool habilitado_ = false;
  bool conectando_ = false;
  bool horaSolicitada_ = false;
  bool tieneInstantanea_ = false;
  // Confirma solo la admision al buzon MQTT, no la aceptacion del servicio Shadow.
  bool estadoEncolado_ = false;
  Observacion observacion_{};
  ContenidoAWS::Instantanea ultimoEstadoEncolado_{};
  char topicoEventos_[96]{};
  char topicoShadow_[112]{};
  char idPendiente_[47]{}; // Identidad de la cabeza FIFO, estable mientras no se retire.
};
