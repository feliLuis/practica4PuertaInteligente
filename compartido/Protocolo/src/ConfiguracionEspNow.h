#pragma once
#include "EnlaceEspNow.h"
#if defined(__has_include)
#if __has_include("configuracion_esp_now.h")
#include "configuracion_esp_now.h"
#endif
#endif
#ifndef ESPNOW_PAR_CONFIGURADO
#define ESPNOW_PAR_CONFIGURADO 0
#define ESPNOW_MAC_PAR {0, 0, 0, 0, 0, 0}
#define ESPNOW_CANAL 1
#define ESPNOW_CIFRADO_HABILITADO 0
#define ESPNOW_PMK {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
#define ESPNOW_LMK {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
#endif
inline EnlaceEspNow::Configuracion configuracionEspNow() {
  EnlaceEspNow::Configuracion componente = {ESPNOW_MAC_PAR, ESPNOW_PAR_CONFIGURADO != 0,
                                            ESPNOW_CANAL,   ESPNOW_CIFRADO_HABILITADO != 0,
                                            ESPNOW_PMK,     ESPNOW_LMK};
  return componente;
}
