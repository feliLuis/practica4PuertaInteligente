#pragma once

#include <stdint.h>
#include <functional>

class SensorSalida {
public:
  using LectorDistancia = std::function<uint16_t()>;
  using SolicitarSalida = std::function<bool()>;

  SensorSalida(LectorDistancia lectorDistancia, SolicitarSalida solicitarSalida);
  void iniciar();
  void actualizar();

private:
  void observarRetirada(uint32_t ahora);
  bool distanciaValida(uint16_t distanciaCm) const;

  LectorDistancia lectorDistancia_;
  SolicitarSalida solicitarSalida_;
  uint32_t ultimaMedicion_;
  uint32_t presenciaDesde_;
  uint32_t ultimoDisparo_;
  uint8_t medicionesSinEco_;
  bool medicionIniciada_;
  bool presenciaActiva_;
  bool solicitudDisparada_;
  bool retiradaObservada_;
};
