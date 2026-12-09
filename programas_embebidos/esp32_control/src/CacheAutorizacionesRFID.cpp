#include "CacheAutorizacionesRFID.h"

#include "configuracion.h"
#include <stdio.h>
#include <string.h>

CacheAutorizacionesRFID::CacheAutorizacionesRFID() : entradas_{} {}

void CacheAutorizacionesRFID::registrar(const char* alias, uint32_t ahora) {
  if (!alias || !alias[0] || strlen(alias) >= sizeof(entradas_[0].alias)) return;

  uint8_t destino = CAPACIDAD;
  for (uint8_t indice = 0; indice < CAPACIDAD; ++indice) {
    if (entradas_[indice].ocupada && strcmp(entradas_[indice].alias, alias) == 0) {
      destino = indice;
      break;
    }
    if (!entradas_[indice].ocupada && destino == CAPACIDAD) destino = indice;
  }
  if (destino == CAPACIDAD) {
    for (uint8_t indice = 0; indice < CAPACIDAD; ++indice) {
      if (static_cast<uint32_t>(ahora - entradas_[indice].autorizadaEn) >
          Configuracion::VIGENCIA_CACHE_AUTORIZACION_MS) {
        destino = indice;
        break;
      }
    }
  }
  if (destino == CAPACIDAD) {
    const uint32_t edadPrimera = ahora - entradas_[0].autorizadaEn;
    const uint32_t edadSegunda = ahora - entradas_[1].autorizadaEn;
    destino = edadPrimera >= edadSegunda ? 0 : 1;
  }

  snprintf(entradas_[destino].alias, sizeof(entradas_[destino].alias), "%s", alias);
  entradas_[destino].autorizadaEn = ahora;
  entradas_[destino].ocupada = true;
}

bool CacheAutorizacionesRFID::vigente(const char* alias, uint32_t ahora) {
  if (!alias || !alias[0]) return false;
  for (uint8_t indice = 0; indice < CAPACIDAD; ++indice) {
    Entrada& entrada = entradas_[indice];
    if (!entrada.ocupada || strcmp(entrada.alias, alias) != 0) continue;
    if (static_cast<uint32_t>(ahora - entrada.autorizadaEn) <=
        Configuracion::VIGENCIA_CACHE_AUTORIZACION_MS) return true;
    entrada.ocupada = false;
    entrada.alias[0] = '\0';
    return false;
  }
  return false;
}

void CacheAutorizacionesRFID::invalidar(const char* alias) {
  if (!alias || !alias[0]) return;
  for (uint8_t indice = 0; indice < CAPACIDAD; ++indice) {
    Entrada& entrada = entradas_[indice];
    if (!entrada.ocupada || strcmp(entrada.alias, alias) != 0) continue;
    entrada.ocupada = false;
    entrada.alias[0] = '\0';
    return;
  }
}
