#include "RegistroSerie.h"
#include "LectorRFID.h"

#include "configuracion.h"
#include <Arduino.h>

LectorRFID::LectorRFID(uint8_t seleccionSPI, uint8_t reinicioRFID)
    : seleccionSPI_(seleccionSPI), disponible_(false), spiIniciado_(false), ultimoIntento_(0),
      ultimaComprobacion_(0), ultimoSondeo_(0), ultimaPresentacion_(0), uidAnterior_{},
      longitudUIDAnterior_(0), lectorMfrc_(seleccionSPI, reinicioRFID) {}

bool LectorRFID::iniciar() {
  const bool primerIntento = !spiIniciado_;
  const bool estabaDisponible = disponible_;
  ultimoIntento_ = millis();
  if (!spiIniciado_) {
    SPI.begin(Configuracion::RC522_SCK, Configuracion::RC522_MISO, Configuracion::RC522_MOSI,
              seleccionSPI_);
    spiIniciado_ = true;
  }
  // PCD_Init bloquea dentro de la biblioteca. Se ejecuta al iniciar o al reintentar cada 5 segundos.
  lectorMfrc_.PCD_Init();
  const byte version = lectorMfrc_.PCD_ReadRegister(lectorMfrc_.VersionReg);
  disponible_ = version != 0x00 && version != 0xFF;
  ultimaComprobacion_ = millis();
  if (primerIntento || estabaDisponible != disponible_)
    registrarLinea(disponible_
                       ? "[RFID] El RC522 responde. Falta verificar la lectura fisica de tarjetas."
                       : "[RFID] El RC522 no responde. Revisa 3V3, GND y SPI.");
  return disponible_;
}

void LectorRFID::actualizar() {
  const uint32_t ahora = millis();
  if (!disponible_) {
    if (static_cast<uint32_t>(ahora - ultimoIntento_) >= Configuracion::REINTENTO_RFID_MS)
      iniciar();
    return;
  }
  if (static_cast<uint32_t>(ahora - ultimaComprobacion_) < Configuracion::COMPROBACION_RFID_MS)
    return;
  ultimaComprobacion_ = ahora;
  const byte version = lectorMfrc_.PCD_ReadRegister(lectorMfrc_.VersionReg);
  if (version == 0x00 || version == 0xFF) {
    disponible_ = false;
    ultimoIntento_ = ahora; // Espera antes de reinicializar tras un fallo.
    registrarLinea("[RFID] Se perdio contacto con el RC522. Esperando antes de reintentar.");
  }
}

bool LectorRFID::disponible() const {
  return disponible_;
}

bool LectorRFID::leer(uint8_t* uid, uint8_t capacidad, uint8_t& longitud) {
  longitud = 0;
  if (!disponible_ || uid == nullptr)
    return false;
  const uint32_t ahora = millis();
  if (static_cast<uint32_t>(ahora - ultimoSondeo_) < Configuracion::SONDEO_RFID_MS)
    return false;
  ultimoSondeo_ = ahora;
  if (!lectorMfrc_.PICC_IsNewCardPresent() || !lectorMfrc_.PICC_ReadCardSerial())
    return false;

  const uint8_t cantidad = lectorMfrc_.uid.size;
  if ((cantidad != 4 && cantidad != 7 && cantidad != 10) || cantidad > capacidad) {
    lectorMfrc_.PICC_HaltA();
    lectorMfrc_.PCD_StopCrypto1();
    return false;
  }

  // Conserva el UID antes de detener el PICC. Algunas implementaciones MFRC522 pueden
  // reutilizar o invalidar su bufer UID interno al finalizar la transacción.
  uint8_t candidato[10]{};
  for (uint8_t indice = 0; indice < cantidad; ++indice)
    candidato[indice] = lectorMfrc_.uid.uidByte[indice];

  bool igualAlAnterior = cantidad == longitudUIDAnterior_;
  for (uint8_t indice = 0; indice < cantidad && igualAlAnterior; ++indice)
    igualAlAnterior = candidato[indice] == uidAnterior_[indice];
  lectorMfrc_.PICC_HaltA();
  lectorMfrc_.PCD_StopCrypto1();
  if (igualAlAnterior && static_cast<uint32_t>(ahora - ultimaPresentacion_) <
                             Configuracion::SUPRESION_REPETICIONES_RFID_MS)
    return false;

  longitud = cantidad;
  ultimaPresentacion_ = ahora;
  longitudUIDAnterior_ = cantidad;
  for (uint8_t indice = 0; indice < cantidad; ++indice)
    uid[indice] = uidAnterior_[indice] = candidato[indice];
  return true;
}
