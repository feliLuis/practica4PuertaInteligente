#pragma once
#include "recursos_aws.h"

namespace ConfiguracionAWS {
constexpr bool HABILITADO = false;
constexpr char SSID_WIFI[] = "";
constexpr char CLAVE_WIFI[] = "";
// Utiliza el BSSID y el canal fijo de 2.4 GHz del punto de acceso de ESP-NOW.
constexpr unsigned char BSSID_PUNTO_ACCESO[6] = {};
using RecursosAWS::URI_MQTT;
using RecursosAWS::NOMBRE_OBJETO;
constexpr char CA_RAIZ[] = "";
constexpr char CERTIFICADO_CLIENTE[] = "";
constexpr char CLAVE_CLIENTE[] = "";
}
