#include "SensorPuerta.h"

#include <Arduino.h>

SensorPuerta::SensorPuerta()
  : estable_(Protocolo::EstadoPuerta::DESCONOCIDO),
    candidato_(Protocolo::EstadoPuerta::DESCONOCIDO),
    estableDesde_(0) {}

void SensorPuerta::iniciar() {
  pinMode(Configuracion::PIN_REED, INPUT_PULLUP);
  const bool reedCerrado = (digitalRead(Configuracion::PIN_REED) == LOW);
  estable_ = Protocolo::EstadoPuerta::DESCONOCIDO;
  candidato_ = Configuracion::REED_CERRADO_ES_BAJO
    ? (reedCerrado ? Protocolo::EstadoPuerta::CERRADA : Protocolo::EstadoPuerta::ABIERTA)
    : (reedCerrado ? Protocolo::EstadoPuerta::ABIERTA : Protocolo::EstadoPuerta::CERRADA);
  estableDesde_ = millis();
}

bool SensorPuerta::actualizar() {
  const bool reedCerrado = (digitalRead(Configuracion::PIN_REED) == LOW);
  const Protocolo::EstadoPuerta lectura = Configuracion::REED_CERRADO_ES_BAJO
    ? (reedCerrado ? Protocolo::EstadoPuerta::CERRADA : Protocolo::EstadoPuerta::ABIERTA)
    : (reedCerrado ? Protocolo::EstadoPuerta::ABIERTA : Protocolo::EstadoPuerta::CERRADA);

  const uint32_t ahora = millis();
  if (lectura != candidato_) {
    candidato_ = lectura;
    estableDesde_ = ahora;
  }

  if (candidato_ != estable_ && static_cast<uint32_t>(ahora - estableDesde_) >= Configuracion::ANTIRREBOTE_MS) {
    estable_ = candidato_;
    return true;
  }
  return false;
}

Protocolo::EstadoPuerta SensorPuerta::estado() const {
  return estable_;
}
