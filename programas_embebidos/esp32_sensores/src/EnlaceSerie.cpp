#include "RegistroSerie.h"
#include "EnlaceSerie.h"

#include "configuracion.h"
#include <Arduino.h>
#include <stdio.h>

bool EnlaceSerie::iniciar() {
  return true;
}

void EnlaceSerie::alRecibir(std::function<void(const Protocolo::Mensaje&)> funcionNotificacion) {
  funcionNotificacion_ = funcionNotificacion;
}

bool EnlaceSerie::enviar(const Protocolo::Mensaje& mensaje) {
  char uid[21] = "-";
  if (mensaje.longitudUID > sizeof(mensaje.uid)) return false;
  if (mensaje.longitudUID > 0) {
    if (Configuracion::MOSTRAR_UID_COMPLETO) {
      if (!Protocolo::uidAHexadecimal(mensaje.uid, mensaje.longitudUID, uid, sizeof(uid))) return false;
    } else {
      snprintf(uid, sizeof(uid), "oculto");
    }
  }
  registrarSerie("[COMUNICACION] Simulacion sin enlace: secuencia=%lu tipo=%s estadoPuerta=%s uid=%s\n",
    static_cast<unsigned long>(mensaje.secuencia),
    Protocolo::nombre(mensaje.tipo),
    Protocolo::nombre(mensaje.estadoPuerta),
    uid);
  return true;
}
