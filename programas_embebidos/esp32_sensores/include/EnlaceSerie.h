#pragma once

#include "EnlaceLocal.h"

class EnlaceSerie : public EnlaceLocal {
public:
  bool iniciar() override;
  bool enviar(const Protocolo::Mensaje& mensaje) override;
  void alRecibir(std::function<void(const Protocolo::Mensaje&)> funcionNotificacion) override;

private:
  std::function<void(const Protocolo::Mensaje&)> funcionNotificacion_;
};
