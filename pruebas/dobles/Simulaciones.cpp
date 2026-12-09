#include "Arduino.h"
#include "MFRC522.h"
#include <algorithm>
#include <cstring>

SerieSimulada Serial;
SPISimulado SPI;
namespace Simulacion {
uint32_t ahora = 0;
int nivel[40]{};
int modoOperacion[40]{};
bool falloConexion = false;
int escrituras = 0;
int ultimoAngulo = -1;
byte versionRFID = 0x92;
bool tarjetaPresente = false;
bool lecturaRFIDCorrecta = true;
bool limpiarUIDAlDetener = false;
byte uid[10]{};
byte longitudUID = 4;
int inicializacionesRFID = 0;
int spi[4]{};
void reiniciar() {
  ahora = 0;
  std::fill(nivel, nivel + 40, HIGH);
  std::fill(modoOperacion, modoOperacion + 40, 0);
  falloConexion = false;
  escrituras = 0;
  ultimoAngulo = -1;
  versionRFID = 0x92;
  tarjetaPresente = false;
  lecturaRFIDCorrecta = true;
  limpiarUIDAlDetener = false;
  std::memset(uid, 0, sizeof(uid));
  longitudUID = 4;
  inicializacionesRFID = 0;
  Serial.salida.clear();
  Serial.entrada.clear();
}
}
