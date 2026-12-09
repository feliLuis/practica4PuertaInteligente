#include "ServoCerradura.h"

#include "configuracion.h"
#include <Arduino.h>
#include <driver/gpio.h>

ServoCerradura::ServoCerradura(uint8_t pin, uint32_t retardoDesconexionMs)
  : pin_(pin), retardoDesconexionMs_(retardoDesconexionMs), inicializado_(false),
    conectado_(false), ultimoMovimiento_(0) {}

bool ServoCerradura::iniciar() {
  inicializado_ = GPIO_IS_VALID_OUTPUT_GPIO(pin_);
  if (inicializado_) servo_.setPeriodHertz(50);
  return inicializado_;
}

bool ServoCerradura::moverA(int angulo) {
  if (!inicializado_ ||
      (angulo != Configuracion::ANGULO_BLOQUEO && angulo != Configuracion::ANGULO_DESBLOQUEO)) return false;
  if (!servo_.attached()) {
    const int resultado = servo_.attach(pin_);
    // ESP32Servo 0.13.0 devuelve 1 al aceptar attach. Tambien se comprueba attached().
    if (resultado <= 0 || !servo_.attached()) {
      servo_.detach();
      conectado_ = false;
      return false;
    }
  }
  servo_.write(angulo); // La biblioteca no puede confirmar el movimiento físico.
  conectado_ = servo_.attached();
  if (!conectado_) return false;
  ultimoMovimiento_ = millis();
  return true;
}

bool ServoCerradura::bloquear() { return moverA(Configuracion::ANGULO_BLOQUEO); }
bool ServoCerradura::desbloquear() { return moverA(Configuracion::ANGULO_DESBLOQUEO); }

void ServoCerradura::actualizar() {
  if (conectado_ && static_cast<uint32_t>(millis() - ultimoMovimiento_) >= retardoDesconexionMs_) {
    servo_.detach();
    conectado_ = false;
  }
}
