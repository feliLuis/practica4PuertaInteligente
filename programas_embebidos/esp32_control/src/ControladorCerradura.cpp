#include "ControladorCerradura.h"

#include "configuracion.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

ControladorCerradura::ControladorCerradura(bool simulado, bool cargarCredencialesLocales)
  : estadoCerrojo_(EstadoCerrojo::DESCONOCIDO), modoOperacion_(ModoOperacion::AUTOMATICO),
    estadoPuerta_(Protocolo::EstadoPuerta::DESCONOCIDO), ultimaSenalSensor_(0),
    segundosAutocierre_(Configuracion::SEGUNDOS_AUTOCIERRE_PREDETERMINADOS), autocierreIniciadoEn_(0),
    duracionAutocierreMs_(0), puertaAbiertaDesde_(0), secuenciaEvento_(0), sensorTieneDatos_(false),
    autocierreActivo_(false), temporizadorPuertaAbiertaActivo_(false), alertaPuertaAbiertaEmitida_(false),
    puertaSeAbrioDesbloqueado_(false), confirmacionBloqueoPendiente_(false), simulado_(simulado) {
  if (!cargarCredencialesLocales) return;
  credenciales_.agregar(Configuracion::UID_TARJETA, Configuracion::LONGITUD_UID_TARJETA,
                   Accion::DESBLOQUEAR, Configuracion::ID_TARJETA);
  credenciales_.agregar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO,
                   Accion::DESBLOQUEAR, Configuracion::ID_LLAVERO);
}

void ControladorCerradura::alOcurrirEvento(std::function<void(const Evento&)> funcionNotificacion) {
  funcionEvento_ = funcionNotificacion;
}

void ControladorCerradura::alMover(std::function<bool(Accion)> funcionNotificacion) {
  funcionMovimiento_ = funcionNotificacion;
}

void ControladorCerradura::alSolicitarBloqueo(std::function<void(Origen)> funcionNotificacion) {
  funcionSolicitudBloqueo_ = funcionNotificacion;
}

void ControladorCerradura::emitir(Origen origen, TipoEvento tipo, bool ejecutado,
                          const char* motivo, const char* idCredencial) {
  Evento evento{};
  evento.secuencia = ++secuenciaEvento_;
  evento.origen = origen;
  evento.tipo = tipo;
  evento.resultado = ejecutado ? ResultadoEvento::EJECUTADO : ResultadoEvento::RECHAZADO;
  snprintf(evento.motivo, sizeof(evento.motivo), "%s", motivo);
  snprintf(evento.idCredencial, sizeof(evento.idCredencial), "%s",
           idCredencial == nullptr ? "" : idCredencial);
  evento.estadoPuerta = estadoPuerta();
  evento.estadoCerrojo = estadoCerrojo_;
  evento.modoOperacion = modoOperacion_;
  evento.simulado = simulado_;
  if (funcionEvento_) funcionEvento_(evento);
}

void ControladorCerradura::cancelarAutocierre() { autocierreActivo_ = false; }

void ControladorCerradura::cancelarAlertaPuertaAbierta() {
  temporizadorPuertaAbiertaActivo_ = false;
  alertaPuertaAbiertaEmitida_ = false;
}

bool ControladorCerradura::tieneDatosRecientesSensor() const {
  return sensorTieneDatos_ &&
    static_cast<uint32_t>(millis() - ultimaSenalSensor_) < Configuracion::ESPERA_SENSOR_MS;
}

void ControladorCerradura::comprobarVigenciaSensor() {
  if (!sensorTieneDatos_ || tieneDatosRecientesSensor()) return;
  sensorTieneDatos_ = false;
  estadoPuerta_ = Protocolo::EstadoPuerta::DESCONOCIDO;
  puertaSeAbrioDesbloqueado_ = false;
  cancelarAutocierre();
  cancelarAlertaPuertaAbierta();
  emitir(Origen::BORDE, TipoEvento::SENSOR, false, "sensor_sin_conexion");
}

void ControladorCerradura::establecerConfirmacionBloqueo(bool pendiente) {
  confirmacionBloqueoPendiente_ = pendiente;
  if (pendiente) cancelarAutocierre();
}

