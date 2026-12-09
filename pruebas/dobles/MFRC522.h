#pragma once
#include "Arduino.h"
#include <cstring>

struct SPISimulado {
  void begin(int relojSPI, int entradaSPI, int salidaSPI, int seleccionSPI) {
    Simulacion::spi[0] = relojSPI; Simulacion::spi[1] = entradaSPI; Simulacion::spi[2] = salidaSPI; Simulacion::spi[3] = seleccionSPI;
  }
};
extern SPISimulado SPI;

class MFRC522 {
public:
  enum { VersionReg = 0x37 };
  struct Uid { byte size; byte uidByte[10]; } uid{};
  MFRC522(byte, byte) {}
  void PCD_Init() { ++Simulacion::inicializacionesRFID; }
  byte PCD_ReadRegister(int) { return Simulacion::versionRFID; }
  bool PICC_IsNewCardPresent() { return Simulacion::tarjetaPresente; }
  bool PICC_ReadCardSerial() {
    if (!Simulacion::lecturaRFIDCorrecta) return false;
    uid.size = Simulacion::longitudUID;
    std::memcpy(uid.uidByte, Simulacion::uid, sizeof(uid.uidByte));
    return true;
  }
  void PICC_HaltA() {
    Simulacion::tarjetaPresente = false;
    if (Simulacion::limpiarUIDAlDetener) std::memset(uid.uidByte, 0, sizeof(uid.uidByte));
  }
  void PCD_StopCrypto1() {}
};
