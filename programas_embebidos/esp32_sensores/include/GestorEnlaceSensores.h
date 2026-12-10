#pragma once
#include "CanalConfiable.h"

class GestorEnlaceSensores {
public:
  explicit GestorEnlaceSensores(CanalConfiable& canal);
  bool iniciar();
  void actualizar();
  bool enviarPuerta(Protocolo::EstadoPuerta estado);
  bool enviarRFID(const uint8_t* uid, uint8_t longitud, Protocolo::EstadoPuerta estado);
  bool enviarLatido(Protocolo::EstadoPuerta estado);
  bool enviarSolicitudSalida();
  void establecerEstadoPuerta(Protocolo::EstadoPuerta estado);

private:
  void recibir(const Protocolo::Mensaje& mensaje);
  CanalConfiable& canal_;
  Protocolo::EstadoPuerta estadoPuerta_;
};