void ControladorCerradura::evaluarAutocierre(bool reiniciar) {
  if (confirmacionBloqueoPendiente_) return;
  if (modoOperacion_ != ModoOperacion::AUTOMATICO || estadoCerrojo_ != EstadoCerrojo::DESBLOQUEADO ||
      !tieneDatosRecientesSensor() || estadoPuerta_ != Protocolo::EstadoPuerta::CERRADA) {
    cancelarAutocierre();
    return;
  }
  if (reiniciar || !autocierreActivo_) {
    autocierreIniciadoEn_ = millis();
    const uint32_t segundos = puertaSeAbrioDesbloqueado_
      ? Configuracion::SEGUNDOS_RELOCK_TRAS_CIERRE : segundosAutocierre_;
    duracionAutocierreMs_ = segundos * 1000UL;
    autocierreActivo_ = true;
    emitir(Origen::BORDE, TipoEvento::AUTOCIERRE, true, "temporizador_autocierre_iniciado");
  }
}

void ControladorCerradura::evaluarAlertaPuertaAbierta() {
  if (!tieneDatosRecientesSensor() || estadoPuerta_ != Protocolo::EstadoPuerta::ABIERTA) {
    cancelarAlertaPuertaAbierta();
    return;
  }
  if (!temporizadorPuertaAbiertaActivo_) {
    puertaAbiertaDesde_ = millis();
    temporizadorPuertaAbiertaActivo_ = true;
    alertaPuertaAbiertaEmitida_ = false;
  }
  if (!alertaPuertaAbiertaEmitida_ &&
      static_cast<uint32_t>(millis() - puertaAbiertaDesde_) >= Configuracion::PUERTA_ABIERTA_ALERTA_MS) {
    alertaPuertaAbiertaEmitida_ = true;
    emitir(Origen::BORDE, TipoEvento::PUERTA, true, "puerta_abierta_prolongada");
  }
}

bool ControladorCerradura::actualizarPuerta(Protocolo::EstadoPuerta nuevoEstadoPuerta, Origen origen) {
  comprobarVigenciaSensor();
  if (nuevoEstadoPuerta != Protocolo::EstadoPuerta::ABIERTA &&
      nuevoEstadoPuerta != Protocolo::EstadoPuerta::CERRADA) return false;

  const bool recuperado = !sensorTieneDatos_;
  const bool cambio = estadoPuerta_ != nuevoEstadoPuerta;
  ultimaSenalSensor_ = millis();
  sensorTieneDatos_ = true;
  estadoPuerta_ = nuevoEstadoPuerta;
  if (cambio && nuevoEstadoPuerta == Protocolo::EstadoPuerta::ABIERTA &&
      estadoCerrojo_ == EstadoCerrojo::DESBLOQUEADO) {
    puertaSeAbrioDesbloqueado_ = true;
  }
  if (recuperado) emitir(origen, TipoEvento::SENSOR, true, "sensor_conectado");
  if (cambio) emitir(origen, TipoEvento::PUERTA, true,
                    nuevoEstadoPuerta == Protocolo::EstadoPuerta::ABIERTA ? "puerta_abierta" : "puerta_cerrada");
  evaluarAutocierre(); // Actualizar la misma lectura no reinicia el temporizador.
  evaluarAlertaPuertaAbierta();
  return true;
}

bool ControladorCerradura::recibirLatido(Protocolo::EstadoPuerta lectura, Origen origen) {
  return actualizarPuerta(lectura, origen);
}

void ControladorCerradura::invalidarSensor(Origen origen) {
  const bool estabaConectado = sensorTieneDatos_;
  sensorTieneDatos_ = false;
  estadoPuerta_ = Protocolo::EstadoPuerta::DESCONOCIDO;
  puertaSeAbrioDesbloqueado_ = false;
  cancelarAutocierre();
  cancelarAlertaPuertaAbierta();
  if (estabaConectado) emitir(origen, TipoEvento::SENSOR, false, "sesion_sensor_cambiada");
}

