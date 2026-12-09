#include "RegistroSerie.h"
#include <Arduino.h>
#include "configuracion.h"
#include "Tipos.h"
#include "ControladorCerradura.h"
#include "IndicadoresLocales.h"
#include "MonitorSerie.h"

#ifndef MODO_SIMULACION
#define MODO_SIMULACION 0
#endif
#ifndef MODO_CALIBRACION
#define MODO_CALIBRACION 0
#endif
#if MODO_SIMULACION && MODO_CALIBRACION
#error "La simulacion y la calibracion son mutuamente excluyentes."
#endif
#if !MODO_SIMULACION && !MODO_CALIBRACION && !defined(PRUEBA_ANFITRION)
#define ESPNOW_HABILITADO 1
#else
#define ESPNOW_HABILITADO 0
#endif

#if !MODO_SIMULACION
#include "ServoCerradura.h"
ServoCerradura servo(Configuracion::PIN_SERVO, Configuracion::DESCONEXION_SERVO_MS);
#endif
#if ESPNOW_HABILITADO
#include <WiFi.h>
#include <esp_system.h>
#include "EnlaceEspNow.h"
#include "ConfiguracionEspNow.h"
#include "CanalConfiable.h"
#include "GestorEnlaceControl.h"
EnlaceEspNow::Configuracion configuracionEnlace = configuracionEspNow();
EnlaceEspNow enlaceEspNow(configuracionEnlace);
CanalConfiable canalConfiable(enlaceEspNow, esp_random() | 1U);
#endif
ControladorCerradura controlador(MODO_SIMULACION != 0);
IndicadoresLocales indicadoresLocales;
#if ESPNOW_HABILITADO
GestorEnlaceControl enlaceControl(controlador, canalConfiable);
#endif
#if ESPNOW_HABILITADO && defined(TELEMETRIA_AWS_HABILITADA) && TELEMETRIA_AWS_HABILITADA
#include "TelemetriaAWS.h"
TelemetriaAWS telemetriaAWS;
#define PUBLICACION_AWS_HABILITADA 1
#else
#define PUBLICACION_AWS_HABILITADA 0
#endif
MonitorSerie monitor;

const char* nombreTipo(TipoEvento tipo) {
  switch (tipo) {
    case TipoEvento::ACCESO: return "acceso";
    case TipoEvento::DESBLOQUEO: return "desbloqueo";
    case TipoEvento::BLOQUEO: return "bloqueo";
    case TipoEvento::PUERTA: return "puerta";
    case TipoEvento::SENSOR: return "sensor";
    case TipoEvento::MODO: return "modo";
    case TipoEvento::AUTOCIERRE: return "autocierre";
    case TipoEvento::SOLICITUD: return "solicitud";
  }
  return "desconocido";
}

const char* nombreOrigen(Origen origen) {
  switch (origen) {
    case Origen::VOZ: return "voz";
    case Origen::RFID: return "rfid";
    case Origen::BORDE: return "borde";
    case Origen::NUBE: return "nube";
    case Origen::DIAGNOSTICO: return "diagnostico";
  }
  return "desconocido";
}

const char* nombreEstadoCerrojo(EstadoCerrojo estado) {
  switch (estado) {
    case EstadoCerrojo::BLOQUEADO: return "bloqueado";
    case EstadoCerrojo::DESBLOQUEADO: return "desbloqueado";
    default: return "desconocido";
  }
}

const char* nombreModo(ModoOperacion modoOperacion) {
  switch (modoOperacion) {
    case ModoOperacion::MANUAL: return "manual";
    case ModoOperacion::AUTOMATICO: return "automatico";
    case ModoOperacion::BLOQUEADO: return "bloqueado";
  }
  return "desconocido";
}

void alOcurrirEvento(const Evento& evento) {
  if (evento.tipo == TipoEvento::PUERTA &&
      strcmp(evento.motivo, "puerta_abierta_prolongada") == 0) {
    indicadoresLocales.iniciarAlertaPuertaAbierta();
  }
  if (evento.tipo == TipoEvento::ACCESO) {
    if (evento.resultado == ResultadoEvento::EJECUTADO) indicadoresLocales.patronAutorizado();
    else indicadoresLocales.patronDenegado();
  }
#if PUBLICACION_AWS_HABILITADA
  telemetriaAWS.registrar(evento, controlador.segundosAutocierre());
#endif
  registrarSerie("[%s] simulado=%s secuencia=%lu origen=%s tipoEvento=%s resultado=%s motivo=%s "
                "estadoPuerta=%s ultimaOrdenCerrojo=%s modoOperacion=%s idCredencial=%s\n",
    evento.tipo == TipoEvento::AUTOCIERRE ? "AUTOCIERRE" :
      evento.tipo == TipoEvento::ACCESO ? "RFID" :
      (evento.tipo == TipoEvento::SENSOR || evento.tipo == TipoEvento::PUERTA) ? "SENSOR" :
      (evento.tipo == TipoEvento::BLOQUEO || evento.tipo == TipoEvento::DESBLOQUEO) ? "SERVO" : "EVENTO",
    evento.simulado ? "si" : "no", static_cast<unsigned long>(evento.secuencia),
    nombreOrigen(evento.origen), nombreTipo(evento.tipo),
    evento.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado", evento.motivo,
    Protocolo::nombre(evento.estadoPuerta), nombreEstadoCerrojo(evento.estadoCerrojo),
    nombreModo(evento.modoOperacion), evento.idCredencial);
}

