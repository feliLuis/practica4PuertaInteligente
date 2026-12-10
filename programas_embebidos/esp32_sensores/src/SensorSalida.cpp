#include "SensorSalida.h"

#include "configuracion.h"
#include <Arduino.h>

SensorSalida::SensorSalida(LectorDistancia lectorDistancia, SolicitarSalida solicitarSalida)
    : lectorDistancia_(lectorDistancia), solicitarSalida_(solicitarSalida), ultimaMedicion_(0),
      presenciaDesde_(0), ultimoDisparo_(0), medicionesSinEco_(0), medicionIniciada_(false),
      presenciaActiva_(false), solicitudDisparada_(false), retiradaObservada_(false) {}

void SensorSalida::iniciar() {
  ultimaMedicion_ = millis() - Configuracion::INTERVALO_MEDICION_SALIDA_MS;
  presenciaDesde_ = 0;
  ultimoDisparo_ = 0;
  medicionesSinEco_ = 0;
  medicionIniciada_ = true;
  presenciaActiva_ = false;
  solicitudDisparada_ = false;
  retiradaObservada_ = false;
}

bool SensorSalida::distanciaValida(uint16_t distanciaCm) const {
  return distanciaCm >= Configuracion::DISTANCIA_MINIMA_SALIDA_CM &&
         distanciaCm <= Configuracion::DISTANCIA_MAXIMA_SALIDA_CM;
}

void SensorSalida::observarRetirada(uint32_t ahora) {
  if (retiradaObservada_ &&
      static_cast<uint32_t>(ahora - ultimoDisparo_) >= Configuracion::PAUSA_SALIDA_MS) {
    solicitudDisparada_ = false;
    retiradaObservada_ = false;
  }
}

void SensorSalida::actualizar() {
  if (!medicionIniciada_)
    iniciar();

  const uint32_t ahora = millis();
  if (static_cast<uint32_t>(ahora - ultimaMedicion_) <
      Configuracion::INTERVALO_MEDICION_SALIDA_MS)
    return;
  ultimaMedicion_ = ahora;

  const uint16_t distanciaCm = lectorDistancia_ ? lectorDistancia_() : 0;
  if (distanciaCm == 0) {
    presenciaActiva_ = false;
    if (solicitudDisparada_) {
      if (medicionesSinEco_ < Configuracion::MEDICIONES_SIN_ECO_PARA_RETIRO)
        ++medicionesSinEco_;
      if (medicionesSinEco_ >= Configuracion::MEDICIONES_SIN_ECO_PARA_RETIRO) {
        retiradaObservada_ = true;
        observarRetirada(ahora);
      }
    }
    return;
  }

  if (!distanciaValida(distanciaCm)) {
    presenciaActiva_ = false;
    medicionesSinEco_ = 0;
    return;
  }

  if (solicitudDisparada_) {
    medicionesSinEco_ = 0;
    if (distanciaCm >= Configuracion::DISTANCIA_RETIRO_SALIDA_CM)
      retiradaObservada_ = true;
    else
      retiradaObservada_ = false;
    observarRetirada(ahora);
    return;
  }

  if (distanciaCm >= Configuracion::DISTANCIA_SALIDA_CM) {
    presenciaActiva_ = false;
    return;
  }

  if (!presenciaActiva_) {
    presenciaDesde_ = ahora;
    presenciaActiva_ = true;
    return;
  }

  if (static_cast<uint32_t>(ahora - presenciaDesde_) <
      Configuracion::TIEMPO_PRESENCIA_SALIDA_MS)
    return;

  if (solicitarSalida_ && solicitarSalida_()) {
    ultimoDisparo_ = ahora;
    solicitudDisparada_ = true;
    retiradaObservada_ = false;
    medicionesSinEco_ = 0;
    presenciaActiva_ = false;
  }
}
