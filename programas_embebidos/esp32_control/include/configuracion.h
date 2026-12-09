#pragma once

#include <stdint.h>

namespace Configuracion {
constexpr uint8_t UID_TARJETA[] = {0x39, 0x61, 0xD7, 0x06};
constexpr uint8_t LONGITUD_UID_TARJETA = sizeof(UID_TARJETA);
constexpr uint8_t UID_LLAVERO[] = {0x9C, 0x31, 0x8B, 0x06};
constexpr uint8_t LONGITUD_UID_LLAVERO = sizeof(UID_LLAVERO);
constexpr const char* ID_TARJETA = "tarjeta-1";
constexpr const char* ID_LLAVERO = "llavero-1";

constexpr uint8_t PIN_SERVO = 13;
constexpr uint8_t PIN_LED_DESBLOQUEADO = 25;
constexpr uint8_t PIN_LED_PUERTA_ABIERTA = 26;
constexpr uint8_t PIN_BUZZER = 33;
constexpr int ANGULO_BLOQUEO = 0;
constexpr int ANGULO_DESBLOQUEO = 90;
constexpr uint32_t SEGUNDOS_AUTOCIERRE_PREDETERMINADOS = 10;
constexpr uint32_t SEGUNDOS_RELOCK_TRAS_CIERRE = 2;
constexpr uint32_t INTERVALO_PITIDO_ALERTA_MS = 1000;
constexpr uint32_t PUERTA_ABIERTA_ALERTA_MS = 30000;
constexpr uint32_t VIGENCIA_CACHE_AUTORIZACION_MS = 180000;
constexpr uint32_t SEGUNDOS_AUTOCIERRE_MINIMOS = 5;
constexpr uint32_t SEGUNDOS_AUTOCIERRE_MAXIMOS = 120;
// Tres latidos de 1 s perdidos marcan el sensor sin conexión en el firmware.
#ifndef ESPERA_SENSOR_PRUEBA_MS
constexpr uint32_t ESPERA_SENSOR_MS = 3000;
#else
constexpr uint32_t ESPERA_SENSOR_MS = ESPERA_SENSOR_PRUEBA_MS;
#endif
constexpr uint32_t ESPERA_CONFIRMACION_ESTADO_MS = 750;
constexpr uint32_t DESCONEXION_SERVO_MS = 700;

constexpr uint32_t VELOCIDAD_SERIE = 115200;
constexpr uint8_t CAPACIDAD_COMANDO = 80;
}
