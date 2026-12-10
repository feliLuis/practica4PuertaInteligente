#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Protocolo {
constexpr uint8_t VERSION = 2;
constexpr uint8_t LONGITUD_UID_MAXIMA = 10;
constexpr size_t TAMANO_TRAMA = 34;
enum class Tipo : uint8_t {
  ESTADO_REED = 1,
  RFID_PRESENTADO = 2,
  LATIDO = 3,
  ACK = 4,
  SOLICITUD_ESTADO = 5,
  RESPUESTA_ESTADO = 6,
  SOLICITUD_SALIDA = 7
};
enum class EstadoPuerta : uint8_t { DESCONOCIDO = 0, ABIERTA = 1, CERRADA = 2 };

struct Mensaje {
  // Secuencia del emisor, compartida con ACK: puede tener huecos. No es una fecha.
  // La entrega de datos confiables se serializa; no aplicar lecturas fuera de orden.
  uint8_t version;
  Tipo tipo;
  uint32_t idSesion;
  uint32_t secuencia;
  EstadoPuerta estadoPuerta;
  uint8_t longitudUID;
  uint8_t uid[LONGITUD_UID_MAXIMA];
  uint32_t sesionCorrelacionada;
  uint32_t secuenciaCorrelacionada;
  uint32_t tiempoActivoMs;
};
enum class ErrorValidacion : uint8_t {
  NINGUNO,
  TAMANO,
  VERSION,
  TIPO,
  SESION,
  SECUENCIA,
  ESTADO_PUERTA,
  LONGITUD_UID,
  CONTENIDO
};
const char* nombre(EstadoPuerta estado);
const char* nombre(Tipo tipo);
const char* nombre(ErrorValidacion error);
bool longitudUIDValida(uint8_t longitud);
bool macUnicastValida(const uint8_t* mac);
bool origenAutorizado(const uint8_t* esperado, const uint8_t* recibidos);
ErrorValidacion validar(const Mensaje& mensaje);
bool codificar(const Mensaje& mensaje, uint8_t* salida, size_t capacidad);
ErrorValidacion decodificar(const uint8_t* datos, size_t longitud, Mensaje& mensaje);
bool uidAHexadecimal(const uint8_t* uid, uint8_t longitud, char* salida, size_t capacidad);
bool hexadecimalAUID(const char* texto, uint8_t* uid, uint8_t capacidad, uint8_t& longitud);
}
