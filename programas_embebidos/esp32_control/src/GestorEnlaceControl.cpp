#include "RegistroSerie.h"
#include "GestorEnlaceControl.h"
#include "configuracion.h"
#include <Arduino.h>

GestorEnlaceControl::GestorEnlaceControl(ControladorCerradura& controlador, CanalConfiable& canal)
    : controlador_(controlador), canal_(canal), pendiente_(false), inicializacionCompleta_(false),
      secuenciaSolicitud_(0), secuenciaSolicitudInicial_(0), sesionPar_(0), plazoLimite_(0),
      origen_(Origen::BORDE), rechazados_(0) {}

bool GestorEnlaceControl::iniciar() {
  canal_.alRecibirMensaje([this](const Protocolo::Mensaje& mensajeActual) {
    recibir(mensajeActual);
  });
  canal_.alCambiarSesion([this](uint32_t sesionAnterior, uint32_t sesionActual) {
    cambioSesion(sesionAnterior, sesionActual);
  });
  controlador_.alSolicitarBloqueo([this](Origen valorActual) {
    solicitarBloqueo(valorActual);
  });
  if (!canal_.iniciar())
    return false;
  // Anuncia inmediatamente la sesión de arranque para retirar el trafico anterior al reinicio.
  secuenciaSolicitudInicial_ = canal_.enviar(Protocolo::Tipo::SOLICITUD_ESTADO);
  registrarSerie("[COMUNICACION] Estado inicial del Reed solicitado secuencia=%lu.\n",
                 static_cast<unsigned long>(secuenciaSolicitudInicial_));
  return true;
}

void GestorEnlaceControl::cambioSesion(uint32_t, uint32_t actual) {
  sesionPar_ = actual;
  cancelarConfirmacion();
  controlador_.invalidarSensor(Origen::BORDE);
  registrarSerie("[COMUNICACION] Sesion de sensores sincronizada sesion=%lu.\n",
                 static_cast<unsigned long>(actual));
}

void GestorEnlaceControl::cancelarConfirmacion() {
  pendiente_ = false;
  secuenciaSolicitud_ = 0;
  controlador_.establecerConfirmacionBloqueo(false);
}

void GestorEnlaceControl::cancelarSiCambioAutocierre() {
  if (pendiente_ && origen_ == Origen::BORDE &&
      (controlador_.modoOperacion() != ModoOperacion::AUTOMATICO ||
       controlador_.segundosAutocierre() != segundosSolicitados_)) {
    cancelarConfirmacion();
    registrarLinea("[AUTOCIERRE] Confirmacion cancelada por cambio de modo o intervalo.");
  }
}

void GestorEnlaceControl::inicializarActuador(Protocolo::EstadoPuerta estado) {
  if (inicializacionCompleta_ || controlador_.estadoCerrojo() != EstadoCerrojo::DESCONOCIDO)
    return;
  if (estado != Protocolo::EstadoPuerta::ABIERTA && estado != Protocolo::EstadoPuerta::CERRADA)
    return;
  const Accion accion =
      estado == Protocolo::EstadoPuerta::CERRADA ? Accion::BLOQUEAR : Accion::DESBLOQUEAR;
  const Resultado resultado = controlador_.procesarAccion(accion, Origen::BORDE);
  inicializacionCompleta_ = resultado.resultado == ResultadoEvento::EJECUTADO &&
                            controlador_.estadoCerrojo() != EstadoCerrojo::DESCONOCIDO;
  registrarSerie(
      "[SERVO] Orden inicial segun Reed; posicionMecanica=no_confirmada estadoPuerta=%s destino=%s resultado=%s motivo=%s.\n",
      Protocolo::nombre(estado), accion == Accion::BLOQUEAR ? "bloqueado" : "desbloqueado",
      resultado.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado",
      resultado.motivo);
}

void GestorEnlaceControl::aceptarEstadoPuerta(Protocolo::EstadoPuerta estado) {
  if (!controlador_.actualizarPuerta(estado, Origen::BORDE))
    return;
  if (pendiente_ && estado == Protocolo::EstadoPuerta::ABIERTA)
    cancelarConfirmacion();
  inicializarActuador(estado);
}

bool GestorEnlaceControl::solicitarBloqueo(Origen origen) {
  if (controlador_.estadoCerrojo() == EstadoCerrojo::BLOQUEADO)
    return true;
  if (!canal_.enLinea()) {
    ++rechazados_;
    return false;
  }
  cancelarConfirmacion();
  uint32_t secuencia = canal_.enviar(Protocolo::Tipo::SOLICITUD_ESTADO);
  if (!secuencia) {
    ++rechazados_;
    return false;
  }
  pendiente_ = true;
  controlador_.establecerConfirmacionBloqueo(true);
  secuenciaSolicitud_ = secuencia;
  sesionPar_ = canal_.sesionPar();
  plazoLimite_ = millis() + Configuracion::ESPERA_CONFIRMACION_ESTADO_MS;
  origen_ = origen;
  segundosSolicitados_ = controlador_.segundosAutocierre();
  return true;
}

