#pragma once
#include "ControladorCerradura.h"
#include "CanalConfiable.h"

class GestorEnlaceControl {
public:
  GestorEnlaceControl(ControladorCerradura& controlador, CanalConfiable& canal);
  bool iniciar();
  void actualizar();
  bool solicitarBloqueo(Origen origen);
  bool confirmacionPendiente() const;
  uint32_t confirmacionesRechazadas() const;

private:
  void recibir(const Protocolo::Mensaje&);
  void cambioSesion(uint32_t, uint32_t);
  void cancelarConfirmacion();
  void cancelarSiCambioAutocierre();
  void aceptarEstadoPuerta(Protocolo::EstadoPuerta);
  void inicializarActuador(Protocolo::EstadoPuerta);
  ControladorCerradura& controlador_;
  CanalConfiable& canal_;
  bool pendiente_, inicializacionCompleta_;
  uint32_t secuenciaSolicitud_, secuenciaSolicitudInicial_, sesionPar_, plazoLimite_;
  Origen origen_;
  uint32_t rechazados_;
  uint32_t segundosSolicitados_ = 0;
};
