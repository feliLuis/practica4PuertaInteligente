#ifdef DIAGNOSTICO_INTEGRACION
#include <Arduino.h>
#include <esp_system.h>
#include "CanalConfiable.h"
#include "ConfiguracionEspNow.h"
#include "RegistroSerie.h"
#include "TelemetriaAWS.h"
#include "recursos_aws.h"
#ifdef SG90_BANCO
#include "CacheAutorizacionesRFID.h"
#include "IndicadoresLocales.h"
#include "ServoCerradura.h"
#include "configuracion.h"
#include <sys/time.h>
#endif
#ifdef DEMO_INTEGRAL
#include "ControladorCerradura.h"
#include "MonitorSerie.h"
#if __has_include("tarjetas_laboratorio.local.h")
#include "tarjetas_laboratorio.local.h"
#endif
#endif

namespace {
using EstadoReed = Protocolo::EstadoPuerta;
constexpr uint32_t SEGUNDOS_AUTOCIERRE = 10;
constexpr ModoOperacion MODO = ModoOperacion::AUTOMATICO;
#ifdef SG90_BANCO
constexpr char ETIQUETA_DEMO[] = "BANCO";
constexpr char ETIQUETA_RFID[] = "BANCO-RFID";
constexpr char DESCRIPCION_PRUEBA[] = "Prueba fisica con PWM real";
constexpr char DESCRIPCION_EVENTO[] = "de control";
#else
constexpr char ETIQUETA_DEMO[] = "DEMO";
constexpr char ETIQUETA_RFID[] = "LAB-RFID";
constexpr char DESCRIPCION_PRUEBA[] = "Simulacion local";
constexpr char DESCRIPCION_EVENTO[] = "simulado";
#endif
static_assert(ESPNOW_CANAL == RecursosAWS::CANAL_ESP_NOW,
    "Los canales ESP-NOW y AWS deben coincidir.");

EnlaceEspNow enlace(configuracionEspNow());
CanalConfiable canal(enlace, esp_random() | 1U);
TelemetriaAWS telemetria;
EstadoReed puerta = EstadoReed::DESCONOCIDO;
bool enlaceIniciado = false;
uint32_t ultimaLectura = 0;
uint32_t ultimoResumen = 0;
uint32_t lecturas = 0;
uint32_t secuencia = 0;

#ifdef DEMO_INTEGRAL
ControladorCerradura simulador(true, false);
MonitorSerie monitor;
const char* tarjetaPendiente = nullptr;
uint32_t solicitudRFID = 0;
uint32_t inicioRFID = 0;
constexpr uint32_t PLAZO_RFID_MS = 16000;
#ifdef SG90_BANCO
static_assert(Configuracion::ANGULO_DESBLOQUEO == 90, "El SG90 de banco requiere el destino de 90 grados.");
ServoCerradura servoBanco(Configuracion::PIN_SERVO, Configuracion::DESCONEXION_SERVO_MS);
IndicadoresLocales indicadoresLocales;
CacheAutorizacionesRFID cacheAutorizacionesRFID;
bool servoBancoListo = false;
ContenidoAWS::BancoRFID estadoBanco;
uint32_t capturaMarcaRFID = 0;
bool marcaRFIDPendiente = false;
uint32_t capturaMarcaServo = 0;
bool marcaServoPendiente = false;
char ultimoIdVoz[96]{};
bool pruebaServoBancoActiva = false;
uint8_t etapaPruebaServoBanco = 0;
uint32_t inicioEtapaServoBanco = 0;
constexpr uint32_t PLAZO_ETAPA_PRUEBA_SERVO_MS = 1200;

int64_t marcaTiempoBanco() {
  timeval reloj{};
  gettimeofday(&reloj, nullptr);
  return reloj.tv_sec >= 1704067200
      ? static_cast<int64_t>(reloj.tv_sec) * 1000 + reloj.tv_usec / 1000 : 0;
}

void resolverMarcaBanco(int64_t& marca, uint32_t capturadaMs, bool& pendiente) {
  if (!pendiente) return;
  marca = ContenidoAWS::reconstruirMarca(marca, capturadaMs, millis(), marcaTiempoBanco());
  if (marca > 0) pendiente = false;
}

void resolverMarcasBanco() {
  resolverMarcaBanco(estadoBanco.marcaTiempo, capturaMarcaRFID, marcaRFIDPendiente);
  resolverMarcaBanco(estadoBanco.marcaTiempoServo, capturaMarcaServo, marcaServoPendiente);
}

void encolarEventoPWM(int angulo, const char* motivo) {
  Evento evento{};
  evento.origen = Origen::BORDE;
  evento.tipo = TipoEvento::SOLICITUD;
  evento.resultado = ResultadoEvento::EJECUTADO;
  evento.estadoPuerta = puerta;
  evento.estadoCerrojo = EstadoCerrojo::DESCONOCIDO;
  evento.modoOperacion = MODO;
  evento.secuencia = ++secuencia;
  snprintf(evento.motivo, sizeof(evento.motivo), "orden_pwm_%d_emitida_%s", angulo, motivo);
  telemetria.registrar(evento, SEGUNDOS_AUTOCIERRE);
}

bool ordenarServoBanco(int angulo, const char* motivo) {
  const bool emitida = servoBancoListo && servoBanco.moverA(angulo);
  registrarSerie("[SG90-BANCO] motivo=%s angulo=%d pulsoUs=%d resultado=%s.\n",
                 motivo, angulo, static_cast<int>(map(angulo, 0, 180, DEFAULT_uS_LOW, DEFAULT_uS_HIGH)),
                 emitida ? "orden_emitida" : "fallo");
  if (!emitida) return false;
  estadoBanco.posicionOrdenadaSG90 = angulo;
  estadoBanco.marcaTiempoServo = marcaTiempoBanco();
  capturaMarcaServo = millis();
  marcaServoPendiente = estadoBanco.marcaTiempoServo == 0;
  encolarEventoPWM(angulo, motivo);
  return true;
}

void iniciarPruebaServoBanco() {
  if (!servoBancoListo) {
    registrarLinea("[SG90-BANCO] Prueba no disponible: servo no inicializado.");
    return;
  }
  pruebaServoBancoActiva = true;
  etapaPruebaServoBanco = 0;
  inicioEtapaServoBanco = millis();
  ordenarServoBanco(Configuracion::ANGULO_BLOQUEO, "prueba_inicio_0");
}

void actualizarPruebaServoBanco() {
  if (!pruebaServoBancoActiva || millis() - inicioEtapaServoBanco < PLAZO_ETAPA_PRUEBA_SERVO_MS) return;
  inicioEtapaServoBanco = millis();
  if (etapaPruebaServoBanco == 0) {
    ordenarServoBanco(Configuracion::ANGULO_DESBLOQUEO, "prueba_desplazamiento_90");
    etapaPruebaServoBanco = 1;
  } else if (etapaPruebaServoBanco == 1) {
    ordenarServoBanco(Configuracion::ANGULO_BLOQUEO, "prueba_retorno_0");
    etapaPruebaServoBanco = 2;
  } else {
    pruebaServoBancoActiva = false;
    registrarLinea("[SG90-BANCO] Prueba de desplazamiento y retorno completada; posicion mecanica no confirmada.");
  }
}
#endif

void encolarEventoRFID(TipoEvento tipo, const char* alias, bool ejecutado, const char* motivo) {
  Evento evento{};
  evento.origen = Origen::RFID;
  evento.tipo = tipo;
  evento.resultado = ejecutado ? ResultadoEvento::EJECUTADO : ResultadoEvento::RECHAZADO;
  evento.estadoPuerta = puerta;
  evento.estadoCerrojo = EstadoCerrojo::DESCONOCIDO;
  evento.modoOperacion = MODO;
  evento.secuencia = ++secuencia;
  snprintf(evento.motivo, sizeof(evento.motivo), "%s", motivo);
  if (alias) snprintf(evento.idCredencial, sizeof(evento.idCredencial), "%s", alias);
  telemetria.registrar(evento, SEGUNDOS_AUTOCIERRE);
}

#ifdef SG90_BANCO
void encolarEventoVoz(TipoEvento tipo, bool ejecutado, const char* motivo) {
  Evento evento{};
  evento.origen = Origen::VOZ;
  evento.tipo = tipo;
  evento.resultado = ejecutado ? ResultadoEvento::EJECUTADO : ResultadoEvento::RECHAZADO;
  evento.estadoPuerta = puerta;
  evento.estadoCerrojo = simulador.estadoCerrojo();
  evento.modoOperacion = simulador.modoOperacion();
  evento.secuencia = ++secuencia;
  snprintf(evento.motivo, sizeof(evento.motivo), "%s", motivo);
  telemetria.registrar(evento, simulador.segundosAutocierre());
}

void procesarOrdenVoz(const TelemetriaAWS::OrdenDelta& orden) {
  if (!orden.id[0] || strcmp(orden.id, ultimoIdVoz) == 0) return;
  const int64_t ahora = marcaTiempoBanco();
  if (ahora && orden.venceEn <= ahora) {
    snprintf(ultimoIdVoz, sizeof(ultimoIdVoz), "%s", orden.id);
    telemetria.limpiarOrden(orden.version);
    registrarSerie("[VOZ] Orden vencida descartada id=%s.\n", orden.id);
    return;
  }
  const Resultado resultado = simulador.procesarAccion(Accion::DESBLOQUEAR, Origen::VOZ);
  bool emitida = resultado.resultado == ResultadoEvento::EJECUTADO;
  if (strcmp(resultado.motivo, "sin_cambio") == 0)
    emitida = ordenarServoBanco(Configuracion::ANGULO_DESBLOQUEO, "voz_sin_cambio");
  snprintf(ultimoIdVoz, sizeof(ultimoIdVoz), "%s", orden.id);
  encolarEventoVoz(TipoEvento::DESBLOQUEO, emitida,
                   emitida ? "orden_sg90_90_emitida" : "fallo_orden_sg90");
  if (!telemetria.limpiarOrden(orden.version))
    registrarLinea("[VOZ] No se pudo limpiar la orden aplicada del Shadow.");
  registrarLinea(emitida ? "[VOZ] Orden de 90 grados emitida."
                         : "[VOZ] No se pudo emitir la orden de 90 grados.");
}
#endif

void registrarRFID(const char* alias, bool autorizada, const char* motivo) {
#ifdef SG90_BANCO
  using Alias = ContenidoAWS::AliasBanco;
  estadoBanco.alias = !alias ? Alias::DESCONOCIDA :
                      strcmp(alias, "tarjeta-1") == 0 ? Alias::TARJETA_1 : Alias::TARJETA_2;
  estadoBanco.autorizada = autorizada;
  estadoBanco.marcaTiempo = marcaTiempoBanco();
  capturaMarcaRFID = millis();
  marcaRFIDPendiente = estadoBanco.marcaTiempo == 0;
  if (!alias) alias = "desconocida";
#endif
  encolarEventoRFID(TipoEvento::ACCESO, alias, autorizada, motivo);
#ifdef SG90_BANCO
  if (autorizada) indicadoresLocales.patronAutorizado();
  else indicadoresLocales.patronDenegado();
#endif
  registrarSerie("[%s] alias=%s autorizada=%u motivo=%s.\n", ETIQUETA_RFID,
                 alias ? alias : "desconocida", static_cast<unsigned>(autorizada), motivo);
}

#ifdef SG90_BANCO
void aplicarDesbloqueoRFID(const char* alias) {
  const Resultado resultado = simulador.procesarAccion(Accion::DESBLOQUEAR, Origen::RFID);
  bool emitida = resultado.resultado == ResultadoEvento::EJECUTADO;
  if (strcmp(resultado.motivo, "sin_cambio") == 0)
    emitida = ordenarServoBanco(Configuracion::ANGULO_DESBLOQUEO, "rfid_sin_cambio");
  encolarEventoRFID(TipoEvento::SOLICITUD, alias, emitida,
                    emitida ? "orden_sg90_90_emitida" : "fallo_orden_sg90");
  registrarLinea(emitida ? "[SG90-BANCO] Orden de 90 grados emitida."
                         : "[SG90-BANCO] Fallo al emitir la orden de 90 grados.");
}

bool autorizarDesdeCacheRFID(const char* alias) {
  if (!cacheAutorizacionesRFID.vigente(alias, millis())) return false;
  registrarRFID(alias, true, "autorizacion_cache_offline");
  aplicarDesbloqueoRFID(alias);
  return true;
}
#endif

void recibirRespuestaRFID(const char* respuesta) {
  const char* separador = strchr(respuesta, ' ');
  if (!tarjetaPendiente || !separador || separador - respuesta >= 11 ||
      millis() - inicioRFID >= PLAZO_RFID_MS) return;
  char numero[11]{};
  memcpy(numero, respuesta, separador - respuesta);
  uint32_t id;
  if (!MonitorSerie::interpretarSinSigno(numero, id) || id != solicitudRFID) return;
  const char* motivo = separador + 1;
  const bool autorizada = strcmp(motivo, "credencial_activa") == 0;
  const bool denegacionDefinitiva = strcmp(motivo, "credencial_revocada") == 0 ||
      strcmp(motivo, "credencial_inexistente") == 0 ||
      strcmp(motivo, "credencial_vencida") == 0;
  const bool errorComunicacion = strcmp(motivo, "error_comunicacion") == 0;
  if (!autorizada && !denegacionDefinitiva && !errorComunicacion) motivo = "respuesta_invalida";
  const char* alias = tarjetaPendiente;
  tarjetaPendiente = nullptr;
#ifdef SG90_BANCO
  if (autorizada) cacheAutorizacionesRFID.registrar(alias, millis());
  else if (denegacionDefinitiva) cacheAutorizacionesRFID.invalidar(alias);
  if (!autorizada && errorComunicacion && autorizarDesdeCacheRFID(alias)) return;
#endif
  registrarRFID(alias, autorizada, motivo);
#ifdef SG90_BANCO
  if (autorizada) aplicarDesbloqueoRFID(alias);
#endif
}

void consultarTarjeta(const Protocolo::Mensaje& mensaje) {
  const char* alias = nullptr;
#if __has_include("tarjetas_laboratorio.local.h")
  if (mensaje.longitudUID == sizeof(TARJETA_LAB_1)) {
    if (memcmp(mensaje.uid, TARJETA_LAB_1, sizeof(TARJETA_LAB_1)) == 0) alias = "tarjeta-1";
    else if (memcmp(mensaje.uid, TARJETA_LAB_2, sizeof(TARJETA_LAB_2)) == 0) alias = "tarjeta-2";
  }
#else
  (void)mensaje;
#endif
  if (!alias || tarjetaPendiente) {
    registrarRFID(alias, false, alias ? "consulta_ocupada" : "credencial_desconocida");
    return;
  }
  tarjetaPendiente = alias;
  solicitudRFID = esp_random();
  inicioRFID = millis();
  if (!telemetria.solicitarRFID(solicitudRFID, alias)) {
    tarjetaPendiente = nullptr;
#ifdef SG90_BANCO
    if (!autorizarDesdeCacheRFID(alias))
      registrarRFID(alias, false, "error_comunicacion");
#else
    registrarRFID(alias, false, "error_comunicacion");
#endif
  }
}

void registrarResultado(const Resultado& resultado) {
  registrarSerie("[%s] %s motivo=%s.\n", ETIQUETA_DEMO,
                 resultado.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado",
                 resultado.motivo);
}

void procesarConsola() {
  for (unsigned i = 0; i < 64 && Serial.available(); ++i) {
    const auto estado = monitor.recibir(static_cast<char>(Serial.read()));
    if (estado == MonitorSerie::Resultado::INVALIDO) {
      registrarSerie("[%s] Entrada invalida.", ETIQUETA_DEMO);
      continue;
    }
    if (estado != MonitorSerie::Resultado::LISTO) continue;
    const char* comando = monitor.linea();
    if (strcmp(comando, "cerrar") == 0) {
      registrarResultado(simulador.procesarAccion(Accion::BLOQUEAR, Origen::DIAGNOSTICO));
    } else if (strcmp(comando, "modo manual") == 0) {
      registrarResultado(simulador.establecerModo(ModoOperacion::MANUAL, Origen::DIAGNOSTICO));
    } else if (strcmp(comando, "modo automatico") == 0) {
      registrarResultado(simulador.establecerModo(ModoOperacion::AUTOMATICO, Origen::DIAGNOSTICO));
    } else if (strcmp(comando, "modo bloqueado") == 0) {
      registrarResultado(simulador.establecerModo(ModoOperacion::BLOQUEADO, Origen::DIAGNOSTICO));
    } else if (strncmp(comando, "autocierre ", 11) == 0) {
      uint32_t segundos;
      if (MonitorSerie::interpretarSinSigno(comando + 11, segundos))
        registrarResultado(simulador.establecerAutocierre(segundos, Origen::DIAGNOSTICO));
      else
        registrarSerie("[%s] Intervalo invalido.", ETIQUETA_DEMO);
#ifdef SG90_BANCO
    } else if (strcmp(comando, "servo 0") == 0) {
      ordenarServoBanco(Configuracion::ANGULO_BLOQUEO, "consola_0");
    } else if (strcmp(comando, "servo 90") == 0) {
      ordenarServoBanco(Configuracion::ANGULO_DESBLOQUEO, "consola_90");
    } else if (strcmp(comando, "servo prueba") == 0) {
      iniciarPruebaServoBanco();
#endif
    } else {
#ifdef SG90_BANCO
      registrarSerie("[%s] Comandos: cerrar, modo manual|automatico|bloqueado, autocierre 5..120, servo 0|90|prueba.", ETIQUETA_DEMO);
#else
      registrarSerie("[%s] Comandos: cerrar, modo manual|automatico|bloqueado, autocierre 5..120.", ETIQUETA_DEMO);
#endif
    }
  }
}
#endif

void registrarSensor(TipoEvento tipo, const char* motivo) {
  Evento evento{};
  evento.origen = Origen::BORDE;
  evento.tipo = tipo;
  evento.resultado = puerta == EstadoReed::DESCONOCIDO
                         ? ResultadoEvento::RECHAZADO : ResultadoEvento::EJECUTADO;
  evento.estadoPuerta = puerta;
  evento.estadoCerrojo = EstadoCerrojo::DESCONOCIDO;
  evento.modoOperacion = MODO;
  evento.secuencia = ++secuencia;
  snprintf(evento.motivo, sizeof(evento.motivo), "%s", motivo);
  telemetria.registrar(evento, SEGUNDOS_AUTOCIERRE);
  registrarSerie("[REED] %s estadoPuerta=%s.\n", motivo, Protocolo::nombre(puerta));
}

void invalidarLectura(const char* motivo) {
#ifdef DEMO_INTEGRAL
  simulador.invalidarSensor(Origen::DIAGNOSTICO);
#endif
  if (puerta == EstadoReed::DESCONOCIDO) return;
  puerta = EstadoReed::DESCONOCIDO;
  registrarSensor(TipoEvento::SENSOR, motivo);
}

void recibir(const Protocolo::Mensaje& mensaje) {
#ifdef DEMO_INTEGRAL
  if (mensaje.tipo == Protocolo::Tipo::SOLICITUD_SALIDA) {
#ifdef SG90_BANCO
    const Resultado resultado = simulador.procesarSolicitudSalida();
    registrarSerie("[SALIDA] resultado=%s motivo=%s.\n",
                   resultado.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado",
                   resultado.motivo);
#endif
    return;
  }
  if (mensaje.tipo == Protocolo::Tipo::RFID_PRESENTADO) {
    consultarTarjeta(mensaje);
    return;
  }
#endif
  if (mensaje.tipo != Protocolo::Tipo::ESTADO_REED && mensaje.tipo != Protocolo::Tipo::LATIDO)
    return;
  if (mensaje.estadoPuerta == EstadoReed::DESCONOCIDO) {
    invalidarLectura("lectura_reed_no_disponible");
    return;
  }
  ++lecturas;
  ultimaLectura = millis();
#ifdef DEMO_INTEGRAL
  simulador.actualizarPuerta(mensaje.estadoPuerta, Origen::DIAGNOSTICO);
#endif
  if (mensaje.estadoPuerta == puerta) return;
  const bool recuperado = puerta == EstadoReed::DESCONOCIDO;
  puerta = mensaje.estadoPuerta;
  registrarSensor(recuperado ? TipoEvento::SENSOR : TipoEvento::PUERTA,
                  recuperado ? "sensor_conectado" :
                  puerta == EstadoReed::ABIERTA ? "puerta_abierta" : "puerta_cerrada");
}
}