Resultado ControladorCerradura::ejecutarAccion(Accion accion, Origen origen,
                                     const char* idCredencial, bool comprobarSensor) {
  if (comprobarSensor)
    comprobarVigenciaSensor();
  if (accion != Accion::BLOQUEAR && accion != Accion::DESBLOQUEAR)
    return {ResultadoEvento::RECHAZADO, "accion_invalida"};
  if (accion == Accion::DESBLOQUEAR && modoOperacion_ == ModoOperacion::BLOQUEADO)
    return {ResultadoEvento::RECHAZADO, "modo_bloqueado"};
  if (accion == Accion::BLOQUEAR) {
    if (!tieneDatosRecientesSensor()) return {ResultadoEvento::RECHAZADO, "datos_sensor_no_disponibles"};
    if (estadoPuerta_ != Protocolo::EstadoPuerta::CERRADA)
      return {ResultadoEvento::RECHAZADO, "puerta_no_cerrada"};
  }

  const EstadoCerrojo destino = accion == Accion::BLOQUEAR
    ? EstadoCerrojo::BLOQUEADO : EstadoCerrojo::DESBLOQUEADO;
  if (estadoCerrojo_ == destino) {
    if (accion == Accion::BLOQUEAR) puertaSeAbrioDesbloqueado_ = false;
    return {ResultadoEvento::EJECUTADO, "sin_cambio"};
  }
  if (!funcionMovimiento_ || !funcionMovimiento_(accion))
    return {ResultadoEvento::RECHAZADO, "fallo_orden_servo"};

  // La función de notificación confirma la emisión de la orden. No hay sensor de posición del pestillo.
  estadoCerrojo_ = destino;
  if (accion == Accion::BLOQUEAR) puertaSeAbrioDesbloqueado_ = false;
#ifdef SG90_BANCO
  const char* motivoMovimiento = "movimiento_ordenado_sin_confirmacion";
#else
  const char* motivoMovimiento = simulado_ ? "movimiento_simulado" : "orden_pwm_emitida";
#endif
  emitir(origen, accion == Accion::BLOQUEAR ? TipoEvento::BLOQUEO : TipoEvento::DESBLOQUEO,
         true, motivoMovimiento, idCredencial);
  evaluarAutocierre();
  return {ResultadoEvento::EJECUTADO, "ok"};
}

Resultado ControladorCerradura::procesarAccion(Accion accion, Origen origen) {
  const Resultado resultado = ejecutarAccion(accion, origen, nullptr);
  if (strcmp(resultado.motivo, "ok") != 0)
    emitir(origen, TipoEvento::SOLICITUD, resultado.resultado == ResultadoEvento::EJECUTADO,
           resultado.motivo);
  return resultado;
}

Resultado ControladorCerradura::procesarSolicitudSalida() {
  if (modoOperacion_ != ModoOperacion::AUTOMATICO)
    return {ResultadoEvento::RECHAZADO,
            modoOperacion_ == ModoOperacion::BLOQUEADO ? "modo_bloqueado" : "modo_no_automatico"};
  if (estadoPuerta_ == Protocolo::EstadoPuerta::ABIERTA && tieneDatosRecientesSensor())
    return {ResultadoEvento::RECHAZADO, "puerta_abierta"};
  if (estadoCerrojo_ == EstadoCerrojo::DESBLOQUEADO)
    return {ResultadoEvento::EJECUTADO, "sin_cambio"};

  const Resultado resultado =
      ejecutarAccion(Accion::DESBLOQUEAR, Origen::BORDE, nullptr, false);
  if (resultado.resultado == ResultadoEvento::EJECUTADO &&
      strcmp(resultado.motivo, "ok") == 0)
    emitir(Origen::BORDE, TipoEvento::ACCESO, true, "salida_sensor");
  return resultado;
}

