#pragma once

#include "Tipos.h"
#include <stdint.h>

class IndicadoresLocales {
public:
  IndicadoresLocales();
  void iniciar();
  void actualizarEstado(EstadoCerrojo estadoCerrojo, Protocolo::EstadoPuerta estadoPuerta);
  void patronAutorizado();
  void patronDenegado();
  void iniciarAlertaPuertaAbierta();
  void detenerAlertaPuertaAbierta();
  void actualizar();

private:
  void iniciarPatron(uint8_t cantidadPitidos);
  void actualizarParpadeo(uint32_t ahora);
  void actualizarPatron(uint32_t ahora);
  void actualizarAlerta(uint32_t ahora);
  void establecerBuzzer(bool encendido);

  EstadoCerrojo estadoCerrojo_;
  Protocolo::EstadoPuerta estadoPuerta_;
  uint32_t ultimoParpadeo_;
  uint32_t proximoPitidoAlerta_;
  uint32_t finPitidoAlerta_;
  uint32_t proximoCambioPatron_;
  uint8_t pitidosPendientes_;
  bool ledPuertaEncendido_;
  bool alertaActiva_;
  bool pitidoAlertaActivo_;
  bool patronActivo_;
  bool pausaPatron_;
  bool buzzerEncendido_;
};