void setup() {
  Serial.begin(115200);
#ifdef SG90_BANCO
  indicadoresLocales.iniciar();
#endif
#ifdef DEMO_INTEGRAL
#ifdef SG90_BANCO
  simulador.alMover([](Accion accion) {
    if (!servoBancoListo) return false;
    const bool desbloquear = accion == Accion::DESBLOQUEAR;
    return ordenarServoBanco(desbloquear ? Configuracion::ANGULO_DESBLOQUEO : Configuracion::ANGULO_BLOQUEO,
                             desbloquear ? "desbloqueo_control" : "bloqueo_control");
  });
#else
  simulador.alMover([](Accion) { return true; });
#endif
  simulador.alOcurrirEvento([](const Evento& evento) {
    registrarSerie("[%s] Evento %s resultado=%s motivo=%s.\n", ETIQUETA_DEMO, DESCRIPCION_EVENTO,
                   evento.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado",
                   evento.motivo);
#ifdef SG90_BANCO
    if (evento.tipo == TipoEvento::PUERTA &&
        strcmp(evento.motivo, "puerta_abierta_prolongada") == 0) {
      indicadoresLocales.iniciarAlertaPuertaAbierta();
      Evento eventoFisico = evento;
      eventoFisico.simulado = false;
      telemetria.registrar(eventoFisico, simulador.segundosAutocierre());
    }
    if (evento.tipo == TipoEvento::ACCESO && evento.origen == Origen::BORDE &&
        evento.resultado == ResultadoEvento::EJECUTADO &&
        strcmp(evento.motivo, "salida_sensor") == 0) {
      indicadoresLocales.patronAutorizado();
      Evento eventoFisico = evento;
      eventoFisico.simulado = false;
      telemetria.registrar(eventoFisico, simulador.segundosAutocierre());
    }
#endif
  });
  simulador.alSolicitarBloqueo([](Origen origen) {
    registrarResultado(simulador.procesarAccion(Accion::BLOQUEAR, origen));
  });
  registrarSerie("[%s] %s. Autocierre inicial=%lu s pendiente=%s.\n", ETIQUETA_DEMO, DESCRIPCION_PRUEBA,
                 static_cast<unsigned long>(simulador.segundosAutocierre()),
                 simulador.autocierrePendiente() ? "activo" : "inactivo");
  registrarSerie("[%s] Escribe ayuda para listar comandos.", ETIQUETA_DEMO);
#endif
  canal.alRecibirMensaje(recibir);
  canal.alCambiarSesion([](uint32_t, uint32_t) { invalidarLectura("sesion_sensor_cambiada"); });
  enlaceIniciado = canal.iniciar();
  if (!enlaceIniciado) {
    registrarLinea("[ESP-NOW] No se pudo iniciar el enlace Reed.");
    return;
  }
  if (!telemetria.iniciar(ESPNOW_CANAL))
    registrarLinea("[AWS] Telemetria deshabilitada; el diagnostico Reed sigue activo.");
#ifdef SG90_BANCO
  estadoBanco.activo = true;
  servoBancoListo = servoBanco.iniciar();
  if (!servoBancoListo) registrarLinea("[SG90-BANCO] GPIO no valido.");
  else ordenarServoBanco(Configuracion::ANGULO_BLOQUEO, "inicializacion_0");
#endif
}