void GestorEnlaceControl::recibir(const Protocolo::Mensaje& mensajeActual) {
  cancelarSiCambioAutocierre();
  if (mensajeActual.tipo == Protocolo::Tipo::ESTADO_REED) {
    registrarSerie("[COMUNICACION] Reed recibido estadoPuerta=%s secuencia=%lu.\n",
                   Protocolo::nombre(mensajeActual.estadoPuerta),
                   static_cast<unsigned long>(mensajeActual.secuencia));
    aceptarEstadoPuerta(mensajeActual.estadoPuerta);
    return;
  }
  if (mensajeActual.tipo == Protocolo::Tipo::LATIDO) {
    if (controlador_.recibirLatido(mensajeActual.estadoPuerta, Origen::BORDE))
      inicializarActuador(mensajeActual.estadoPuerta);
    if (pendiente_ && mensajeActual.estadoPuerta == Protocolo::EstadoPuerta::ABIERTA)
      cancelarConfirmacion();
    return;
  }
  if (mensajeActual.tipo == Protocolo::Tipo::RFID_PRESENTADO) {
    cancelarConfirmacion();
    if (mensajeActual.estadoPuerta == Protocolo::EstadoPuerta::ABIERTA ||
        mensajeActual.estadoPuerta == Protocolo::EstadoPuerta::CERRADA)
      controlador_.actualizarPuerta(mensajeActual.estadoPuerta, Origen::BORDE);
    controlador_.procesarUID(mensajeActual.uid, mensajeActual.longitudUID, Origen::RFID);
    if (controlador_.estadoCerrojo() != EstadoCerrojo::DESCONOCIDO)
      inicializacionCompleta_ = true;
    return;
  }
  if (mensajeActual.tipo == Protocolo::Tipo::SOLICITUD_SALIDA) {
    const Resultado resultado = controlador_.procesarSolicitudSalida();
    registrarSerie("[SALIDA] resultado=%s motivo=%s.\n",
                   resultado.resultado == ResultadoEvento::EJECUTADO ? "ejecutado" : "rechazado",
                   resultado.motivo);
    return;
  }
  if (mensajeActual.tipo != Protocolo::Tipo::RESPUESTA_ESTADO)
    return;
  const bool inicial = secuenciaSolicitudInicial_ != 0 && mensajeActual.idSesion == sesionPar_ &&
                       mensajeActual.sesionCorrelacionada == canal_.sesionLocal() &&
                       mensajeActual.secuenciaCorrelacionada == secuenciaSolicitudInicial_;
  if (inicial) {
    secuenciaSolicitudInicial_ = 0;
    registrarSerie("[COMUNICACION] Respuesta inicial del Reed recibida estadoPuerta=%s.\n",
                   Protocolo::nombre(mensajeActual.estadoPuerta));
    aceptarEstadoPuerta(mensajeActual.estadoPuerta);
    return;
  }
  const bool oportuna = static_cast<int32_t>(plazoLimite_ - millis()) >= 0;
  const bool correlacionada = pendiente_ && mensajeActual.idSesion == sesionPar_ &&
                              mensajeActual.sesionCorrelacionada == canal_.sesionLocal() &&
                              mensajeActual.secuenciaCorrelacionada == secuenciaSolicitud_;
  if (!correlacionada || !oportuna ||
      mensajeActual.estadoPuerta != Protocolo::EstadoPuerta::CERRADA) {
    ++rechazados_;
    if (correlacionada) {
      if (mensajeActual.estadoPuerta == Protocolo::EstadoPuerta::ABIERTA)
        aceptarEstadoPuerta(mensajeActual.estadoPuerta);
      cancelarConfirmacion();
    }
    registrarLinea("[COMUNICACION] Confirmacion de bloqueo rechazada.");
    return;
  }
  controlador_.actualizarPuerta(Protocolo::EstadoPuerta::CERRADA, Origen::BORDE);
  controlador_.procesarAccion(Accion::BLOQUEAR, origen_);
  cancelarConfirmacion();
}

void GestorEnlaceControl::actualizar() {
  cancelarSiCambioAutocierre();
  canal_.actualizar();
  controlador_.actualizar();
  if (pendiente_ && static_cast<int32_t>(millis() - plazoLimite_) >= 0) {
    cancelarConfirmacion();
    ++rechazados_;
    registrarLinea("[COMUNICACION] Confirmacion Reed vencida; no se emite bloqueo.");
  }
}

bool GestorEnlaceControl::confirmacionPendiente() const {
  return pendiente_;
}

uint32_t GestorEnlaceControl::confirmacionesRechazadas() const {
  return rechazados_;
}
