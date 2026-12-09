#pragma once

#include <stdint.h>
#include <ESP32Servo.h>

class ServoCerradura {
public:
  ServoCerradura(uint8_t pin, uint32_t retardoDesconexionMs);
  bool iniciar(); // Configura el servo sin conectar PWM ni moverlo.
  bool bloquear();
  bool desbloquear();
  bool moverA(int angulo); // Acepta solo las posiciones configuradas. Devuelve true cuando se emite la orden.
  void actualizar();

private:
  Servo servo_;
  uint8_t pin_;
  uint32_t retardoDesconexionMs_;
  bool inicializado_;
  bool conectado_;
  uint32_t ultimoMovimiento_;
};
