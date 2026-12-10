#pragma once

#include <stdint.h>

#ifndef DIAGNOSTICO_UID
#define DIAGNOSTICO_UID 0
#endif

namespace Configuracion {
constexpr uint8_t RC522_SS = 21;
constexpr uint8_t RC522_SCK = 18;
constexpr uint8_t RC522_MOSI = 23;
constexpr uint8_t RC522_MISO = 19;
constexpr uint8_t RC522_RST = 22;

constexpr uint8_t PIN_REED = 27;
constexpr uint8_t PIN_HCSR04_TRIG = 25;
constexpr uint8_t PIN_HCSR04_ECHO = 32;
constexpr uint32_t ANTIRREBOTE_MS = 100;
constexpr uint32_t INTERVALO_LATIDO_MS = 1000;
constexpr uint32_t SUPRESION_REPETICIONES_RFID_MS = 1500;
constexpr uint32_t REINTENTO_RFID_MS = 5000;
constexpr uint32_t COMPROBACION_RFID_MS = 1000;
constexpr uint32_t SONDEO_RFID_MS = 50;
constexpr uint16_t DISTANCIA_SALIDA_CM = 10;
constexpr uint16_t DISTANCIA_MINIMA_SALIDA_CM = 2;
constexpr uint16_t DISTANCIA_MAXIMA_SALIDA_CM = 100;
constexpr uint16_t DISTANCIA_RETIRO_SALIDA_CM = 15;
constexpr uint32_t TIEMPO_PRESENCIA_SALIDA_MS = 300;
constexpr uint32_t PAUSA_SALIDA_MS = 3000;
constexpr uint32_t INTERVALO_MEDICION_SALIDA_MS = 60;
constexpr uint32_t TIMEOUT_ECHO_SALIDA_US = 6000;
constexpr uint8_t MEDICIONES_SIN_ECO_PARA_RETIRO = 3;
constexpr bool REED_CERRADO_ES_BAJO = true;
constexpr bool MOSTRAR_UID_COMPLETO = DIAGNOSTICO_UID != 0;
constexpr uint32_t VELOCIDAD_SERIE = 115200;
}