void imprimirEstado() {
  registrarSerie("[EVENTO] ultimaOrdenCerrojo=%s posicionMecanica=no_confirmada estadoPuerta=%s modoOperacion=%s segundosAutocierre=%lu "
                "estadoSensor=%s temporizadorAutocierre=%s\n",
    nombreEstadoCerrojo(controlador.estadoCerrojo()), Protocolo::nombre(controlador.estadoPuerta()),
    nombreModo(controlador.modoOperacion()), static_cast<unsigned long>(controlador.segundosAutocierre()),
    controlador.sensorVigente() ? "vigente" : "sin_lectura_reciente",
    controlador.autocierrePendiente() ? "activo" : "inactivo");
}

void imprimirEstadoEnlace() {
  registrarMemoriaSerie();
#if ESPNOW_HABILITADO
  const auto& transporte = enlaceEspNow.estadisticas(); const auto& confiable = canalConfiable.estadisticas();
  registrarSerie("[COMUNICACION] macStaLocal=%s macPar=%02X:%02X:%02X:%02X:%02X:%02X canal=%u inicializado=%s traficoReciente=%s cifrado=%s rx=%lu tx=%lu invalidos=%lu noAutorizados=%lu desbordamientos=%lu reintentos=%lu agotados=%lu\n",
    WiFi.macAddress().c_str(), configuracionEnlace.macPar[0], configuracionEnlace.macPar[1], configuracionEnlace.macPar[2],
    configuracionEnlace.macPar[3], configuracionEnlace.macPar[4], configuracionEnlace.macPar[5], configuracionEnlace.canal,
    enlaceEspNow.listo()?"si":"no", canalConfiable.enLinea()?"si":"no",
    configuracionEnlace.cifradoHabilitado?"habilitado":"LAB_SIN_CIFRADO",
    static_cast<unsigned long>(transporte.recibidos),static_cast<unsigned long>(transporte.enviados),
    static_cast<unsigned long>(transporte.tramasInvalidas),static_cast<unsigned long>(transporte.noAutorizados),
    static_cast<unsigned long>(transporte.desbordamientos),static_cast<unsigned long>(confiable.reintentos),
    static_cast<unsigned long>(confiable.agotados));
  registrarSerie("[COMUNICACION] pendientes=%u entregados=%lu duplicados=%lu obsoletos=%lu rechazadosSinACK=%lu canceladosSesion=%lu.\n",
    canalConfiable.pendientes(), static_cast<unsigned long>(confiable.entregados),
    static_cast<unsigned long>(confiable.duplicados), static_cast<unsigned long>(confiable.obsoletos),
    static_cast<unsigned long>(confiable.rechazadosSinACK), static_cast<unsigned long>(confiable.canceladosSesion));
#else
  registrarLinea("[COMUNICACION] enlace=no_disponible_en_esta_compilacion");
#endif
}

void imprimirAyuda() {
  registrarLinea("[INICIO] Comandos: ayuda | estado | enlace estado");
#if MODO_SIMULACION
  registrarLinea("[INICIO] Simulacion sin PWM: puerta abierta|cerrada | latido | uid HEX");
  registrarLinea("[INICIO] desbloquear | bloquear | modo manual|automatico|bloqueado | autocierre N");
  registrarLinea("[INICIO] Un latido por si solo no actualiza el Reed. Utiliza puerta abierta o puerta cerrada para aportar una lectura.");
#elif MODO_CALIBRACION
  registrarLinea("[SERVO] calibrar 0 | calibrar 90");
  registrarLinea("[INICIO] Verifica alimentacion y recorrido antes de calibrar. Manten deshabilitada la calibracion durante la operacion.");
#else
  registrarLinea("[INICIO] La simulacion y la calibracion estan deshabilitadas.");
#endif
}