void loop() {
  if (enlaceIniciado) {
    canal.actualizar();
    const uint32_t ahora = millis();
    if (ahora - ultimaLectura >= CanalConfiable::ESPERA_ENLACE_MS)
      invalidarLectura("sensor_sin_conexion");
#ifdef SG90_BANCO
    resolverMarcasBanco();
#endif
    telemetria.observar({puerta, EstadoCerrojo::DESCONOCIDO, MODO, SEGUNDOS_AUTOCIERRE
#ifdef SG90_BANCO
                         , estadoBanco
#endif
    });
    if (ahora - ultimoResumen >= 5000) {
      ultimoResumen = ahora;
      registrarSerie("[ESP-NOW] enlace=%s Reed=%s lecturas=%lu entregas=%lu.\n",
                     canal.enLinea() ? "activo" : "sin_trafico",
                     Protocolo::nombre(puerta), static_cast<unsigned long>(lecturas),
                     static_cast<unsigned long>(canal.estadisticas().entregados));
    }
  }
#ifdef DEMO_INTEGRAL
  procesarConsola();
  TelemetriaAWS::RespuestaRFID respuesta{};
  while (telemetria.recibirRFID(respuesta)) recibirRespuestaRFID(respuesta.texto);
#ifdef SG90_BANCO
  TelemetriaAWS::OrdenDelta orden{};
  while (telemetria.recibirOrden(orden)) procesarOrdenVoz(orden);
#endif
  if (tarjetaPendiente && millis() - inicioRFID >= PLAZO_RFID_MS) {
    const char* alias = tarjetaPendiente;
    tarjetaPendiente = nullptr;
#ifdef SG90_BANCO
    if (!autorizarDesdeCacheRFID(alias))
      registrarRFID(alias, false, "tiempo_agotado");
#else
    registrarRFID(alias, false, "tiempo_agotado");
#endif
  }
  simulador.actualizar();
#endif
#ifdef SG90_BANCO
  indicadoresLocales.actualizarEstado(simulador.estadoCerrojo(), simulador.estadoPuerta());
  indicadoresLocales.actualizar();
  servoBanco.actualizar();
  actualizarPruebaServoBanco();
#endif
  delay(5);
}
#endif
