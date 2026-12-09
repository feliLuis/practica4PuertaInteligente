#pragma once

#include "Tipos.h"
#include <stdint.h>

class ListaCredenciales {
public:
  ListaCredenciales();
  bool agregar(const uint8_t* uid, uint8_t longitud, Accion accion, const char* idCredencial);
  bool buscar(const uint8_t* uid, uint8_t longitud, Accion& accion,
            const char*& idCredencial) const;

private:
  struct Credencial {
    uint8_t uid[10];
    uint8_t longitud;
    Accion accion;
    char idCredencial[24];
  };
  static constexpr uint8_t MAXIMO_CREDENCIALES = 8;
  Credencial credenciales_[MAXIMO_CREDENCIALES];
  uint8_t cantidad_;
  static bool coincide(const Credencial& credencial, const uint8_t* uid, uint8_t longitud);
};
