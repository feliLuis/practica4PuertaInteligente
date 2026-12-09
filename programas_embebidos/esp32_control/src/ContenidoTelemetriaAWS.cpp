#include "ContenidoTelemetriaAWS.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
const char* nombrePuerta(Protocolo::EstadoPuerta estado) {
  switch (estado) {
    case Protocolo::EstadoPuerta::ABIERTA: return "abierta";
    case Protocolo::EstadoPuerta::CERRADA: return "cerrada";
    default: return "desconocido";
  }
}

const char* nombreCerrojo(EstadoCerrojo estado) {
  switch (estado) {
    case EstadoCerrojo::BLOQUEADO: return "bloqueado";
    case EstadoCerrojo::DESBLOQUEADO: return "desbloqueado";
    default: return "desconocido";
  }
}

const char* nombreModo(ModoOperacion valor) {
  switch (valor) {
    case ModoOperacion::MANUAL: return "manual";
    case ModoOperacion::AUTOMATICO: return "automatico";
    case ModoOperacion::BLOQUEADO: return "bloqueado";
  }
  return nullptr;
}

const char* nombreEvento(const Evento& valor) {
  switch (valor.tipo) {
    case TipoEvento::ACCESO: return "acceso";
    case TipoEvento::DESBLOQUEO:
      return valor.resultado == ResultadoEvento::EJECUTADO && valor.estadoCerrojo == EstadoCerrojo::DESBLOQUEADO ?
        "desbloqueo" : "solicitud";
    case TipoEvento::BLOQUEO:
      return valor.resultado == ResultadoEvento::EJECUTADO && valor.estadoCerrojo == EstadoCerrojo::BLOQUEADO ?
        "bloqueo" : "solicitud";
    case TipoEvento::PUERTA: return "puerta";
    case TipoEvento::SENSOR: return "sensor";
    case TipoEvento::MODO: return "modo";
    case TipoEvento::AUTOCIERRE: return "autocierre";
    case TipoEvento::SOLICITUD: return "solicitud";
  }
  return nullptr;
}

const char* nombreOrigen(Origen valor) {
  switch (valor) {
    case Origen::RFID: return "rfid";
    case Origen::VOZ: return "voz";
    case Origen::BORDE: return "borde";
    case Origen::NUBE: return "nube";
    default: return nullptr;
  }
}

bool cabe(int longitud, size_t capacidad) {
  return longitud > 0 && static_cast<size_t>(longitud) < capacidad;
}
}

