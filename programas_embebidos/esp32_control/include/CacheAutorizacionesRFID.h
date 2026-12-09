#pragma once

#include <stdint.h>

class CacheAutorizacionesRFID {
public:
  CacheAutorizacionesRFID();
  void registrar(const char* alias, uint32_t ahora);
  bool vigente(const char* alias, uint32_t ahora);
  void invalidar(const char* alias);

private:
  enum : uint8_t { CAPACIDAD = 2 };
  struct Entrada {
    char alias[16];
    uint32_t autorizadaEn;
    bool ocupada;
  };

  Entrada entradas_[CAPACIDAD];
};
