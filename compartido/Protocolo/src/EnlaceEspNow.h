#pragma once
#include "EnlaceLocal.h"
#include <esp_now.h>
#include <stdint.h>
#include <atomic>

class EnlaceEspNow : public EnlaceLocal {
public:
  static constexpr uint8_t CAPACIDAD_COLA = 6;

  struct Configuracion {
    uint8_t macPar[6];
    bool parConfigurado;
    uint8_t canal;
    bool cifradoHabilitado;
    uint8_t pmk[16];
    uint8_t lmk[16];
  };

  struct Estadisticas {
    std::atomic<uint32_t> encolados, recibidos, enviados, fallosEnvio, noAutorizados,
        tamanoInvalido, tramasInvalidas, desbordamientos;
  };

  explicit EnlaceEspNow(const Configuracion& configuracion);
  bool iniciar() override;
  bool enviar(const Protocolo::Mensaje& mensaje) override;
  void alRecibir(std::function<void(const Protocolo::Mensaje&)> funcionNotificacion) override;
  void actualizar() override;
  bool listo() const override;
  const Estadisticas& estadisticas() const;
  const uint8_t* macPar() const;
  uint8_t canal() const;
  static bool macParValida(const uint8_t* mac);

private:
  struct Trama {
    uint8_t datos[Protocolo::TAMANO_TRAMA];
    uint8_t longitud;
  };

  static EnlaceEspNow* instancia_;
  static void funcionRecepcion(const uint8_t* mac, const uint8_t* datos, int longitud);
  static void funcionEnvio(const uint8_t* mac, esp_now_send_status_t estadoEnvio);
  void encolar(const uint8_t* mac, const uint8_t* datos, int longitud);
  Configuracion configuracion_;
  Estadisticas estadisticas_;
  Trama cola_[CAPACIDAD_COLA];
  volatile uint8_t cabecera_, colaFinal_, cantidad_;
  bool listo_;
  std::function<void(const Protocolo::Mensaje&)> funcionNotificacion_;
};
