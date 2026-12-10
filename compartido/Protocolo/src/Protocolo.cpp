#include "Protocolo.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace Protocolo {
static void escribir32(uint8_t* salidaDatos, uint32_t valorActual) {
  salidaDatos[0] = valorActual;
  salidaDatos[1] = valorActual >> 8;
  salidaDatos[2] = valorActual >> 16;
  salidaDatos[3] = valorActual >> 24;
}

static uint32_t leer32(const uint8_t* entradaBytes) {
  return uint32_t(entradaBytes[0]) | (uint32_t(entradaBytes[1]) << 8) |
         (uint32_t(entradaBytes[2]) << 16) | (uint32_t(entradaBytes[3]) << 24);
}

const char* nombre(EstadoPuerta estadoEvaluado) {
  switch (estadoEvaluado) {
  case EstadoPuerta::ABIERTA:
    return "abierta";
  case EstadoPuerta::CERRADA:
    return "cerrada";
  default:
    return "desconocido";
  }
}

const char* nombre(Tipo tipoMensaje) {
  switch (tipoMensaje) {
  case Tipo::ESTADO_REED:
    return "estado_reed";
  case Tipo::RFID_PRESENTADO:
    return "rfid_presentado";
  case Tipo::LATIDO:
    return "latido";
  case Tipo::ACK:
    return "ack";
  case Tipo::SOLICITUD_ESTADO:
    return "solicitud_estado";
  case Tipo::RESPUESTA_ESTADO:
    return "respuesta_estado";
  case Tipo::SOLICITUD_SALIDA:
    return "solicitud_salida";
  default:
    return "desconocido";
  }
}

const char* nombre(ErrorValidacion errorValidacion) {
  switch (errorValidacion) {
  case ErrorValidacion::NINGUNO:
    return "ninguno";
  case ErrorValidacion::TAMANO:
    return "tamano";
  case ErrorValidacion::VERSION:
    return "version";
  case ErrorValidacion::TIPO:
    return "tipo";
  case ErrorValidacion::SESION:
    return "sesion";
  case ErrorValidacion::SECUENCIA:
    return "secuencia";
  case ErrorValidacion::ESTADO_PUERTA:
    return "estado_puerta";
  case ErrorValidacion::LONGITUD_UID:
    return "longitud_uid";
  default:
    return "contenido";
  }
}

bool longitudUIDValida(uint8_t cantidad) {
  return cantidad == 4 || cantidad == 7 || cantidad == 10;
}

bool macUnicastValida(const uint8_t* direccionMac) {
  if (!direccionMac || (direccionMac[0] & 1))
    return false;
  uint8_t alguno = 0;
  for (uint8_t indice = 0; indice < 6; ++indice)
    alguno |= direccionMac[indice];
  return alguno != 0;
}

bool origenAutorizado(const uint8_t* esperado, const uint8_t* recibidos) {
  return macUnicastValida(esperado) && recibidos && memcmp(esperado, recibidos, 6) == 0;
}

ErrorValidacion validar(const Mensaje& mensaje) {
  if (mensaje.version != VERSION)
    return ErrorValidacion::VERSION;
  if (mensaje.tipo < Tipo::ESTADO_REED || mensaje.tipo > Tipo::SOLICITUD_SALIDA)
    return ErrorValidacion::TIPO;
  if (!mensaje.idSesion)
    return ErrorValidacion::SESION;
  if (!mensaje.secuencia)
    return ErrorValidacion::SECUENCIA;
  if (mensaje.estadoPuerta > EstadoPuerta::CERRADA)
    return ErrorValidacion::ESTADO_PUERTA;
  if (mensaje.longitudUID > LONGITUD_UID_MAXIMA)
    return ErrorValidacion::LONGITUD_UID;
  for (uint8_t indice = mensaje.longitudUID; indice < LONGITUD_UID_MAXIMA; ++indice)
    if (mensaje.uid[indice])
      return ErrorValidacion::CONTENIDO;
  const bool tieneCorrelacion = mensaje.sesionCorrelacionada && mensaje.secuenciaCorrelacionada;
  switch (mensaje.tipo) {
  case Tipo::RFID_PRESENTADO:
    if (!longitudUIDValida(mensaje.longitudUID) || mensaje.sesionCorrelacionada ||
        mensaje.secuenciaCorrelacionada)
      return ErrorValidacion::CONTENIDO;
    break;
  case Tipo::ACK:
    if (mensaje.longitudUID || !tieneCorrelacion ||
        mensaje.estadoPuerta != EstadoPuerta::DESCONOCIDO)
      return ErrorValidacion::CONTENIDO;
    break;
  case Tipo::RESPUESTA_ESTADO:
    if (mensaje.longitudUID || !tieneCorrelacion)
      return ErrorValidacion::CONTENIDO;
    break;
  case Tipo::ESTADO_REED:
    if (mensaje.estadoPuerta == EstadoPuerta::DESCONOCIDO || mensaje.longitudUID ||
        mensaje.sesionCorrelacionada || mensaje.secuenciaCorrelacionada)
      return ErrorValidacion::CONTENIDO;
    break;
  case Tipo::LATIDO:
    if (mensaje.longitudUID || mensaje.sesionCorrelacionada || mensaje.secuenciaCorrelacionada)
      return ErrorValidacion::CONTENIDO;
    break;
  case Tipo::SOLICITUD_ESTADO:
    if (mensaje.longitudUID || mensaje.sesionCorrelacionada || mensaje.secuenciaCorrelacionada ||
        mensaje.estadoPuerta != EstadoPuerta::DESCONOCIDO)
      return ErrorValidacion::CONTENIDO;
    break;
  case Tipo::SOLICITUD_SALIDA:
    if (mensaje.longitudUID || mensaje.sesionCorrelacionada || mensaje.secuenciaCorrelacionada ||
        mensaje.estadoPuerta != EstadoPuerta::DESCONOCIDO)
      return ErrorValidacion::CONTENIDO;
    break;
  }
  return ErrorValidacion::NINGUNO;
}

