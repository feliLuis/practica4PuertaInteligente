#pragma once

#include "Protocolo.h"

#include <functional>

class EnlaceLocal {
public:
  virtual ~EnlaceLocal() = default;
  virtual bool iniciar() = 0;
  virtual bool enviar(const Protocolo::Mensaje& mensaje) = 0;
  virtual void alRecibir(std::function<void(const Protocolo::Mensaje&)> funcionNotificacion) = 0;
  virtual void actualizar() {}
  virtual bool listo() const { return true; }
};
