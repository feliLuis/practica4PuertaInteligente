#pragma once

#include "Tipos.h"
#include "ListaCredenciales.h"
#include <functional>

class ControladorCerradura {
public:
  explicit ControladorCerradura(bool simulado = false, bool cargarCredencialesLocales = true);

  void alOcurrirEvento(std::function<void(const Evento&)> funcionNotificacion);
  // Un resultado verdadero confirma la emisión de la orden. La posición del servo no está verificada.
  void alMover(std::function<bool(Accion)> funcionNotificacion);
  void alSolicitarBloqueo(std::function<void(Origen)> funcionNotificacion);
  void actualizar();
  void establecerConfirmacionBloqueo(bool pendiente);
  bool actualizarPuerta(Protocolo::EstadoPuerta estadoPuerta, Origen origen = Origen::BORDE);
  // Un latido sin lectura válida no actualiza la vigencia del contacto Reed.
  bool recibirLatido(Protocolo::EstadoPuerta estadoPuerta = Protocolo::EstadoPuerta::DESCONOCIDO,
                        Origen origen = Origen::BORDE);
  void invalidarSensor(Origen origen = Origen::BORDE);
  Resultado procesarAccion(Accion accion, Origen origen);
  Resultado procesarSolicitudSalida();
  Resultado procesarUID(const uint8_t* uid, uint8_t longitud, Origen origen = Origen::RFID);
  Resultado establecerModo(ModoOperacion modoOperacion, Origen origen);
  Resultado establecerAutocierre(uint32_t segundos, Origen origen);

  EstadoCerrojo estadoCerrojo() const;
  ModoOperacion modoOperacion() const;
  Protocolo::EstadoPuerta estadoPuerta() const;
  uint32_t segundosAutocierre() const;
  bool sensorVigente() const;
  bool autocierrePendiente() const;

private:
  Resultado ejecutarAccion(Accion accion, Origen origen, const char* idCredencial,
                           bool comprobarSensor = true);
  void emitir(Origen origen, TipoEvento tipo, bool ejecutado, const char* motivo,
            const char* idCredencial = nullptr);
  void cancelarAutocierre();
  void cancelarAlertaPuertaAbierta();
  void evaluarAutocierre(bool reiniciar = false);
  void evaluarAlertaPuertaAbierta();
  void comprobarVigenciaSensor();
  bool tieneDatosRecientesSensor() const;

  ListaCredenciales credenciales_;
  std::function<void(const Evento&)> funcionEvento_;
  std::function<bool(Accion)> funcionMovimiento_;
  std::function<void(Origen)> funcionSolicitudBloqueo_;
  EstadoCerrojo estadoCerrojo_;
  ModoOperacion modoOperacion_;
  Protocolo::EstadoPuerta estadoPuerta_;
  uint32_t ultimaSenalSensor_;
  uint32_t segundosAutocierre_;
  uint32_t autocierreIniciadoEn_;
  uint32_t duracionAutocierreMs_;
  uint32_t puertaAbiertaDesde_;
  uint32_t secuenciaEvento_;
  bool sensorTieneDatos_;
  bool autocierreActivo_;
  bool temporizadorPuertaAbiertaActivo_;
  bool alertaPuertaAbiertaEmitida_;
  bool puertaSeAbrioDesbloqueado_;
  bool confirmacionBloqueoPendiente_;
  bool simulado_;
};
