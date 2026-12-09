#include "CanalConfiable.h"
#include <Arduino.h>
#include <string.h>

CanalConfiable::CanalConfiable(EnlaceLocal& enlace, uint32_t sesion)
    : enlace_(enlace), idSesion_(sesion), siguienteSecuencia_(0), sesionPar_(0), secuenciaMayor_(0),
      ultimaRecepcion_(0), sesionesRetiradas_{}, cantidadRetiradas_(0), indiceRetiradas_(0),
      pendiente_{}, cabecera_(0), cantidadPendientes_(0), secuenciasRecibidas_{},
      indiceRecibidas_(0), estadisticas_{} {}

bool CanalConfiable::iniciar() {
  if (!idSesion_)
    return false;
  enlace_.alRecibir([this](const Protocolo::Mensaje& mensaje) {
    recibir(mensaje);
  });
  return enlace_.iniciar();
}

bool CanalConfiable::transmitir(Pendiente& pendiente) {
  ++pendiente.intentos;
  pendiente.enviadoEn = millis();
  if (enlace_.enviar(pendiente.mensaje))
    return true;
  ++estadisticas_.fallosEnvio;
  return false;
}

void CanalConfiable::retirarCabeza() {
  cabecera_ = uint8_t((cabecera_ + 1) % MAXIMO_PENDIENTES);
  --cantidadPendientes_;
}

void CanalConfiable::iniciarSiguiente() {
  while (cantidadPendientes_) {
    Pendiente& cabeza = pendiente_[cabecera_];
    if (uint32_t(millis() - cabeza.mensaje.tiempoActivoMs) >= VIGENCIA_ENVIO_MS) {
      ++estadisticas_.agotados;
      retirarCabeza();
      continue;
    }
    if (!cabeza.intentos)
      transmitir(cabeza);
    break;
  }
}

uint32_t CanalConfiable::enviar(Protocolo::Tipo tipo, Protocolo::EstadoPuerta puerta,
                                const uint8_t* uid, uint8_t longitud, uint32_t sesion,
                                uint32_t secuencia, bool confiable) {
  if (longitud > Protocolo::LONGITUD_UID_MAXIMA || (longitud && !uid))
    return 0;
  Protocolo::Mensaje mensaje{};
  mensaje.version = Protocolo::VERSION;
  mensaje.tipo = tipo;
  mensaje.idSesion = idSesion_;
  mensaje.secuencia = ++siguienteSecuencia_;
  if (!mensaje.secuencia)
    mensaje.secuencia = ++siguienteSecuencia_;
  mensaje.estadoPuerta = puerta;
  mensaje.longitudUID = longitud;
  mensaje.sesionCorrelacionada = sesion;
  mensaje.secuenciaCorrelacionada = secuencia;
  mensaje.tiempoActivoMs = millis();
  if (longitud)
    memcpy(mensaje.uid, uid, longitud);
  if (Protocolo::validar(mensaje) != Protocolo::ErrorValidacion::NINGUNO)
    return 0;
  if (!confiable || tipo == Protocolo::Tipo::ACK) {
    // Los ACK no esperan cola; los otros envios no adelantan a un pendiente.
    if ((tipo != Protocolo::Tipo::ACK && cantidadPendientes_) || !enlace_.enviar(mensaje)) {
      ++estadisticas_.fallosEnvio;
      return 0;
    }
    return mensaje.secuencia;
  }
  iniciarSiguiente();
  if (cantidadPendientes_ == MAXIMO_PENDIENTES) {
    ++estadisticas_.desbordamientosCola;
    return 0;
  }
  Pendiente& nuevo = pendiente_[(cabecera_ + cantidadPendientes_) % MAXIMO_PENDIENTES];
  nuevo.mensaje = mensaje;
  nuevo.enviadoEn = 0;
  nuevo.intentos = 0;
  ++cantidadPendientes_;
  iniciarSiguiente();
  return mensaje.secuencia; // Aceptado en RAM; no acredita entrega ni persistencia.
}

void CanalConfiable::enviarACK(const Protocolo::Mensaje& mensaje) {
  enviar(Protocolo::Tipo::ACK, Protocolo::EstadoPuerta::DESCONOCIDO, nullptr, 0, mensaje.idSesion,
         mensaje.secuencia, false);
}

bool CanalConfiable::retirada(uint32_t sesion) const {
  for (uint8_t i = 0; i < cantidadRetiradas_; ++i)
    if (sesionesRetiradas_[i] == sesion)
      return true;
  return false;
}

void CanalConfiable::retirar(uint32_t sesion) {
  if (!sesion)
    return;
  sesionesRetiradas_[indiceRetiradas_] = sesion;
  indiceRetiradas_ = uint8_t((indiceRetiradas_ + 1) % 4);
  if (cantidadRetiradas_ < 4)
    ++cantidadRetiradas_;
}

