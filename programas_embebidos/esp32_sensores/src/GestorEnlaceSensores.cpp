#include "GestorEnlaceSensores.h"

GestorEnlaceSensores::GestorEnlaceSensores(CanalConfiable& canal)
    : canal_(canal), estadoPuerta_(Protocolo::EstadoPuerta::DESCONOCIDO) {}

bool GestorEnlaceSensores::iniciar() {
  canal_.alRecibirMensaje([this](const Protocolo::Mensaje& mensajeActual) {
    recibir(mensajeActual);
  });
  return canal_.iniciar();
}

void GestorEnlaceSensores::actualizar() {
  canal_.actualizar();
}

void GestorEnlaceSensores::establecerEstadoPuerta(Protocolo::EstadoPuerta estadoPuerta) {
  estadoPuerta_ = estadoPuerta;
}

bool GestorEnlaceSensores::enviarPuerta(Protocolo::EstadoPuerta estadoPuerta) {
  estadoPuerta_ = estadoPuerta;
  return canal_.enviar(Protocolo::Tipo::ESTADO_REED, estadoPuerta) != 0;
}

bool GestorEnlaceSensores::enviarRFID(const uint8_t* uid, uint8_t cantidad,
                                      Protocolo::EstadoPuerta estadoPuerta) {
  estadoPuerta_ = estadoPuerta;
  return canal_.enviar(Protocolo::Tipo::RFID_PRESENTADO, estadoPuerta, uid, cantidad) != 0;
}

bool GestorEnlaceSensores::enviarLatido(Protocolo::EstadoPuerta estadoPuerta) {
  estadoPuerta_ = estadoPuerta;
  return canal_.enviar(Protocolo::Tipo::LATIDO, estadoPuerta) != 0;
}

bool GestorEnlaceSensores::enviarSolicitudSalida() {
  return canal_.enviar(Protocolo::Tipo::SOLICITUD_SALIDA) != 0;
}

void GestorEnlaceSensores::recibir(const Protocolo::Mensaje& mensajeActual) {
  if (mensajeActual.tipo == Protocolo::Tipo::SOLICITUD_ESTADO)
    canal_.enviar(Protocolo::Tipo::RESPUESTA_ESTADO, estadoPuerta_, nullptr, 0,
                  mensajeActual.idSesion, mensajeActual.secuencia);
}
