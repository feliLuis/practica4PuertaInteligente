#include "IndicadoresLocales.h"

#include "configuracion.h"
#include <Arduino.h>

namespace {
constexpr uint32_t DURACION_PITIDO_CORTO_MS = 100;
constexpr uint32_t PAUSA_PATRON_MS = 100;
constexpr uint32_t INTERVALO_PARPADEO_MS = 500;

bool vencido(uint32_t ahora, uint32_t plazo) {
  return static_cast<int32_t>(ahora - plazo) >= 0;
}
}

IndicadoresLocales::IndicadoresLocales()
  : estadoCerrojo_(EstadoCerrojo::DESCONOCIDO),
    estadoPuerta_(Protocolo::EstadoPuerta::DESCONOCIDO), ultimoParpadeo_(0),
    proximoPitidoAlerta_(0), finPitidoAlerta_(0), proximoCambioPatron_(0),
    pitidosPendientes_(0), ledPuertaEncendido_(false), alertaActiva_(false),
    pitidoAlertaActivo_(false), patronActivo_(false), pausaPatron_(false),
    buzzerEncendido_(false) {}

void IndicadoresLocales::iniciar() {
  pinMode(Configuracion::PIN_LED_DESBLOQUEADO, OUTPUT);
  pinMode(Configuracion::PIN_LED_PUERTA_ABIERTA, OUTPUT);
  pinMode(Configuracion::PIN_BUZZER, OUTPUT);
  digitalWrite(Configuracion::PIN_LED_DESBLOQUEADO, LOW);
  digitalWrite(Configuracion::PIN_LED_PUERTA_ABIERTA, LOW);
  digitalWrite(Configuracion::PIN_BUZZER, LOW);
  estadoCerrojo_ = EstadoCerrojo::DESCONOCIDO;
  estadoPuerta_ = Protocolo::EstadoPuerta::DESCONOCIDO;
  ultimoParpadeo_ = millis();
  pitidosPendientes_ = 0;
  alertaActiva_ = false;
  pitidoAlertaActivo_ = false;
  patronActivo_ = false;
  pausaPatron_ = false;
  ledPuertaEncendido_ = false;
  buzzerEncendido_ = false;
}

void IndicadoresLocales::actualizarEstado(EstadoCerrojo estadoCerrojo,
                                          Protocolo::EstadoPuerta estadoPuerta) {
  const bool cambioPuerta = estadoPuerta_ != estadoPuerta;
  estadoCerrojo_ = estadoCerrojo;
  estadoPuerta_ = estadoPuerta;

  digitalWrite(Configuracion::PIN_LED_DESBLOQUEADO,
               estadoCerrojo_ == EstadoCerrojo::DESBLOQUEADO ? HIGH : LOW);

  if (estadoPuerta_ == Protocolo::EstadoPuerta::ABIERTA) {
    ledPuertaEncendido_ = true;
    digitalWrite(Configuracion::PIN_LED_PUERTA_ABIERTA, HIGH);
  } else if (estadoPuerta_ == Protocolo::EstadoPuerta::CERRADA) {
    ledPuertaEncendido_ = false;
    digitalWrite(Configuracion::PIN_LED_PUERTA_ABIERTA, LOW);
    detenerAlertaPuertaAbierta();
  } else {
    if (cambioPuerta) {
      ledPuertaEncendido_ = false;
      ultimoParpadeo_ = millis();
      digitalWrite(Configuracion::PIN_LED_PUERTA_ABIERTA, LOW);
    }
    detenerAlertaPuertaAbierta();
  }
}

void IndicadoresLocales::iniciarPatron(uint8_t cantidadPitidos) {
  if (cantidadPitidos == 0) return;
  const uint32_t ahora = millis();
  pitidosPendientes_ = cantidadPitidos;
  patronActivo_ = true;
  pausaPatron_ = false;
  pitidoAlertaActivo_ = false;
  if (alertaActiva_)
    proximoPitidoAlerta_ = ahora + Configuracion::INTERVALO_PITIDO_ALERTA_MS;
  establecerBuzzer(true);
  proximoCambioPatron_ = ahora + DURACION_PITIDO_CORTO_MS;
}

void IndicadoresLocales::patronAutorizado() { iniciarPatron(1); }

void IndicadoresLocales::patronDenegado() { iniciarPatron(3); }

void IndicadoresLocales::iniciarAlertaPuertaAbierta() {
  if (alertaActiva_) return;
  alertaActiva_ = true;
  proximoPitidoAlerta_ = patronActivo_
    ? millis() + Configuracion::INTERVALO_PITIDO_ALERTA_MS : millis();
}

void IndicadoresLocales::detenerAlertaPuertaAbierta() {
  alertaActiva_ = false;
  pitidoAlertaActivo_ = false;
  if (!patronActivo_) establecerBuzzer(false);
}

void IndicadoresLocales::establecerBuzzer(bool encendido) {
  if (buzzerEncendido_ == encendido) return;
  buzzerEncendido_ = encendido;
  digitalWrite(Configuracion::PIN_BUZZER, encendido ? HIGH : LOW);
}

void IndicadoresLocales::actualizarParpadeo(uint32_t ahora) {
  if (estadoPuerta_ == Protocolo::EstadoPuerta::ABIERTA ||
      estadoPuerta_ == Protocolo::EstadoPuerta::CERRADA) return;
  const uint32_t transcurrido = ahora - ultimoParpadeo_;
  if (transcurrido < INTERVALO_PARPADEO_MS) return;
  const uint32_t cambios = transcurrido / INTERVALO_PARPADEO_MS;
  if ((cambios & 1U) != 0) {
    ledPuertaEncendido_ = !ledPuertaEncendido_;
    digitalWrite(Configuracion::PIN_LED_PUERTA_ABIERTA,
                 ledPuertaEncendido_ ? HIGH : LOW);
  }
  ultimoParpadeo_ += cambios * INTERVALO_PARPADEO_MS;
}

void IndicadoresLocales::actualizarPatron(uint32_t ahora) {
  if (!vencido(ahora, proximoCambioPatron_)) return;
  if (!pausaPatron_) {
    establecerBuzzer(false);
    --pitidosPendientes_;
    if (pitidosPendientes_ == 0) {
      patronActivo_ = false;
      return;
    }
    pausaPatron_ = true;
    proximoCambioPatron_ = ahora + PAUSA_PATRON_MS;
    return;
  }
  pausaPatron_ = false;
  establecerBuzzer(true);
  proximoCambioPatron_ = ahora + DURACION_PITIDO_CORTO_MS;
}

void IndicadoresLocales::actualizarAlerta(uint32_t ahora) {
  if (!alertaActiva_) return;
  if (pitidoAlertaActivo_) {
    if (vencido(ahora, finPitidoAlerta_)) {
      pitidoAlertaActivo_ = false;
      establecerBuzzer(false);
    }
    return;
  }
  if (!vencido(ahora, proximoPitidoAlerta_)) return;
  pitidoAlertaActivo_ = true;
  finPitidoAlerta_ = ahora + DURACION_PITIDO_CORTO_MS;
  proximoPitidoAlerta_ = ahora + Configuracion::INTERVALO_PITIDO_ALERTA_MS;
  establecerBuzzer(true);
}

void IndicadoresLocales::actualizar() {
  const uint32_t ahora = millis();
  actualizarParpadeo(ahora);
  if (estadoPuerta_ != Protocolo::EstadoPuerta::ABIERTA && alertaActiva_)
    detenerAlertaPuertaAbierta();
  if (patronActivo_) {
    actualizarPatron(ahora);
    return;
  }
  actualizarAlerta(ahora);
}