void CanalConfiable::limpiarPendientes() {
  estadisticas_.canceladosSesion += cantidadPendientes_;
  cantidadPendientes_ = 0;
  cabecera_ = 0;
}

bool CanalConfiable::recibida(uint32_t secuencia) const {
  for (uint8_t i = 0; i < MAXIMO_RECIENTES; ++i)
    if (secuenciasRecibidas_[i] == secuencia)
      return true;
  return false;
}

void CanalConfiable::recordar(uint32_t secuencia) {
  secuenciasRecibidas_[indiceRecibidas_] = secuencia;
  indiceRecibidas_ = uint8_t((indiceRecibidas_ + 1) % MAXIMO_RECIENTES);
}

void CanalConfiable::recibir(const Protocolo::Mensaje& mensaje) {
  ++estadisticas_.recibidos;
  if (Protocolo::validar(mensaje) != Protocolo::ErrorValidacion::NINGUNO) {
    ++estadisticas_.obsoletos;
    ++estadisticas_.rechazadosSinACK;
    return;
  }
  if (mensaje.tipo == Protocolo::Tipo::ACK) {
    if (mensaje.sesionCorrelacionada != idSesion_ || retirada(mensaje.idSesion) ||
        (sesionPar_ && mensaje.idSesion != sesionPar_) || !cantidadPendientes_ ||
        !pendiente_[cabecera_].intentos ||
        pendiente_[cabecera_].mensaje.secuencia != mensaje.secuenciaCorrelacionada) {
      ++estadisticas_.obsoletos;
      return;
    }
    retirarCabeza();
    if (!sesionPar_) {
      sesionPar_ = mensaje.idSesion;
      ++estadisticas_.cambiosSesion;
      if (funcionSesion_)
        funcionSesion_(0, sesionPar_);
    }
    ultimaRecepcion_ = millis();
    ++estadisticas_.confirmaciones;
    iniciarSiguiente();
    return;
  }
  if (retirada(mensaje.idSesion)) {
    ++estadisticas_.obsoletos;
    ++estadisticas_.rechazadosSinACK;
    return;
  }
  if (sesionPar_ != mensaje.idSesion) {
    const uint32_t anterior = sesionPar_;
    retirar(anterior);
    sesionPar_ = mensaje.idSesion;
    secuenciaMayor_ = 0;
    memset(secuenciasRecibidas_, 0, sizeof(secuenciasRecibidas_));
    indiceRecibidas_ = 0;
    if (anterior)
      limpiarPendientes(); // No reproducir solicitudes contra otro arranque.
    ++estadisticas_.cambiosSesion;
    if (funcionSesion_)
      funcionSesion_(anterior, sesionPar_);
  }
  if (recibida(mensaje.secuencia)) {
    ++estadisticas_.duplicados;
    enviarACK(mensaje);
    return; // Ya entregado; no repetir efectos.
  }
  const uint32_t diferencia = mensaje.secuencia - secuenciaMayor_;
  if ((secuenciaMayor_ && (!diferencia || diferencia >= 0x80000000UL)) || !funcionMensaje_) {
    ++estadisticas_.obsoletos;
    ++estadisticas_.rechazadosSinACK;
    return;
  }
  ultimaRecepcion_ = millis();
  secuenciaMayor_ = mensaje.secuencia;
  recordar(mensaje.secuencia);
  ++estadisticas_.entregados;
  funcionMensaje_(mensaje);
  enviarACK(mensaje); // Entrega local terminada; no acredita AWS ni posicion mecanica.
}

void CanalConfiable::actualizar() {
  enlace_.actualizar();
  iniciarSiguiente();
  if (!cantidadPendientes_)
    return;
  Pendiente& cabeza = pendiente_[cabecera_];
  if (uint32_t(millis() - cabeza.enviadoEn) < ESPERA_ACK_MS)
    return;
  if (cabeza.intentos >= MAXIMO_INTENTOS) {
    ++estadisticas_.agotados;
    retirarCabeza();
    iniciarSiguiente();
  } else {
    ++estadisticas_.reintentos;
    transmitir(cabeza);
  }
}

void CanalConfiable::alRecibirMensaje(std::function<void(const Protocolo::Mensaje&)> funcion) {
  funcionMensaje_ = funcion;
}

void CanalConfiable::alCambiarSesion(std::function<void(uint32_t, uint32_t)> funcion) {
  funcionSesion_ = funcion;
}

uint32_t CanalConfiable::sesionLocal() const {
  return idSesion_;
}

uint32_t CanalConfiable::sesionPar() const {
  return sesionPar_;
}

uint8_t CanalConfiable::pendientes() const {
  return cantidadPendientes_;
}

bool CanalConfiable::enLinea() const {
  return enlace_.listo() && sesionPar_ && uint32_t(millis() - ultimaRecepcion_) < ESPERA_ENLACE_MS;
}

const CanalConfiable::Estadisticas& CanalConfiable::estadisticas() const {
  return estadisticas_;
}
