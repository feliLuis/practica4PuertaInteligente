#include "SoportePruebas.h"
#include "CacheAutorizacionesRFID.h"
#include "configuracion.h"

int main() {
  ConjuntoPruebas valorActual;
  valorActual.casoPrueba("solo la misma tarjeta conserva autorizacion durante tres minutos", [] {
    CacheAutorizacionesRFID cache;
    cache.registrar("tarjeta-1", 100);
    COMPROBAR(cache.vigente("tarjeta-1", 100));
    COMPROBAR(cache.vigente("tarjeta-1", 100 + Configuracion::VIGENCIA_CACHE_AUTORIZACION_MS));
    COMPROBAR(!cache.vigente("tarjeta-2", 101));
    COMPROBAR(!cache.vigente(nullptr, 101));
  });
  valorActual.casoPrueba("una autorizacion vencida no se puede reutilizar", [] {
    CacheAutorizacionesRFID cache;
    cache.registrar("tarjeta-1", 100);
    COMPROBAR(cache.vigente("tarjeta-1", 100 + Configuracion::VIGENCIA_CACHE_AUTORIZACION_MS / 2));
    COMPROBAR(!cache.vigente("tarjeta-1",
                             101 + Configuracion::VIGENCIA_CACHE_AUTORIZACION_MS));
    COMPROBAR(!cache.vigente("tarjeta-1", 200));
  });
  valorActual.casoPrueba("la respuesta de denegacion invalida solo esa tarjeta", [] {
    CacheAutorizacionesRFID cache;
    cache.registrar("tarjeta-1", 100);
    cache.registrar("tarjeta-2", 200);
    cache.invalidar("tarjeta-1");
    COMPROBAR(!cache.vigente("tarjeta-1", 300));
    COMPROBAR(cache.vigente("tarjeta-2", 300));
  });
  valorActual.casoPrueba("el reloj monotono admite desbordamiento de millis", [] {
    CacheAutorizacionesRFID cache;
    const uint32_t autorizadaEn = UINT32_MAX - 1000;
    cache.registrar("tarjeta-1", autorizadaEn);
    COMPROBAR(cache.vigente("tarjeta-1", 500));
  });
  valorActual.casoPrueba("al llenarse la cache se reemplaza la autorizacion mas antigua", [] {
    CacheAutorizacionesRFID cache;
    cache.registrar("tarjeta-1", 100);
    cache.registrar("tarjeta-2", 200);
    cache.registrar("tarjeta-3", 300);
    COMPROBAR(!cache.vigente("tarjeta-1", 301));
    COMPROBAR(cache.vigente("tarjeta-2", 301));
    COMPROBAR(cache.vigente("tarjeta-3", 301));
  });
  return valorActual.resultado();
}
