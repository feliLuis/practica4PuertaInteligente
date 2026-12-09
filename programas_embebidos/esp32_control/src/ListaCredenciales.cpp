#include "ListaCredenciales.h"

#include <string.h>

ListaCredenciales::ListaCredenciales() : credenciales_{}, cantidad_(0) {}

bool ListaCredenciales::coincide(const Credencial& credencial, const uint8_t* uid, uint8_t longitud) {
  return credencial.longitud == longitud && memcmp(credencial.uid, uid, longitud) == 0;
}

bool ListaCredenciales::agregar(const uint8_t* uid, uint8_t longitud, Accion accion,
                         const char* idCredencial) {
  // Las credenciales RFID solo autorizan acciones de desbloqueo.
  if (uid == nullptr || (longitud != 4 && longitud != 7 && longitud != 10) ||
      idCredencial == nullptr || idCredencial[0] == '\0' ||
      strlen(idCredencial) >= sizeof(credenciales_[0].idCredencial) ||
      accion != Accion::DESBLOQUEAR) return false;

  uint8_t indice = 0;
  while (indice < cantidad_ && !coincide(credenciales_[indice], uid, longitud)) ++indice;
  if (indice == cantidad_) {
    if (cantidad_ == MAXIMO_CREDENCIALES) return false;
    ++cantidad_;
  }
  Credencial& credencial = credenciales_[indice];
  credencial.longitud = longitud;
  credencial.accion = accion;
  memcpy(credencial.uid, uid, longitud);
  strcpy(credencial.idCredencial, idCredencial);
  return true;
}

bool ListaCredenciales::buscar(const uint8_t* uid, uint8_t longitud, Accion& accion,
                          const char*& idCredencial) const {
  idCredencial = nullptr;
  if (uid == nullptr || (longitud != 4 && longitud != 7 && longitud != 10)) return false;
  for (uint8_t indice = 0; indice < cantidad_; ++indice) {
    if (coincide(credenciales_[indice], uid, longitud)) {
      accion = credenciales_[indice].accion;
      idCredencial = credenciales_[indice].idCredencial;
      return true;
    }
  }
  return false;
}
