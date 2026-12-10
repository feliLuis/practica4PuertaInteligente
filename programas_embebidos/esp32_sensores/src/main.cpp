#include "RegistroSerie.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>
#include "configuracion.h"
#include "SensorPuerta.h"
#include "SensorSalida.h"
#include "LectorRFID.h"
#include "EnlaceEspNow.h"
#include "ConfiguracionEspNow.h"
#include "CanalConfiable.h"
#include "GestorEnlaceSensores.h"
#include "MonitorSerie.h"

uint16_t medirDistanciaSalidaCm() {
  digitalWrite(Configuracion::PIN_HCSR04_TRIG, LOW);
  digitalWrite(Configuracion::PIN_HCSR04_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(Configuracion::PIN_HCSR04_TRIG, LOW);
  const uint32_t duracionUs =
      pulseIn(Configuracion::PIN_HCSR04_ECHO, HIGH, Configuracion::TIMEOUT_ECHO_SALIDA_US);
  return duracionUs ? static_cast<uint16_t>(duracionUs / 58UL) : 0;
}

SensorPuerta sensorPuerta;
LectorRFID lectorRFID(Configuracion::RC522_SS, Configuracion::RC522_RST);
EnlaceEspNow::Configuracion configuracionEnlace = configuracionEspNow();
EnlaceEspNow enlaceEspNow(configuracionEnlace);
CanalConfiable canalConfiable(enlaceEspNow, esp_random() | 1U);
GestorEnlaceSensores enlaceSensores(canalConfiable);
SensorSalida sensorSalida(medirDistanciaSalidaCm, [] {
  return enlaceSensores.enviarSolicitudSalida();
});
uint32_t ultimoLatido = 0;
MonitorSerie monitor;

void imprimirEstadoEnlace() {
  registrarMemoriaSerie();
  const auto& tipoActual = enlaceEspNow.estadisticas();
  const auto& respuestaActual = canalConfiable.estadisticas();
  registrarSerie(
      "[COMUNICACION] macStaLocal=%s macPar=%02X:%02X:%02X:%02X:%02X:%02X canal=%u inicializado=%s traficoReciente=%s cifrado=%s rx=%lu tx=%lu invalidos=%lu noAutorizados=%lu desbordamientos=%lu reintentos=%lu agotados=%lu\n",
      WiFi.macAddress().c_str(), configuracionEnlace.macPar[0], configuracionEnlace.macPar[1],
      configuracionEnlace.macPar[2], configuracionEnlace.macPar[3], configuracionEnlace.macPar[4],
      configuracionEnlace.macPar[5], configuracionEnlace.canal, enlaceEspNow.listo() ? "si" : "no",
      canalConfiable.enLinea() ? "si" : "no",
      configuracionEnlace.cifradoHabilitado ? "habilitado" : "LAB_SIN_CIFRADO",
      static_cast<unsigned long>(tipoActual.recibidos),
      static_cast<unsigned long>(tipoActual.enviados),
      static_cast<unsigned long>(tipoActual.tramasInvalidas),
      static_cast<unsigned long>(tipoActual.noAutorizados),
      static_cast<unsigned long>(tipoActual.desbordamientos),
      static_cast<unsigned long>(respuestaActual.reintentos),
      static_cast<unsigned long>(respuestaActual.agotados));
  registrarSerie(
      "[COMUNICACION] pendientes=%u entregados=%lu duplicados=%lu obsoletos=%lu rechazadosSinACK=%lu canceladosSesion=%lu.\n",
      canalConfiable.pendientes(), static_cast<unsigned long>(respuestaActual.entregados),
      static_cast<unsigned long>(respuestaActual.duplicados),
      static_cast<unsigned long>(respuestaActual.obsoletos),
      static_cast<unsigned long>(respuestaActual.rechazadosSinACK),
      static_cast<unsigned long>(respuestaActual.canceladosSesion));
}

void setup() {
  Serial.begin(Configuracion::VELOCIDAD_SERIE);
  pinMode(Configuracion::PIN_HCSR04_TRIG, OUTPUT);
  pinMode(Configuracion::PIN_HCSR04_ECHO, INPUT);
  digitalWrite(Configuracion::PIN_HCSR04_TRIG, LOW);
  if (!enlaceSensores.iniciar())
    registrarLinea("[INICIO] ESP-NOW deshabilitado: configura una MAC del par y un canal validos.");
  lectorRFID.iniciar();
  sensorPuerta.iniciar();
  sensorSalida.iniciar();
  ultimoLatido = millis();
  registrarLinea("[INICIO] El Reed es desconocido hasta permanecer estable 100 ms.");
  registrarLinea("[RFID] UID completo y longitud disponibles en el monitor serie.");
  imprimirEstadoEnlace();
}

void loop() {
  enlaceSensores.actualizar();
  if (sensorPuerta.actualizar()) {
    enlaceSensores.establecerEstadoPuerta(sensorPuerta.estado());
    const bool encolados = enlaceSensores.enviarPuerta(sensorPuerta.estado());
    registrarSerie("[SENSOR] Estado fisico estable=%s transporte=%s.\n",
                   Protocolo::nombre(sensorPuerta.estado()), encolados ? "encolado" : "fallido");
  }
  lectorRFID.actualizar();
  uint8_t uid[10];
  uint8_t longitud = 0;
  if (lectorRFID.leer(uid, sizeof(uid), longitud)) {
    char texto[21]{};
    const bool uidFormateado = Protocolo::uidAHexadecimal(uid, longitud, texto, sizeof(texto));
    const bool encolados = enlaceSensores.enviarRFID(uid, longitud, sensorPuerta.estado());
    registrarSerie("[RFID] UID=%s longitud=%u bytes transporte=%s.\n",
                   uidFormateado ? texto : "no_disponible", static_cast<unsigned>(longitud),
                   encolados ? "encolado" : "fallido");
  }
  uint32_t ahora = millis();
  if (uint32_t(ahora - ultimoLatido) >= Configuracion::INTERVALO_LATIDO_MS) {
    ultimoLatido = ahora;
    enlaceSensores.enviarLatido(sensorPuerta.estado());
  }
  sensorSalida.actualizar();
  for (uint8_t indice = 0; indice < 64 && Serial.available(); ++indice) {
    const auto resultado = monitor.recibir(static_cast<char>(Serial.read()));
    if (resultado == MonitorSerie::Resultado::LISTO) {
      if (strcmp(monitor.linea(), "enlace estado") == 0)
        imprimirEstadoEnlace();
      else
        registrarLinea("[ERROR] Comando desconocido. Utiliza enlace estado.");
    } else if (resultado == MonitorSerie::Resultado::INVALIDO)
      registrarLinea("[ERROR] Linea descartada: longitud o caracteres invalidos.");
  }
}