bool codificar(const Mensaje& mensaje, uint8_t* salidaDatos, size_t capacidad) {
  if (!salidaDatos || capacidad < TAMANO_TRAMA || validar(mensaje) != ErrorValidacion::NINGUNO)
    return false;
  memset(salidaDatos, 0, TAMANO_TRAMA);
  salidaDatos[0] = mensaje.version;
  salidaDatos[1] = uint8_t(mensaje.tipo);
  escribir32(salidaDatos + 2, mensaje.idSesion);
  escribir32(salidaDatos + 6, mensaje.secuencia);
  salidaDatos[10] = uint8_t(mensaje.estadoPuerta);
  salidaDatos[11] = mensaje.longitudUID;
  memcpy(salidaDatos + 12, mensaje.uid, LONGITUD_UID_MAXIMA);
  escribir32(salidaDatos + 22, mensaje.sesionCorrelacionada);
  escribir32(salidaDatos + 26, mensaje.secuenciaCorrelacionada);
  escribir32(salidaDatos + 30, mensaje.tiempoActivoMs);
  return true;
}

ErrorValidacion decodificar(const uint8_t* datos, size_t cantidad, Mensaje& mensaje) {
  memset(&mensaje, 0, sizeof(mensaje));
  if (!datos || cantidad != TAMANO_TRAMA)
    return ErrorValidacion::TAMANO;
  mensaje.version = datos[0];
  mensaje.tipo = Tipo(datos[1]);
  mensaje.idSesion = leer32(datos + 2);
  mensaje.secuencia = leer32(datos + 6);
  mensaje.estadoPuerta = EstadoPuerta(datos[10]);
  mensaje.longitudUID = datos[11];
  memcpy(mensaje.uid, datos + 12, LONGITUD_UID_MAXIMA);
  mensaje.sesionCorrelacionada = leer32(datos + 22);
  mensaje.secuenciaCorrelacionada = leer32(datos + 26);
  mensaje.tiempoActivoMs = leer32(datos + 30);
  return validar(mensaje);
}

bool uidAHexadecimal(const uint8_t* uidDatos, uint8_t cantidad, char* salidaDatos,
                     size_t capacidad) {
  if (!uidDatos || !salidaDatos || cantidad > LONGITUD_UID_MAXIMA ||
      capacidad < size_t(cantidad * 2 + 1))
    return false;
  for (uint8_t indice = 0; indice < cantidad; ++indice)
    snprintf(salidaDatos + indice * 2, 3, "%02X", uidDatos[indice]);
  salidaDatos[cantidad * 2] = '\0';
  return true;
}

static int valorHexadecimal(char caracter) {
  if (caracter >= '0' && caracter <= '9')
    return caracter - '0';
  caracter = char(toupper(static_cast<unsigned char>(caracter)));
  return caracter >= 'A' && caracter <= 'F' ? caracter - 'A' + 10 : -1;
}

bool hexadecimalAUID(const char* texto, uint8_t* uid, uint8_t capacidad, uint8_t& longitud) {
  longitud = 0;
  if (!texto || !uid)
    return false;
  char caracteresHexadecimales[32];
  size_t cantidadCaracteres = 0;
  for (const char* elementoActual = texto; *elementoActual; ++elementoActual) {
    if (isspace(static_cast<unsigned char>(*elementoActual)))
      continue;
    if (cantidadCaracteres >= sizeof(caracteresHexadecimales) - 1)
      return false;
    caracteresHexadecimales[cantidadCaracteres++] = *elementoActual;
  }
  if (!cantidadCaracteres || (cantidadCaracteres & 1))
    return false;
  uint8_t cantidadBytes = uint8_t(cantidadCaracteres / 2);
  if (cantidadBytes > capacidad)
    return false;
  for (uint8_t indice = 0; indice < cantidadBytes; ++indice) {
    int digitoAlto = valorHexadecimal(caracteresHexadecimales[indice * 2]),
        digitoBajo = valorHexadecimal(caracteresHexadecimales[indice * 2 + 1]);
    if (digitoAlto < 0 || digitoBajo < 0)
      return false;
    uid[indice] = uint8_t((digitoAlto << 4) | digitoBajo);
  }
  longitud = cantidadBytes;
  return true;
}
}