Resultado ControladorCerradura::procesarUID(const uint8_t* uid, uint8_t longitud, Origen origen) {
  comprobarVigenciaSensor();
  Accion accion;
  const char* idCredencial = nullptr;
  Resultado resultado{ResultadoEvento::RECHAZADO, "uid_desconocido"};
  if (credenciales_.buscar(uid, longitud, accion, idCredencial))
    resultado = ejecutarAccion(accion, origen, idCredencial);
  // Emite un evento de acceso por presentacion y un evento de bloqueo o desbloqueo solo para una orden nueva.
  emitir(origen, TipoEvento::ACCESO, resultado.resultado == ResultadoEvento::EJECUTADO,
         resultado.resultado == ResultadoEvento::EJECUTADO ? "credencial_autorizada" : resultado.motivo,
         idCredencial);
  return resultado;
}

Resultado ControladorCerradura::establecerModo(ModoOperacion nuevoModo, Origen origen) {
  comprobarVigenciaSensor();
  if (nuevoModo != ModoOperacion::MANUAL && nuevoModo != ModoOperacion::AUTOMATICO && nuevoModo != ModoOperacion::BLOQUEADO) {
    emitir(origen, TipoEvento::MODO, false, "modo_invalido");
    return {ResultadoEvento::RECHAZADO, "modo_invalido"};
  }
  if (modoOperacion_ == nuevoModo) return {ResultadoEvento::EJECUTADO, "sin_cambio"};
  puertaSeAbrioDesbloqueado_ = false;
  modoOperacion_ = nuevoModo;
  emitir(origen, TipoEvento::MODO, true, "modo_actualizado");
  evaluarAutocierre();
  return {ResultadoEvento::EJECUTADO, "modo_actualizado"};
}

Resultado ControladorCerradura::establecerAutocierre(uint32_t segundos, Origen origen) {
  comprobarVigenciaSensor();
  if (segundos < Configuracion::SEGUNDOS_AUTOCIERRE_MINIMOS || segundos > Configuracion::SEGUNDOS_AUTOCIERRE_MAXIMOS) {
    emitir(origen, TipoEvento::AUTOCIERRE, false, "autocierre_fuera_de_rango");
    return {ResultadoEvento::RECHAZADO, "autocierre_fuera_de_rango"};
  }
  if (segundosAutocierre_ == segundos) return {ResultadoEvento::EJECUTADO, "sin_cambio"};
  segundosAutocierre_ = segundos;
  emitir(origen, TipoEvento::AUTOCIERRE, true, "autocierre_actualizado");
  evaluarAutocierre(true);
  return {ResultadoEvento::EJECUTADO, "autocierre_actualizado"};
}

void ControladorCerradura::actualizar() {
  comprobarVigenciaSensor();
  evaluarAlertaPuertaAbierta();
  if (!autocierreActivo_) return;
  if (modoOperacion_ != ModoOperacion::AUTOMATICO || estadoCerrojo_ != EstadoCerrojo::DESBLOQUEADO ||
      !tieneDatosRecientesSensor() || estadoPuerta_ != Protocolo::EstadoPuerta::CERRADA) {
    cancelarAutocierre();
    return;
  }
  if (static_cast<uint32_t>(millis() - autocierreIniciadoEn_) >= duracionAutocierreMs_) {
    cancelarAutocierre(); // Un fallo no debe provocar un reintento en cada ciclo.
    if (funcionSolicitudBloqueo_) funcionSolicitudBloqueo_(Origen::BORDE);
    else emitir(Origen::BORDE, TipoEvento::SOLICITUD, false, "confirmacion_bloqueo_no_disponible");
  }
}

EstadoCerrojo ControladorCerradura::estadoCerrojo() const { return estadoCerrojo_; }
ModoOperacion ControladorCerradura::modoOperacion() const { return modoOperacion_; }
Protocolo::EstadoPuerta ControladorCerradura::estadoPuerta() const {
  return tieneDatosRecientesSensor() ? estadoPuerta_ : Protocolo::EstadoPuerta::DESCONOCIDO;
}
uint32_t ControladorCerradura::segundosAutocierre() const { return segundosAutocierre_; }
bool ControladorCerradura::sensorVigente() const { return tieneDatosRecientesSensor(); }
bool ControladorCerradura::autocierrePendiente() const {
  return autocierreActivo_ && tieneDatosRecientesSensor();
}
