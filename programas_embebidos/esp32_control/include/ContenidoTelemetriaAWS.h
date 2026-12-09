#pragma once

#include "Tipos.h"
#include <stddef.h>

namespace ContenidoAWS {
enum class AliasBanco : uint8_t { SIN_LECTURA, TARJETA_1, TARJETA_2, DESCONOCIDA };

struct BancoRFID {
  bool activo = false;
  AliasBanco alias = AliasBanco::SIN_LECTURA;
  bool autorizada = false;
  int posicionOrdenadaSG90 = -1;
  int64_t marcaTiempo = 0;
  int64_t marcaTiempoServo = 0;
};

struct Instantanea {
  Protocolo::EstadoPuerta estadoPuerta;
  EstadoCerrojo estadoCerrojo;
  ModoOperacion modoOperacion;
  uint32_t segundosAutocierre;
  BancoRFID bancoRFID;

  Instantanea() = default;
  Instantanea(Protocolo::EstadoPuerta puerta, EstadoCerrojo cerrojo, ModoOperacion modo,
             uint32_t segundos, const BancoRFID& banco = {})
      : estadoPuerta(puerta), estadoCerrojo(cerrojo), modoOperacion(modo),
        segundosAutocierre(segundos), bancoRFID(banco) {}
};

bool mismoEstado(const Instantanea& izquierda, const Instantanea& derecha);
int64_t reconstruirMarca(int64_t marcaUTC, uint32_t capturadaMs, uint32_t ahoraMs, int64_t utcMs);
bool evento(char* salida, size_t capacidad, const Evento& valor, uint32_t segundosAutocierre,
           const char* idEvento, bool diferido);
bool lectura(char* salida, size_t capacidad, const Instantanea& instantanea, const char* idEvento);
bool estadoReportado(char* salida, size_t capacidad, const Instantanea& instantanea, int64_t marcaTiempoMs);
}
