#include "EnlaceEspNow.h"
#include <Arduino.h>
#include "RegistroSerie.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

EnlaceEspNow* EnlaceEspNow::instancia_ = nullptr;
static portMUX_TYPE cerrojoCola = portMUX_INITIALIZER_UNLOCKED;

EnlaceEspNow::EnlaceEspNow(const Configuracion& configuracion)
    : configuracion_(configuracion), estadisticas_{}, cabecera_(0), colaFinal_(0), cantidad_(0),
      listo_(false) {}

bool EnlaceEspNow::macParValida(const uint8_t* mensaje) {
  return Protocolo::macUnicastValida(mensaje);
}

bool EnlaceEspNow::iniciar() {
  // STA se inicializa primero para que el diagnóstico informe siempre la MAC STA local real.
  if (!WiFi.mode(WIFI_STA)) {
    registrarLinea("[ERROR] No se pudo inicializar WiFi STA para ESP-NOW.");
    return false;
  }
  if (!WiFi.setSleep(false))
    registrarLinea("[ERROR] No se pudo desactivar el ahorro de energia WiFi.");
  if (!configuracion_.parConfigurado || !macParValida(configuracion_.macPar) ||
      configuracion_.canal < 1 || configuracion_.canal > 14) {
    registrarLinea("[ERROR] Configuracion ESP-NOW invalida: revisar MAC del par y canal.");
    return false;
  }
  esp_err_t error = esp_wifi_set_channel(configuracion_.canal, WIFI_SECOND_CHAN_NONE);
  if (error != ESP_OK) {
    registrarSerie("[ERROR] No se pudo fijar el canal ESP-NOW codigo=%d.", int(error));
    return false;
  }
  if (listo_)
    return true;
  error = esp_now_init();
  if (error != ESP_OK) {
    registrarSerie("[ERROR] esp_now_init codigo=%d.", int(error));
    return false;
  }
  instancia_ = this;
  auto fallar = [this](esp_err_t codigo) {
    registrarSerie("[ERROR] Inicializacion ESP-NOW incompleta codigo=%d.", int(codigo));
    esp_now_deinit();
    instancia_ = nullptr;
    listo_ = false;
    return false;
  };
  error = esp_now_register_recv_cb(funcionRecepcion);
  if (error != ESP_OK)
    return fallar(error);
  error = esp_now_register_send_cb(funcionEnvio);
  if (error != ESP_OK)
    return fallar(error);
  if (configuracion_.cifradoHabilitado) {
    error = esp_now_set_pmk(configuracion_.pmk);
    if (error != ESP_OK)
      return fallar(error);
  }
  esp_now_peer_info_t par{};
  memcpy(par.peer_addr, configuracion_.macPar, 6);
  par.channel = configuracion_.canal;
  par.encrypt = configuracion_.cifradoHabilitado;
  if (par.encrypt)
    memcpy(par.lmk, configuracion_.lmk, 16);
  error = esp_now_add_peer(&par);
  if (error != ESP_OK)
    return fallar(error);
  listo_ = true;
  return true;
}

bool EnlaceEspNow::enviar(const Protocolo::Mensaje& mensaje) {
  uint8_t trama[Protocolo::TAMANO_TRAMA];
  if (!listo_ || !Protocolo::codificar(mensaje, trama, sizeof(trama)))
    return false;
  esp_err_t resultado = esp_now_send(configuracion_.macPar, trama, sizeof(trama));
  if (resultado != ESP_OK)
    ++estadisticas_.fallosEnvio;
  return resultado == ESP_OK;
}

void EnlaceEspNow::funcionRecepcion(const uint8_t* mac, const uint8_t* datos, int longitud) {
  if (instancia_)
    instancia_->encolar(mac, datos, longitud);
}

void EnlaceEspNow::funcionEnvio(const uint8_t*, esp_now_send_status_t estadoEnvio) {
  if (!instancia_)
    return;
  if (estadoEnvio == ESP_NOW_SEND_SUCCESS)
    ++instancia_->estadisticas_.enviados;
  else
    ++instancia_->estadisticas_.fallosEnvio;
}

void EnlaceEspNow::encolar(const uint8_t* mac, const uint8_t* datos, int longitud) {
  if (!Protocolo::origenAutorizado(configuracion_.macPar, mac)) {
    ++estadisticas_.noAutorizados;
    return;
  }
  if (!datos || longitud != int(Protocolo::TAMANO_TRAMA)) {
    ++estadisticas_.tamanoInvalido;
    return;
  }
  portENTER_CRITICAL(&cerrojoCola);
  if (cantidad_ >= CAPACIDAD_COLA) {
    ++estadisticas_.desbordamientos;
    portEXIT_CRITICAL(&cerrojoCola);
    return;
  }
  memcpy(cola_[colaFinal_].datos, datos, Protocolo::TAMANO_TRAMA);
  cola_[colaFinal_].longitud = uint8_t(longitud);
  colaFinal_ = uint8_t((colaFinal_ + 1) % CAPACIDAD_COLA);
  ++cantidad_;
  ++estadisticas_.encolados;
  portEXIT_CRITICAL(&cerrojoCola);
}

void EnlaceEspNow::actualizar() {
  for (uint8_t procesados = 0; procesados < CAPACIDAD_COLA; ++procesados) {
    portENTER_CRITICAL(&cerrojoCola);
    if (!cantidad_) {
      portEXIT_CRITICAL(&cerrojoCola);
      break;
    }
    Trama trama = cola_[cabecera_];
    cabecera_ = uint8_t((cabecera_ + 1) % CAPACIDAD_COLA);
    --cantidad_;
    portEXIT_CRITICAL(&cerrojoCola);
    Protocolo::Mensaje mensaje{};
    if (Protocolo::decodificar(trama.datos, trama.longitud, mensaje) !=
        Protocolo::ErrorValidacion::NINGUNO) {
      ++estadisticas_.tramasInvalidas;
      continue;
    }
    ++estadisticas_.recibidos;
    if (funcionNotificacion_)
      funcionNotificacion_(mensaje);
  }
}

void EnlaceEspNow::alRecibir(
    std::function<void(const Protocolo::Mensaje&)> funcionRecepcionMensaje) {
  funcionNotificacion_ = funcionRecepcionMensaje;
}

bool EnlaceEspNow::listo() const {
  return listo_;
}

const EnlaceEspNow::Estadisticas& EnlaceEspNow::estadisticas() const {
  return estadisticas_;
}

const uint8_t* EnlaceEspNow::macPar() const {
  return configuracion_.macPar;
}

uint8_t EnlaceEspNow::canal() const {
  return configuracion_.canal;
}
