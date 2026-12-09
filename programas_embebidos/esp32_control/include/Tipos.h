#pragma once

#include <stdint.h>
#include <Protocolo.h>

enum class Origen : uint8_t {
  VOZ,
  RFID,
  BORDE,
  NUBE,
  DIAGNOSTICO
};

enum class EstadoCerrojo : uint8_t {
  DESCONOCIDO,
  BLOQUEADO,
  DESBLOQUEADO
};

enum class ModoOperacion : uint8_t {
  MANUAL,
  AUTOMATICO,
  BLOQUEADO
};

enum class Accion : uint8_t {
  BLOQUEAR,
  DESBLOQUEAR
};

enum class TipoEvento : uint8_t {
  ACCESO,
  DESBLOQUEO,
  BLOQUEO,
  PUERTA,
  SENSOR,
  MODO,
  AUTOCIERRE,
  SOLICITUD // Un rechazo, fallo o solicitud que no requiere movimiento.
};

enum class ResultadoEvento : uint8_t {
  EJECUTADO,
  RECHAZADO
};

struct Resultado {
  ResultadoEvento resultado;
  const char* motivo;
};

struct Evento {
  Origen origen;
  TipoEvento tipo;
  ResultadoEvento resultado;
  char motivo[48];
  Protocolo::EstadoPuerta estadoPuerta;
  EstadoCerrojo estadoCerrojo; // Estimado a partir de la orden PWM. La posición física no está verificada.
  ModoOperacion modoOperacion;
  char idCredencial[24]; // Copia propia que nunca contiene el UID.
  uint32_t secuencia; // Local a esta sesión de arranque. No sirve como identificador persistente en AWS.
  bool simulado;
};
