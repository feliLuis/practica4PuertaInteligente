#pragma once

#include "configuracion.h"
#include <Protocolo.h>
#include <stdint.h>

class SensorPuerta {
public:
  SensorPuerta();
  void iniciar();
  bool actualizar();
  Protocolo::EstadoPuerta estado() const;

private:
  Protocolo::EstadoPuerta estable_;
  Protocolo::EstadoPuerta candidato_;
  uint32_t estableDesde_;
};
