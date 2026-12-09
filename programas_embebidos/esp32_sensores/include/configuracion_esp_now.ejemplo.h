#pragma once
// Copia a configuracion_esp_now.h (ignorado por Git) y configura la MAC WiFi STA del controlador.
#define ESPNOW_PAR_CONFIGURADO 0
#define ESPNOW_MAC_PAR {0x00,0x00,0x00,0x00,0x00,0x00}
#define ESPNOW_CANAL 1
#define ESPNOW_CIFRADO_HABILITADO 0
// Sustituye ambos arreglos localmente al habilitar el cifrado. Nunca publiques claves reales.
#define ESPNOW_PMK {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}
#define ESPNOW_LMK {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}