void procesarComando(const char* linea) {
  if (strcmp(linea, "ayuda") == 0) imprimirAyuda();
  else if (strcmp(linea, "estado") == 0) imprimirEstado();
  else if (strcmp(linea, "enlace estado") == 0) imprimirEstadoEnlace();
#if MODO_SIMULACION
  else if (strcmp(linea, "puerta abierta") == 0)
    controlador.actualizarPuerta(Protocolo::EstadoPuerta::ABIERTA, Origen::DIAGNOSTICO);
  else if (strcmp(linea, "puerta cerrada") == 0)
    controlador.actualizarPuerta(Protocolo::EstadoPuerta::CERRADA, Origen::DIAGNOSTICO);
  else if (strcmp(linea, "latido") == 0) {
    controlador.recibirLatido();
    registrarLinea("[EVENTO] Simulacion: Un latido sin lectura no actualiza el Reed.");
  } else if (strcmp(linea, "desbloquear") == 0)
    controlador.procesarAccion(Accion::DESBLOQUEAR, Origen::DIAGNOSTICO);
  else if (strcmp(linea, "bloquear") == 0)
    controlador.procesarAccion(Accion::BLOQUEAR, Origen::DIAGNOSTICO);
  else if (strcmp(linea, "modo manual") == 0)
    controlador.establecerModo(ModoOperacion::MANUAL, Origen::DIAGNOSTICO);
  else if (strcmp(linea, "modo automatico") == 0)
    controlador.establecerModo(ModoOperacion::AUTOMATICO, Origen::DIAGNOSTICO);
  else if (strcmp(linea, "modo bloqueado") == 0)
    controlador.establecerModo(ModoOperacion::BLOQUEADO, Origen::DIAGNOSTICO);
  else if (strncmp(linea, "autocierre ", 11) == 0) {
    uint32_t segundos;
    if (MonitorSerie::interpretarSinSigno(linea + 11, segundos))
      controlador.establecerAutocierre(segundos, Origen::DIAGNOSTICO);
    else registrarLinea("[ERROR] Entero decimal invalido.");
  } else if (strncmp(linea, "uid ", 4) == 0) {
    uint8_t uid[10];
    uint8_t longitud = 0;
    if (Protocolo::hexadecimalAUID(linea + 4, uid, sizeof(uid), longitud) &&
        (longitud == 4 || longitud == 7 || longitud == 10))
      controlador.procesarUID(uid, longitud, Origen::DIAGNOSTICO);
    else registrarLinea("[ERROR] UID invalido. Se esperan 4, 7 o 10 bytes hexadecimales.");
  }
#elif MODO_CALIBRACION
  else if (strcmp(linea, "calibrar 0") == 0 || strcmp(linea, "calibrar 90") == 0) {
    const bool emitida = strcmp(linea, "calibrar 0") == 0 ? servo.bloquear() : servo.desbloquear();
    registrarLinea(emitida ? "[SERVO] Orden PWM emitida. Posicion fisica sin confirmar."
                           : "[SERVO] No se pudo emitir la orden PWM.");
  }
#endif
  else registrarLinea("[ERROR] Comando desconocido o deshabilitado en esta compilacion.");
}

void setup() {
  Serial.begin(Configuracion::VELOCIDAD_SERIE);
  indicadoresLocales.iniciar();
  controlador.alOcurrirEvento(alOcurrirEvento);
#if MODO_SIMULACION
  controlador.alMover([](Accion) {
    registrarLinea("[EVENTO] Simulacion: Orden de movimiento simulada sin PWM.");
    return true;
  });
  controlador.alSolicitarBloqueo([](Origen origen) { controlador.procesarAccion(Accion::BLOQUEAR, origen); });
#elif MODO_CALIBRACION
  if (!servo.iniciar()) registrarLinea("[INICIO] Fallo la configuracion del servo.");
#else
  if (!servo.iniciar()) registrarLinea("[INICIO] Fallo la configuracion del servo.");
  controlador.alMover([](Accion accion) {
    return accion == Accion::DESBLOQUEAR ? servo.desbloquear() : servo.bloquear();
  });
#if ESPNOW_HABILITADO
  if (!enlaceControl.iniciar()) registrarLinea("[INICIO] ESP-NOW deshabilitado: configura una MAC del par y un canal validos.");
  imprimirEstadoEnlace();
#if PUBLICACION_AWS_HABILITADA
  if (!enlaceEspNow.listo() || !telemetriaAWS.iniciar(configuracionEnlace.canal))
    registrarLinea("[INICIO] Telemetria AWS deshabilitada; la operacion local sigue disponible.");
#endif
#endif
#endif
  registrarLinea("[INICIO] Esperando la lectura fisica del Reed; se emitira la orden inicial segun ese estado, sin confirmar el cerrojo.");
  imprimirAyuda();
}

void loop() {
  // Limita la entrada procesada por ciclo para que el trafico continuo no retrase los temporizadores.
  for (uint8_t indice = 0; indice < 64 && Serial.available(); ++indice) {
    const auto resultado = monitor.recibir(static_cast<char>(Serial.read()));
    if (resultado == MonitorSerie::Resultado::LISTO) procesarComando(monitor.linea());
    else if (resultado == MonitorSerie::Resultado::INVALIDO)
      registrarLinea("[ERROR] Linea descartada por longitud excesiva o caracteres invalidos.");
  }
#if ESPNOW_HABILITADO
  enlaceControl.actualizar();
#else
  controlador.actualizar();
#endif
  indicadoresLocales.actualizarEstado(controlador.estadoCerrojo(), controlador.estadoPuerta());
  indicadoresLocales.actualizar();
#if !MODO_SIMULACION
  servo.actualizar();
#endif
#if PUBLICACION_AWS_HABILITADA
  telemetriaAWS.observar({controlador.estadoPuerta(), controlador.estadoCerrojo(), controlador.modoOperacion(),
                        controlador.segundosAutocierre()});
#endif
}
