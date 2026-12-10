#include "SoportePruebas.h"
#include "SensorPuerta.h"
#include "SensorSalida.h"
#include "LectorRFID.h"
#include "EnlaceSerie.h"
#include "configuracion.h"

#include <cstring>

using Puerta = Protocolo::EstadoPuerta;

void presentarTarjeta(byte longitud = 4) {
  Simulacion::tarjetaPresente = true;
  Simulacion::lecturaRFIDCorrecta = true;
  Simulacion::longitudUID = longitud;
  for (byte indice = 0; indice < 10; ++indice) Simulacion::uid[indice] = indice + 1;
}

struct DobleDistanciaSalida {
  uint16_t distanciaCm = 0;
  uint32_t mediciones = 0;
  uint32_t solicitudes = 0;

  uint16_t medir() {
    ++mediciones;
    return distanciaCm;
  }

  bool solicitar() {
    ++solicitudes;
    return true;
  }
};

int main() {
  ConjuntoPruebas conjuntoPruebas;
  conjuntoPruebas.casoPrueba("el Reed comienza desconocido hasta que la entrada permanece estable 100 ms", [] {
    Simulacion::nivel[Configuracion::PIN_REED] = LOW;
    SensorPuerta sensor;
    sensor.iniciar();
    COMPROBAR(Simulacion::modoOperacion[Configuracion::PIN_REED] == INPUT_PULLUP);
    COMPROBAR(sensor.estado() == Puerta::DESCONOCIDO);
    Simulacion::ahora = 99;
    COMPROBAR(!sensor.actualizar());
    Simulacion::ahora = 100;
    COMPROBAR(sensor.actualizar() && sensor.estado() == Puerta::CERRADA);
    COMPROBAR(!sensor.actualizar());
  });
  conjuntoPruebas.casoPrueba("el rebote inicial Reed reinicia la estabilizacion", [] {
    Simulacion::nivel[Configuracion::PIN_REED] = LOW;
    SensorPuerta sensor;
    sensor.iniciar();
    Simulacion::ahora = 50;
    Simulacion::nivel[Configuracion::PIN_REED] = HIGH;
    COMPROBAR(!sensor.actualizar());
    Simulacion::ahora = 149;
    COMPROBAR(!sensor.actualizar());
    Simulacion::ahora = 150;
    COMPROBAR(sensor.actualizar() && sensor.estado() == Puerta::ABIERTA);
  });
  conjuntoPruebas.casoPrueba("los cambios Reed estables no emiten transiciones redundantes", [] {
    SensorPuerta sensor;
    sensor.iniciar();
    Simulacion::ahora = 100;
    COMPROBAR(sensor.actualizar() && sensor.estado() == Puerta::ABIERTA);
    Simulacion::nivel[Configuracion::PIN_REED] = LOW;
    Simulacion::ahora = 110;
    COMPROBAR(!sensor.actualizar());
    Simulacion::nivel[Configuracion::PIN_REED] = HIGH;
    Simulacion::ahora = 140;
    COMPROBAR(!sensor.actualizar());
    Simulacion::nivel[Configuracion::PIN_REED] = LOW;
    Simulacion::ahora = 160;
    COMPROBAR(!sensor.actualizar());
    Simulacion::ahora = 259;
    COMPROBAR(!sensor.actualizar());
    ++Simulacion::ahora;
    COMPROBAR(sensor.actualizar() && sensor.estado() == Puerta::CERRADA);
    COMPROBAR(!sensor.actualizar());
  });
  conjuntoPruebas.casoPrueba("el antirrebote Reed admite desbordamiento de millis", [] {
    Simulacion::ahora = UINT32_MAX - 50;
    SensorPuerta sensor;
    sensor.iniciar();
    Simulacion::ahora += 99;
    COMPROBAR(!sensor.actualizar());
    ++Simulacion::ahora;
    COMPROBAR(sensor.actualizar());
  });
  conjuntoPruebas.casoPrueba("la salida dispara tras 300 ms de presencia y mide como máximo cada 60 ms", [] {
    DobleDistanciaSalida doble;
    doble.distanciaCm = 9;
    SensorSalida sensor([&] { return doble.medir(); }, [&] { return doble.solicitar(); });
    sensor.iniciar();
    for (uint32_t ahora = 0; ahora <= Configuracion::TIEMPO_PRESENCIA_SALIDA_MS; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
      const uint32_t mediciones = doble.mediciones;
      sensor.actualizar();
      COMPROBAR(doble.mediciones == mediciones);
    }
    COMPROBAR(doble.solicitudes == 1);
    COMPROBAR(doble.mediciones == 6);
  });
  conjuntoPruebas.casoPrueba("una presencia menor de 300 ms no solicita salida", [] {
    DobleDistanciaSalida doble;
    doble.distanciaCm = 5;
    SensorSalida sensor([&] { return doble.medir(); }, [&] { return doble.solicitar(); });
    sensor.iniciar();
    for (uint32_t ahora = 0; ahora < Configuracion::TIEMPO_PRESENCIA_SALIDA_MS; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    Simulacion::ahora = Configuracion::TIEMPO_PRESENCIA_SALIDA_MS;
    doble.distanciaCm = Configuracion::DISTANCIA_SALIDA_CM;
    sensor.actualizar();
    COMPROBAR(doble.solicitudes == 0);
  });
  conjuntoPruebas.casoPrueba("la salida requiere pausa y retirada con tres lecturas sin eco", [] {
    DobleDistanciaSalida doble;
    doble.distanciaCm = 5;
    SensorSalida sensor([&] { return doble.medir(); }, [&] { return doble.solicitar(); });
    sensor.iniciar();
    for (uint32_t ahora = 0; ahora <= 300; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 1);

    for (uint32_t ahora = 360; ahora <= 3300; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 1);

    doble.distanciaCm = 0;
    for (uint32_t ahora = 3360; ahora <= 3480; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    doble.distanciaCm = 5;
    for (uint32_t ahora = 3540; ahora <= 3840; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 2);
  });
  conjuntoPruebas.casoPrueba("una medición válida de 15 cm permite rearmar después de la pausa", [] {
    DobleDistanciaSalida doble;
    doble.distanciaCm = 5;
    SensorSalida sensor([&] { return doble.medir(); }, [&] { return doble.solicitar(); });
    sensor.iniciar();
    for (uint32_t ahora = 0; ahora <= 300; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    doble.distanciaCm = Configuracion::DISTANCIA_RETIRO_SALIDA_CM;
    for (uint32_t ahora = 360; ahora <= 3360; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    doble.distanciaCm = 5;
    for (uint32_t ahora = 3420; ahora <= 3720; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 2);
  });
  conjuntoPruebas.casoPrueba("un objeto que regresa cerca durante la pausa exige retirarse otra vez", [] {
    DobleDistanciaSalida doble;
    doble.distanciaCm = 5;
    SensorSalida sensor([&] { return doble.medir(); }, [&] { return doble.solicitar(); });
    sensor.iniciar();
    for (uint32_t ahora = 0; ahora <= 300; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }

    doble.distanciaCm = Configuracion::DISTANCIA_RETIRO_SALIDA_CM;
    Simulacion::ahora = 360;
    sensor.actualizar();
    doble.distanciaCm = 5;
    for (uint32_t ahora = 420; ahora <= 3360; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 1);

    doble.distanciaCm = Configuracion::DISTANCIA_RETIRO_SALIDA_CM;
    Simulacion::ahora = 3420;
    sensor.actualizar();
    doble.distanciaCm = 5;
    for (uint32_t ahora = 3480; ahora <= 3780; ahora += 60) {
      Simulacion::ahora = ahora;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 2);
  });
  conjuntoPruebas.casoPrueba("cero y distancias fuera de rango no detectan una presencia", [] {
    DobleDistanciaSalida doble;
    SensorSalida sensor([&] { return doble.medir(); }, [&] { return doble.solicitar(); });
    sensor.iniciar();
    for (uint32_t ahora = 0; ahora <= 600; ahora += 60) {
      Simulacion::ahora = ahora;
      doble.distanciaCm = ahora % 120 == 0 ? 0 :
          ahora % 120 == 60 ? 1 : Configuracion::DISTANCIA_MAXIMA_SALIDA_CM + 1;
      sensor.actualizar();
    }
    COMPROBAR(doble.solicitudes == 0);
  });
  conjuntoPruebas.casoPrueba("RFID inicializa SPI con los pines fijos", [] {
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(lector.iniciar());
    COMPROBAR(Simulacion::spi[0] == Configuracion::RC522_SCK);
    COMPROBAR(Simulacion::spi[1] == Configuracion::RC522_MISO);
    COMPROBAR(Simulacion::spi[2] == Configuracion::RC522_MOSI);
    COMPROBAR(Simulacion::spi[3] == Configuracion::RC522_SS);
  });
  conjuntoPruebas.casoPrueba("RFID reintenta un fallo inicial cada cinco segundos", [] {
    Simulacion::versionRFID = 0;
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(!lector.iniciar());
    Simulacion::versionRFID = 0x92;
    Simulacion::ahora = Configuracion::REINTENTO_RFID_MS - 1;
    lector.actualizar();
    COMPROBAR(!lector.disponible() && Simulacion::inicializacionesRFID == 1);
    ++Simulacion::ahora;
    lector.actualizar();
    COMPROBAR(lector.disponible() && Simulacion::inicializacionesRFID == 2);
  });
  conjuntoPruebas.casoPrueba("la pérdida y recuperación RFID mantienen la frecuencia limitada", [] {
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(lector.iniciar());
    Simulacion::versionRFID = 0xFF;
    Simulacion::ahora = Configuracion::COMPROBACION_RFID_MS - 1;
    lector.actualizar();
    COMPROBAR(lector.disponible());
    ++Simulacion::ahora;
    lector.actualizar();
    COMPROBAR(!lector.disponible());
    Simulacion::versionRFID = 0x92;
    Simulacion::ahora += Configuracion::REINTENTO_RFID_MS - 1;
    lector.actualizar();
    COMPROBAR(Simulacion::inicializacionesRFID == 1);
    ++Simulacion::ahora;
    lector.actualizar();
    COMPROBAR(lector.disponible() && Simulacion::inicializacionesRFID == 2);
  });
  conjuntoPruebas.casoPrueba("RFID valida longitud UID, capacidad del bufer y fallo de lectura", [] {
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(lector.iniciar());
    uint8_t uid[10];
    uint8_t longitud = 99;
    Simulacion::ahora = Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(3);
    COMPROBAR(!lector.leer(uid, sizeof(uid), longitud) && longitud == 0);
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(11);
    COMPROBAR(!lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(7);
    COMPROBAR(!lector.leer(uid, 4, longitud));
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(7);
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud) && longitud == 7);
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(10);
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud) && longitud == 10);
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(4);
    Simulacion::lecturaRFIDCorrecta = false;
    COMPROBAR(!lector.leer(uid, sizeof(uid), longitud) && longitud == 0);
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta(4);
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud) && longitud == 4);
  });
  conjuntoPruebas.casoPrueba("RFID suprime presentaciones repetidas durante 1500 ms", [] {
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(lector.iniciar());
    uint8_t uid[10];
    uint8_t longitud = 0;
    Simulacion::ahora = Configuracion::SONDEO_RFID_MS;
    presentarTarjeta();
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta();
    COMPROBAR(!lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora = Configuracion::SUPRESION_REPETICIONES_RFID_MS;
    presentarTarjeta();
    COMPROBAR(!lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta();
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS;
    presentarTarjeta();
    Simulacion::uid[0] = 99;
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud));
  });
  conjuntoPruebas.casoPrueba("RFID conserva el UID antes de finalizar la transacción PICC", [] {
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(lector.iniciar());
    uint8_t uid[10]{};
    uint8_t longitud = 0;
    Simulacion::ahora = Configuracion::SONDEO_RFID_MS;
    presentarTarjeta();
    Simulacion::limpiarUIDAlDetener = true;
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud));
    COMPROBAR(longitud == 4 && uid[0] == 1 && uid[1] == 2 && uid[2] == 3 && uid[3] == 4);
  });
  conjuntoPruebas.casoPrueba("la supresión de repeticiones RFID admite desbordamiento de millis", [] {
    LectorRFID lector(Configuracion::RC522_SS, Configuracion::RC522_RST);
    COMPROBAR(lector.iniciar());
    uint8_t uid[10];
    uint8_t longitud = 0;
    Simulacion::ahora = UINT32_MAX - 1000;
    presentarTarjeta();
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora += Configuracion::SUPRESION_REPETICIONES_RFID_MS - 1;
    presentarTarjeta();
    COMPROBAR(!lector.leer(uid, sizeof(uid), longitud));
    Simulacion::ahora += Configuracion::SONDEO_RFID_MS + 1;
    presentarTarjeta();
    COMPROBAR(lector.leer(uid, sizeof(uid), longitud));
  });
  conjuntoPruebas.casoPrueba("el enlace serie conserva la privacidad y reporta valores del protocolo en español", [] {
    EnlaceSerie enlace;
    COMPROBAR(enlace.iniciar());
    Protocolo::Mensaje mensaje{};
    mensaje.version = Protocolo::VERSION;
    mensaje.tipo = Protocolo::Tipo::RFID_PRESENTADO;
    mensaje.secuencia = 7;
    mensaje.longitudUID = 4;
    mensaje.uid[0] = 0xAA;
    mensaje.uid[1] = 0xBB;
    mensaje.uid[2] = 0xCC;
    mensaje.uid[3] = 0xDD;
    mensaje.estadoPuerta = Puerta::CERRADA;
    COMPROBAR(enlace.enviar(mensaje));
    COMPROBAR(Serial.salida.find("Simulacion sin enlace:") != std::string::npos);
    COMPROBAR(Serial.salida.find("secuencia=7") != std::string::npos);
    COMPROBAR(Serial.salida.find("tipo=rfid_presentado") != std::string::npos);
    COMPROBAR(Serial.salida.find("estadoPuerta=cerrada") != std::string::npos);
    COMPROBAR((Serial.salida.find("AABBCCDD") != std::string::npos) == Configuracion::MOSTRAR_UID_COMPLETO);
    COMPROBAR((Serial.salida.find("uid=oculto") != std::string::npos) == !Configuracion::MOSTRAR_UID_COMPLETO);
    mensaje.longitudUID = 11;
    COMPROBAR(!enlace.enviar(mensaje));
  });
  return conjuntoPruebas.resultado();
}
