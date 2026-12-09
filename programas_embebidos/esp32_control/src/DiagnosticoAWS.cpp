#ifdef DIAGNOSTICO_AWS
#include "RegistroSerie.h"
#include "TelemetriaAWS.h"
#include "recursos_aws.h"

namespace {
TelemetriaAWS telemetria;
bool habilitado = false;
const ContenidoAWS::Instantanea lecturaSintetica{
    Protocolo::EstadoPuerta::DESCONOCIDO, EstadoCerrojo::DESCONOCIDO,
    ModoOperacion::AUTOMATICO, 10};
}

void setup() {
  Serial.begin(115200);
  registrarLinea("[AWS] Diagnostico de red con telemetria sintetica.");
  habilitado = telemetria.iniciar(RecursosAWS::CANAL_ESP_NOW);
  if (!habilitado)
    registrarLinea("[AWS] Diagnostico deshabilitado; revisar la configuracion AWS local.");
}

void loop() {
  if (habilitado) telemetria.observar(lecturaSintetica);
  delay(100);
}
#endif