namespace ContenidoAWS {
bool mismoEstado(const Instantanea& izquierda, const Instantanea& derecha) {
  const auto& a = izquierda.bancoRFID;
  const auto& b = derecha.bancoRFID;
  return izquierda.estadoPuerta == derecha.estadoPuerta && izquierda.estadoCerrojo == derecha.estadoCerrojo && izquierda.modoOperacion == derecha.modoOperacion &&
         izquierda.segundosAutocierre == derecha.segundosAutocierre &&
         a.activo == b.activo && a.alias == b.alias && a.autorizada == b.autorizada &&
          a.posicionOrdenadaSG90 == b.posicionOrdenadaSG90 && a.marcaTiempo == b.marcaTiempo &&
           a.marcaTiempoServo == b.marcaTiempoServo;
}

int64_t reconstruirMarca(int64_t marcaUTC, uint32_t capturadaMs, uint32_t ahoraMs, int64_t utcMs) {
  if (marcaUTC > 0) return marcaUTC;
  if (utcMs <= 0) return 0;
  const uint32_t transcurridoMs = ahoraMs - capturadaMs;
  if (transcurridoMs > utcMs) return 0;
  const int64_t reconstruida = utcMs - static_cast<int64_t>(transcurridoMs);
  return reconstruida >= 1704067200000LL ? reconstruida : 0;
}

bool evento(char* salida, size_t capacidad, const Evento& valor, uint32_t segundosAutocierre,
           const char* idEvento, bool diferido) {
  const char* origen = nombreOrigen(valor.origen);
  const char* tipo = nombreEvento(valor);
  const char* modoOperacion = nombreModo(valor.modoOperacion);
  if (valor.simulado || !origen || !tipo || !modoOperacion || segundosAutocierre < 5 || segundosAutocierre > 120)
    return false;
  // Los motivos son codigos ASCII del controlador, no texto recibido del exterior.
  for (const char* caracter = valor.motivo; *caracter; ++caracter)
    if (!(*caracter >= 'a' && *caracter <= 'z') && !(*caracter >= '0' && *caracter <= '9') && *caracter != '_') return false;
  const char* identidad = "";
#ifdef DEMO_INTEGRAL
  if (valor.origen == Origen::RFID && (valor.tipo == TipoEvento::ACCESO
#ifdef SG90_BANCO
                                     || valor.tipo == TipoEvento::SOLICITUD
#endif
                                     )) {
    if (strncmp(valor.idCredencial, "tarjeta-1", sizeof(valor.idCredencial)) == 0)
      identidad = ",\"idCredencial\":\"tarjeta-1\"";
    else if (strncmp(valor.idCredencial, "tarjeta-2", sizeof(valor.idCredencial)) == 0)
      identidad = ",\"idCredencial\":\"tarjeta-2\"";
#ifdef SG90_BANCO
    else if (strncmp(valor.idCredencial, "desconocida", sizeof(valor.idCredencial)) == 0)
      identidad = ",\"idCredencial\":\"desconocida\"";
#endif
  }
#endif
  return cabe(snprintf(salida, capacidad, "{\"idEvento\":\"%s\",\"marcaTiempo\":%" PRId64 ",\"tipoEvento\":\"%s\",\"origen\":\"%s\","
    "\"resultado\":\"%s\",\"estadoPuerta\":\"%s\",\"estadoCerrojo\":\"%s\",\"modoOperacion\":\"%s\","
    "\"segundosAutocierre\":%" PRIu32 ",\"sensoresDisponibles\":%s,\"motivo\":\"%s\",\"secuencia\":%" PRIu32 ",\"diferido\":%s%s}",
    idEvento, static_cast<int64_t>(strtoll(idEvento, nullptr, 10)), tipo, origen, valor.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado",
    nombrePuerta(valor.estadoPuerta), nombreCerrojo(valor.estadoCerrojo), modoOperacion, segundosAutocierre,
    valor.estadoPuerta != Protocolo::EstadoPuerta::DESCONOCIDO ? "true" : "false", valor.motivo,
    valor.secuencia, diferido ? "true" : "false", identidad), capacidad);
}

bool lectura(char* salida, size_t capacidad, const Instantanea& instantanea, const char* idEvento) {
  const char* modo = nombreModo(instantanea.modoOperacion);
  if (!modo || instantanea.segundosAutocierre < 5 || instantanea.segundosAutocierre > 120) return false;
#ifdef DIAGNOSTICO_AWS
  const char* motivo = "diagnostico_aws";
#else
  const char* motivo = "lectura_periodica";
#endif
  return cabe(snprintf(salida, capacidad, "{\"idEvento\":\"%s\",\"marcaTiempo\":%" PRId64 ",\"tipoEvento\":\"lectura\","
    "\"origen\":\"borde\",\"resultado\":\"ejecutado\",\"estadoPuerta\":\"%s\","
    "\"estadoCerrojo\":\"%s\",\"modoOperacion\":\"%s\",\"segundosAutocierre\":%" PRIu32 ","
    "\"sensoresDisponibles\":%s,\"motivo\":\"%s\"}",
    idEvento, static_cast<int64_t>(strtoll(idEvento, nullptr, 10)), nombrePuerta(instantanea.estadoPuerta),
    nombreCerrojo(instantanea.estadoCerrojo), modo, instantanea.segundosAutocierre,
    instantanea.estadoPuerta != Protocolo::EstadoPuerta::DESCONOCIDO ? "true" : "false", motivo), capacidad);
}

bool estadoReportado(char* salida, size_t capacidad, const Instantanea& instantanea, int64_t marcaTiempoMs) {
  const char* modoOperacion = nombreModo(instantanea.modoOperacion);
  if (!modoOperacion || instantanea.segundosAutocierre < 5 || instantanea.segundosAutocierre > 120) return false;
  char banco[320] = "";
  const auto& rfid = instantanea.bancoRFID;
  if (rfid.activo) {
    const char* alias = "null";
    switch (rfid.alias) {
      case AliasBanco::TARJETA_1: alias = "\"tarjeta-1\""; break;
      case AliasBanco::TARJETA_2: alias = "\"tarjeta-2\""; break;
      case AliasBanco::DESCONOCIDA: alias = "\"desconocida\""; break;
      case AliasBanco::SIN_LECTURA: break;
    }
    const char* resultado = rfid.alias == AliasBanco::SIN_LECTURA ? "sin_lectura" :
                            rfid.autorizada ? "autorizada" : "rechazada";
    char fecha[24] = "null";
    if (rfid.marcaTiempo > 0) snprintf(fecha, sizeof(fecha), "%" PRId64, rfid.marcaTiempo);
    char fechaServo[24] = "null";
    if (rfid.marcaTiempoServo > 0) snprintf(fechaServo, sizeof(fechaServo), "%" PRId64, rfid.marcaTiempoServo);
    char posicion[8] = "null";
    if (rfid.posicionOrdenadaSG90 >= 0)
      snprintf(posicion, sizeof(posicion), "%d", rfid.posicionOrdenadaSG90);
    if (!cabe(snprintf(banco, sizeof(banco),
        ",\"bancoRFID\":{\"activo\":true,\"ultimoAlias\":%s,\"resultadoAutorizacion\":\"%s\","
        "\"posicionOrdenadaSG90\":%s,\"posicionMecanicaConfirmada\":false,\"marcaTiempo\":%s,"
        "\"marcaTiempoServo\":%s}",
        alias, resultado, posicion, fecha, fechaServo), sizeof(banco))) return false;
  }
  return cabe(snprintf(salida, capacidad, "{\"state\":{\"reported\":{\"estadoPuerta\":\"%s\","
    "\"estadoCerrojo\":\"%s\",\"modoOperacion\":\"%s\",\"segundosAutocierre\":%" PRIu32 ","
    "\"sensoresDisponibles\":%s,\"marcaTiempo\":%" PRId64 "%s}}}", nombrePuerta(instantanea.estadoPuerta), nombreCerrojo(instantanea.estadoCerrojo),
    modoOperacion, instantanea.segundosAutocierre,
    instantanea.estadoPuerta != Protocolo::EstadoPuerta::DESCONOCIDO ? "true" : "false", marcaTiempoMs, banco), capacidad);
}
}
