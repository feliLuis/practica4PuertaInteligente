#pragma once
#include "EnlaceLocal.h"
#include <functional>

class CanalConfiable {
public:
  static constexpr uint8_t MAXIMO_PENDIENTES = 4, MAXIMO_INTENTOS = 3, MAXIMO_RECIENTES = 8;
  static constexpr uint32_t ESPERA_ACK_MS = 200, ESPERA_ENLACE_MS = 3000;
  // Incluye la espera en cola: no prolonga la vida de solicitudes de acceso.
  static constexpr uint32_t VIGENCIA_ENVIO_MS = ESPERA_ACK_MS * MAXIMO_INTENTOS;

  struct Estadisticas {
    uint32_t recibidos, entregados, duplicados, obsoletos, cambiosSesion, confirmaciones;
    uint32_t reintentos, agotados, desbordamientosCola, fallosEnvio, rechazadosSinACK,
        canceladosSesion;
  };

  CanalConfiable(EnlaceLocal& enlace, uint32_t idSesion);
  bool iniciar();
  void actualizar();
  uint32_t enviar(Protocolo::Tipo tipo,
                  Protocolo::EstadoPuerta puerta = Protocolo::EstadoPuerta::DESCONOCIDO,
                  const uint8_t* uid = nullptr, uint8_t longitudUID = 0,
                  uint32_t sesionCorrelacionada = 0, uint32_t secuenciaCorrelacionada = 0,
                  bool confiable = true);
  void alRecibirMensaje(std::function<void(const Protocolo::Mensaje&)> funcion);
  void alCambiarSesion(std::function<void(uint32_t, uint32_t)> funcion);
  uint32_t sesionLocal() const;
  uint32_t sesionPar() const;
  bool enLinea() const;
  uint8_t pendientes() const;
  const Estadisticas& estadisticas() const;

private:
  struct Pendiente {
    Protocolo::Mensaje mensaje;
    uint32_t enviadoEn;
    uint8_t intentos;
  };

  void recibir(const Protocolo::Mensaje&);
  bool transmitir(Pendiente&);
  void enviarACK(const Protocolo::Mensaje&);
  void iniciarSiguiente();
  void retirarCabeza();
  bool recibida(uint32_t) const;
  void recordar(uint32_t);
  bool retirada(uint32_t) const;
  void retirar(uint32_t);
  void limpiarPendientes();
  EnlaceLocal& enlace_;
  uint32_t idSesion_, siguienteSecuencia_, sesionPar_, secuenciaMayor_, ultimaRecepcion_;
  uint32_t sesionesRetiradas_[4];
  uint8_t cantidadRetiradas_, indiceRetiradas_;
  Pendiente pendiente_[MAXIMO_PENDIENTES];
  uint8_t cabecera_, cantidadPendientes_;
  uint32_t secuenciasRecibidas_[MAXIMO_RECIENTES];
  uint8_t indiceRecibidas_;
  Estadisticas estadisticas_;
  std::function<void(const Protocolo::Mensaje&)> funcionMensaje_;
  std::function<void(uint32_t, uint32_t)> funcionSesion_;
};
