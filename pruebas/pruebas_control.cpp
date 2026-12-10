#include "SoportePruebas.h"
#include "ControladorCerradura.h"
#include "ServoCerradura.h"
#include "MonitorSerie.h"
#include "configuracion.h"
#include <vector>
#include <cstring>

using Puerta = Protocolo::EstadoPuerta;
const Origen diagnostico = Origen::DIAGNOSTICO;
struct EntornoPrueba {
  ControladorCerradura componente{true};
  std::vector<Evento> eventos;
  int movimientos = 0;
  bool emitirOrden = true;
  EntornoPrueba() {
    componente.alOcurrirEvento([this](const Evento& eventoActual) { eventos.push_back(eventoActual); });
    componente.alMover([this](Accion) { ++movimientos; return emitirOrden; });
    // Las pruebas unitarias del controlador proporcionan la confirmación de manera síncrona.
    componente.alSolicitarBloqueo([this](Origen origen) { componente.procesarAccion(Accion::BLOQUEAR, origen); });
  }
  void cerrar() { componente.actualizarPuerta(Puerta::CERRADA, diagnostico); }
  void abrir() { componente.actualizarPuerta(Puerta::ABIERTA, diagnostico); }
  Resultado desbloquear() { return componente.procesarAccion(Accion::DESBLOQUEAR, diagnostico); }
  Resultado bloquear() { return componente.procesarAccion(Accion::BLOQUEAR, diagnostico); }
  size_t cantidad(TipoEvento tipo) const {
    size_t total = 0;
    for (const auto& eventoActual : eventos) if (eventoActual.tipo == tipo) ++total;
    return total;
  }
  size_t cantidadMotivo(const char* motivo) const {
    size_t total = 0;
    for (const auto& eventoActual : eventos)
      if (std::strcmp(eventoActual.motivo, motivo) == 0) ++total;
    return total;
  }
};
bool aceptado(Resultado respuestaActual) { return respuestaActual.resultado == ResultadoEvento::EJECUTADO; }

int main() {
  ConjuntoPruebas valorActual;
  valorActual.casoPrueba("estado inicial desconocido sin movimiento", [] {
    EntornoPrueba segundoValor; COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESCONOCIDO);
    COMPROBAR(segundoValor.componente.estadoPuerta() == Puerta::DESCONOCIDO);
    COMPROBAR(segundoValor.componente.modoOperacion() == ModoOperacion::AUTOMATICO); COMPROBAR(segundoValor.componente.segundosAutocierre() == 10);
    COMPROBAR(segundoValor.movimientos == 0 && !segundoValor.componente.sensorVigente());
  });
  valorActual.casoPrueba("bloquea con una lectura reciente de puerta cerrada", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); COMPROBAR(aceptado(segundoValor.bloquear()));
    COMPROBAR(segundoValor.movimientos == 1 && segundoValor.componente.estadoCerrojo() == EstadoCerrojo::BLOQUEADO);
  });
  valorActual.casoPrueba("rechaza el bloqueo con la puerta abierta", [] {
    EntornoPrueba segundoValor; segundoValor.abrir(); COMPROBAR(!aceptado(segundoValor.bloquear())); COMPROBAR(segundoValor.movimientos == 0);
  });
  valorActual.casoPrueba("rechaza el bloqueo con estado de puerta desconocido o inválido", [] {
    EntornoPrueba segundoValor; COMPROBAR(!aceptado(segundoValor.bloquear()));
    COMPROBAR(!segundoValor.componente.actualizarPuerta(static_cast<Puerta>(255)));
    COMPROBAR(!segundoValor.componente.recibirLatido()); COMPROBAR(!segundoValor.componente.sensorVigente());
    COMPROBAR(!aceptado(segundoValor.componente.procesarAccion(static_cast<Accion>(255), diagnostico)));
    COMPROBAR(segundoValor.movimientos == 0);
  });
  valorActual.casoPrueba("rechaza datos de sensor obsoletos antes de la siguiente actualizacion", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); Simulacion::ahora = 30000;
    COMPROBAR(segundoValor.componente.estadoPuerta() == Puerta::DESCONOCIDO);
    COMPROBAR(!aceptado(segundoValor.bloquear())); COMPROBAR(segundoValor.movimientos == 0);
  });
  valorActual.casoPrueba("la tarjeta autoriza el acceso y conserva el identificador lógico", [] {
    EntornoPrueba segundoValor; const uint8_t uid[] = {0x39, 0x61, 0xD7, 0x06};
    COMPROBAR(std::memcmp(uid, Configuracion::UID_TARJETA, sizeof(uid)) == 0);
    COMPROBAR(aceptado(segundoValor.componente.procesarUID(uid, sizeof(uid))));
    COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    COMPROBAR(segundoValor.cantidad(TipoEvento::ACCESO) == 1);
    COMPROBAR(segundoValor.cantidad(TipoEvento::DESBLOQUEO) == 1);
    COMPROBAR(std::strcmp(segundoValor.eventos.back().idCredencial, "tarjeta-1") == 0);
    COMPROBAR(std::strcmp(segundoValor.eventos.back().motivo, "credencial_autorizada") == 0);
  });
  valorActual.casoPrueba("el llavero desbloquea sin lectura de puerta y conserva el identificador", [] {
    EntornoPrueba segundoValor; const uint8_t uid[] = {0x9C, 0x31, 0x8B, 0x06};
    COMPROBAR(std::memcmp(uid, Configuracion::UID_LLAVERO, sizeof(uid)) == 0);
    COMPROBAR(aceptado(segundoValor.componente.procesarUID(uid, sizeof(uid))));
    COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    COMPROBAR(std::strcmp(segundoValor.eventos.back().idCredencial, "llavero-1") == 0);
    COMPROBAR(std::strcmp(segundoValor.eventos.back().motivo, "credencial_autorizada") == 0);
    COMPROBAR(segundoValor.movimientos == 1 && segundoValor.cantidad(TipoEvento::ACCESO) == 1);
    COMPROBAR(segundoValor.cantidad(TipoEvento::DESBLOQUEO) == 1 && segundoValor.cantidad(TipoEvento::BLOQUEO) == 0);
  });
  valorActual.casoPrueba("la lista de credenciales rechaza acciones de bloqueo incluso al reemplazar", [] {
    ListaCredenciales credenciales;
    COMPROBAR(!credenciales.agregar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO,
                            Accion::BLOQUEAR, Configuracion::ID_LLAVERO));
    Accion accion = Accion::BLOQUEAR; const char* id = nullptr;
    COMPROBAR(!credenciales.buscar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO, accion, id));
    COMPROBAR(credenciales.agregar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO,
                           Accion::DESBLOQUEAR, Configuracion::ID_LLAVERO));
    COMPROBAR(!credenciales.agregar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO,
                            Accion::BLOQUEAR, "other-id"));
    COMPROBAR(!credenciales.agregar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO,
                            static_cast<Accion>(255), Configuracion::ID_LLAVERO));
    COMPROBAR(credenciales.buscar(Configuracion::UID_LLAVERO, Configuracion::LONGITUD_UID_LLAVERO, accion, id));
    COMPROBAR(accion == Accion::DESBLOQUEAR && std::strcmp(id, "llavero-1") == 0);
  });
  valorActual.casoPrueba("ambas credenciales desbloquean a 90 en modo manual y automatico sin alternar", [] {
    const uint8_t* uids[] = {Configuracion::UID_TARJETA, Configuracion::UID_LLAVERO};
    for (ModoOperacion modoOperacion : {ModoOperacion::MANUAL, ModoOperacion::AUTOMATICO}) {
      for (const uint8_t* uid : uids) {
        EntornoPrueba segundoValor; ServoCerradura servo(Configuracion::PIN_SERVO, Configuracion::DESCONEXION_SERVO_MS);
        COMPROBAR(servo.iniciar()); segundoValor.componente.establecerModo(modoOperacion, diagnostico); segundoValor.cerrar();
        segundoValor.componente.alMover([&](Accion accion) {
          ++segundoValor.movimientos;
          return accion == Accion::DESBLOQUEAR ? servo.desbloquear() : servo.bloquear();
        });
        COMPROBAR(aceptado(segundoValor.bloquear()) && Simulacion::ultimoAngulo == 0);
        const int escriturasAnteriores = Simulacion::escrituras;
        COMPROBAR(aceptado(segundoValor.componente.procesarUID(uid, 4)));
        COMPROBAR(Simulacion::ultimoAngulo == 90 && Simulacion::escrituras == escriturasAnteriores + 1);
        COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
        for (const uint8_t* uidRepetido : uids) COMPROBAR(aceptado(segundoValor.componente.procesarUID(uidRepetido, 4)));
        COMPROBAR(Simulacion::escrituras == escriturasAnteriores + 1 && segundoValor.movimientos == 2);
        COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
        COMPROBAR(segundoValor.cantidad(TipoEvento::DESBLOQUEO) == 1 && segundoValor.cantidad(TipoEvento::BLOQUEO) == 1);
        COMPROBAR(segundoValor.cantidad(TipoEvento::ACCESO) == 3);
      }
    }
  });
  valorActual.casoPrueba("el modo bloqueado rechaza ambas credenciales desde cualquier estado sin movimiento", [] {
    const uint8_t* uids[] = {Configuracion::UID_TARJETA, Configuracion::UID_LLAVERO};
    const char* ids[] = {"tarjeta-1", "llavero-1"};
    for (int indiceEstadoInicial = 0; indiceEstadoInicial < 3; ++indiceEstadoInicial) {
      EntornoPrueba segundoValor; segundoValor.cerrar();
      if (indiceEstadoInicial == 1) segundoValor.bloquear();
      if (indiceEstadoInicial == 2) segundoValor.desbloquear();
      const auto estado = segundoValor.componente.estadoCerrojo(); const int movimientosAnteriores = segundoValor.movimientos;
      const auto eventosBloqueo = segundoValor.cantidad(TipoEvento::BLOQUEO);
      const auto eventosDesbloqueo = segundoValor.cantidad(TipoEvento::DESBLOQUEO);
      segundoValor.componente.establecerModo(ModoOperacion::BLOQUEADO, diagnostico);
      for (int indice = 0; indice < 2; ++indice) {
        const auto respuestaActual = segundoValor.componente.procesarUID(uids[indice], 4);
        COMPROBAR(!aceptado(respuestaActual) && std::strcmp(respuestaActual.motivo, "modo_bloqueado") == 0);
        COMPROBAR(std::strcmp(segundoValor.eventos.back().idCredencial, ids[indice]) == 0);
        COMPROBAR(segundoValor.eventos.back().resultado == ResultadoEvento::RECHAZADO);
      }
      COMPROBAR(segundoValor.movimientos == movimientosAnteriores && segundoValor.componente.estadoCerrojo() == estado);
      COMPROBAR(segundoValor.cantidad(TipoEvento::ACCESO) == 2 && !segundoValor.componente.autocierrePendiente());
      COMPROBAR(segundoValor.cantidad(TipoEvento::BLOQUEO) == eventosBloqueo);
      COMPROBAR(segundoValor.cantidad(TipoEvento::DESBLOQUEO) == eventosDesbloqueo);
    }
  });
  valorActual.casoPrueba("repetir o alternar credenciales no mueve el cerrojo ni prolonga el autocierre", [] {
    for (const uint8_t* uidInicial : {Configuracion::UID_TARJETA, Configuracion::UID_LLAVERO}) {
      Simulacion::ahora = 0; EntornoPrueba segundoValor; segundoValor.cerrar();
      COMPROBAR(aceptado(segundoValor.componente.procesarUID(uidInicial, 4)));
      Simulacion::ahora = 9000;
      for (const uint8_t* uid : {Configuracion::UID_TARJETA, Configuracion::UID_LLAVERO, uidInicial}) {
        const auto respuestaActual = segundoValor.componente.procesarUID(uid, 4);
        COMPROBAR(aceptado(respuestaActual) && std::strcmp(respuestaActual.motivo, "sin_cambio") == 0);
      }
      COMPROBAR(segundoValor.movimientos == 1 && segundoValor.cantidad(TipoEvento::DESBLOQUEO) == 1);
      COMPROBAR(segundoValor.cantidad(TipoEvento::ACCESO) == 4 && segundoValor.cantidad(TipoEvento::BLOQUEO) == 0);
      Simulacion::ahora = 9999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
      Simulacion::ahora = 10000; segundoValor.componente.actualizar();
      COMPROBAR(segundoValor.movimientos == 2 && segundoValor.componente.estadoCerrojo() == EstadoCerrojo::BLOQUEADO);
    }
  });
  valorActual.casoPrueba("un UID desconocido emite un evento de acceso sin movimiento", [] {
    EntornoPrueba segundoValor; const uint8_t uid[] = {1, 2, 3, 4};
    COMPROBAR(!aceptado(segundoValor.componente.procesarUID(uid, 4)));
    COMPROBAR(!aceptado(segundoValor.componente.procesarUID(nullptr, 4)));
    COMPROBAR(segundoValor.movimientos == 0 && segundoValor.eventos.size() == 2);
    COMPROBAR(segundoValor.cantidad(TipoEvento::ACCESO) == 2 && segundoValor.eventos[0].idCredencial[0] == '\0');
  });
  valorActual.casoPrueba("la solicitud de salida funciona sin Reed y emite acceso sin credencial una sola vez", [] {
    EntornoPrueba segundoValor;
    COMPROBAR(aceptado(segundoValor.componente.procesarSolicitudSalida()));
    COMPROBAR(segundoValor.movimientos == 1 &&
              segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    const Evento& acceso = segundoValor.eventos.back();
    COMPROBAR(acceso.tipo == TipoEvento::ACCESO && acceso.origen == Origen::BORDE &&
              acceso.resultado == ResultadoEvento::EJECUTADO &&
              std::strcmp(acceso.motivo, "salida_sensor") == 0 &&
              acceso.idCredencial[0] == '\0');
    const size_t eventosPrevios = segundoValor.eventos.size();
    COMPROBAR(segundoValor.componente.procesarSolicitudSalida().motivo == std::string("sin_cambio"));
    COMPROBAR(segundoValor.movimientos == 1 && segundoValor.eventos.size() == eventosPrevios);
  });
  valorActual.casoPrueba("salida ignora puerta abierta, MANUAL y BLOQUEADO sin emitir eventos", [] {
    EntornoPrueba segundoValor;
    segundoValor.abrir();
    size_t eventosPrevios = segundoValor.eventos.size();
    COMPROBAR(!aceptado(segundoValor.componente.procesarSolicitudSalida()));
    COMPROBAR(segundoValor.movimientos == 0 && segundoValor.eventos.size() == eventosPrevios);

    segundoValor.componente.establecerModo(ModoOperacion::MANUAL, diagnostico);
    eventosPrevios = segundoValor.eventos.size();
    COMPROBAR(!aceptado(segundoValor.componente.procesarSolicitudSalida()));
    COMPROBAR(segundoValor.movimientos == 0 && segundoValor.eventos.size() == eventosPrevios);

    segundoValor.componente.establecerModo(ModoOperacion::BLOQUEADO, diagnostico);
    eventosPrevios = segundoValor.eventos.size();
    const Resultado bloqueada = segundoValor.componente.procesarSolicitudSalida();
    COMPROBAR(!aceptado(bloqueada) && std::strcmp(bloqueada.motivo, "modo_bloqueado") == 0);
    COMPROBAR(segundoValor.movimientos == 0 && segundoValor.eventos.size() == eventosPrevios);
  });
  valorActual.casoPrueba("la salida no exige un Reed vigente si el ultimo estado era abierto", [] {
    EntornoPrueba segundoValor;
    segundoValor.abrir();
    Simulacion::ahora = Configuracion::ESPERA_SENSOR_MS;
    COMPROBAR(aceptado(segundoValor.componente.procesarSolicitudSalida()));
    COMPROBAR(segundoValor.movimientos == 1 &&
              segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
  });
  valorActual.casoPrueba("autocierre cuando la puerta comienza cerrada", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear(); COMPROBAR(segundoValor.componente.autocierrePendiente());
    Simulacion::ahora = 9999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    Simulacion::ahora = 10000; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 2);
    COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::BLOQUEADO);
  });
  valorActual.casoPrueba("el autocierre espera el cierre de una puerta abierta", [] {
    EntornoPrueba segundoValor; segundoValor.abrir(); segundoValor.desbloquear(); Simulacion::ahora = 15000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 1 && !segundoValor.componente.autocierrePendiente());
    segundoValor.cerrar(); Simulacion::ahora += 9999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    ++Simulacion::ahora; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 2);
  });
  valorActual.casoPrueba("abrir y cerrar usa el intervalo de relock de dos segundos", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear(); Simulacion::ahora = 7000; segundoValor.abrir();
    Simulacion::ahora = 8000; segundoValor.cerrar(); Simulacion::ahora = 9999; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 1); Simulacion::ahora = 10000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 2);
  });
  valorActual.casoPrueba("abrir sin cerrar no activa el rebloqueo", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear();
    Simulacion::ahora = 1000; segundoValor.abrir();
    Simulacion::ahora = 20000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 1 && !segundoValor.componente.autocierrePendiente());
  });
  valorActual.casoPrueba("puerta abierta 31 segundos emite una sola alerta con estado abierto", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.abrir();
    for (uint32_t segundo = 1; segundo <= 31; ++segundo) {
      Simulacion::ahora = segundo * 1000;
      segundoValor.componente.recibirLatido(Puerta::ABIERTA);
      segundoValor.componente.actualizar();
    }
    COMPROBAR(segundoValor.cantidadMotivo("puerta_abierta_prolongada") == 1);
    const Evento& evento = segundoValor.eventos.back();
    COMPROBAR(evento.tipo == TipoEvento::PUERTA && evento.resultado == ResultadoEvento::EJECUTADO);
    COMPROBAR(evento.origen == Origen::BORDE && evento.estadoPuerta == Puerta::ABIERTA);
  });
  valorActual.casoPrueba("cerrar y volver a abrir reinicia el episodio de alerta", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.abrir();
    Simulacion::ahora = 20000; segundoValor.componente.recibirLatido(Puerta::ABIERTA);
    Simulacion::ahora = 20001; segundoValor.cerrar();
    Simulacion::ahora = 21000; segundoValor.abrir();
    for (uint32_t segundo = 1; segundo < 30; ++segundo) {
      Simulacion::ahora = 21000 + segundo * 1000;
      segundoValor.componente.recibirLatido(Puerta::ABIERTA);
      segundoValor.componente.actualizar();
    }
    COMPROBAR(segundoValor.cantidadMotivo("puerta_abierta_prolongada") == 0);
    Simulacion::ahora = 51000;
    segundoValor.componente.recibirLatido(Puerta::ABIERTA);
    segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.cantidadMotivo("puerta_abierta_prolongada") == 1);
  });
  valorActual.casoPrueba("sensor desconocido cancela la alerta de puerta abierta", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.abrir();
    Simulacion::ahora = 20000; segundoValor.componente.recibirLatido(Puerta::ABIERTA);
    segundoValor.componente.invalidarSensor();
    Simulacion::ahora = 51000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.componente.estadoPuerta() == Puerta::DESCONOCIDO);
    COMPROBAR(segundoValor.cantidadMotivo("puerta_abierta_prolongada") == 0);
  });
  valorActual.casoPrueba("invalidar el sensor al abrir impide el rebloqueo", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear();
    Simulacion::ahora = 1000; segundoValor.abrir(); segundoValor.componente.invalidarSensor();
    Simulacion::ahora = 20000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.componente.estadoPuerta() == Puerta::DESCONOCIDO);
    COMPROBAR(segundoValor.movimientos == 1 && !segundoValor.componente.autocierrePendiente());
  });
  valorActual.casoPrueba("el modo manual omite el rebloqueo tras abrir y cerrar", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear();
    Simulacion::ahora = 1000; segundoValor.abrir();
    segundoValor.componente.establecerModo(ModoOperacion::MANUAL, diagnostico);
    Simulacion::ahora = 2000; segundoValor.cerrar();
    Simulacion::ahora = 20000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 1 && !segundoValor.componente.autocierrePendiente());
  });
  valorActual.casoPrueba("RFID, voz y consola usan el relock tras abrir y cerrar", [] {
    const Origen origenes[] = {Origen::RFID, Origen::VOZ, Origen::DIAGNOSTICO};
    for (Origen origen : origenes) {
      Simulacion::ahora = 0;
      EntornoPrueba segundoValor; segundoValor.cerrar();
      if (origen == Origen::RFID) {
        COMPROBAR(aceptado(segundoValor.componente.procesarUID(
          Configuracion::UID_TARJETA, Configuracion::LONGITUD_UID_TARJETA, origen)));
      } else {
        COMPROBAR(aceptado(segundoValor.componente.procesarAccion(Accion::DESBLOQUEAR, origen)));
      }
      Simulacion::ahora = 1000; segundoValor.abrir();
      Simulacion::ahora = 2000; segundoValor.cerrar();
      Simulacion::ahora = 3999; segundoValor.componente.actualizar();
      COMPROBAR(segundoValor.movimientos == 1);
      Simulacion::ahora = 4000; segundoValor.componente.actualizar();
      COMPROBAR(segundoValor.movimientos == 2);
    }
  });
  valorActual.casoPrueba("la desconexión cancela y una recuperación válida reinicia el intervalo completo", [] {
    EntornoPrueba segundoValor; segundoValor.componente.establecerAutocierre(40, diagnostico); segundoValor.cerrar(); segundoValor.desbloquear();
    Simulacion::ahora = 30000; segundoValor.componente.actualizar(); segundoValor.componente.actualizar();
    COMPROBAR(!segundoValor.componente.autocierrePendiente() && segundoValor.componente.estadoPuerta() == Puerta::DESCONOCIDO);
    COMPROBAR(segundoValor.cantidad(TipoEvento::SENSOR) == 2); // evento inicial de conexión y evento posterior de desconexión
    COMPROBAR(!segundoValor.componente.recibirLatido() && !segundoValor.componente.sensorVigente());
    Simulacion::ahora = 31000; COMPROBAR(segundoValor.componente.recibirLatido(Puerta::CERRADA));
    segundoValor.componente.recibirLatido(Puerta::CERRADA); COMPROBAR(segundoValor.cantidad(TipoEvento::SENSOR) == 3);
    Simulacion::ahora = 51000; segundoValor.componente.recibirLatido(Puerta::CERRADA);
    Simulacion::ahora = 70999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    ++Simulacion::ahora; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 2);
  });
  valorActual.casoPrueba("un mensaje inválido no renueva los datos del sensor", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); Simulacion::ahora = 29000;
    COMPROBAR(!segundoValor.componente.actualizarPuerta(static_cast<Puerta>(99)));
    COMPROBAR(!segundoValor.componente.recibirLatido()); Simulacion::ahora = 30000;
    COMPROBAR(!aceptado(segundoValor.bloquear()));
  });
  valorActual.casoPrueba("el modo manual omite el autocierre y el automatico evalua inmediatamente", [] {
    EntornoPrueba segundoValor; segundoValor.componente.establecerModo(ModoOperacion::MANUAL, diagnostico); segundoValor.cerrar(); segundoValor.desbloquear();
    Simulacion::ahora = 11000; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    segundoValor.componente.establecerModo(ModoOperacion::AUTOMATICO, diagnostico);
    Simulacion::ahora = 20999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    ++Simulacion::ahora; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 2);
  });
  valorActual.casoPrueba("el modo bloqueado cancela el autocierre sin forzar movimiento y rechaza el desbloqueo", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear(); segundoValor.abrir();
    segundoValor.componente.establecerModo(ModoOperacion::BLOQUEADO, diagnostico);
    COMPROBAR(!aceptado(segundoValor.desbloquear())); COMPROBAR(!segundoValor.componente.autocierrePendiente());
    Simulacion::ahora = 10000; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    COMPROBAR(!aceptado(segundoValor.componente.establecerModo(static_cast<ModoOperacion>(255), diagnostico)));
    COMPROBAR(segundoValor.componente.modoOperacion() == ModoOperacion::BLOQUEADO);
  });
  valorActual.casoPrueba("repetir el desbloqueo no mueve el cerrojo ni reinicia el temporizador", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear(); Simulacion::ahora = 9000; segundoValor.desbloquear();
    segundoValor.componente.recibirLatido(Puerta::CERRADA); Simulacion::ahora = 10000; segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 2);
    segundoValor.bloquear(); COMPROBAR(segundoValor.movimientos == 2 && segundoValor.cantidad(TipoEvento::BLOQUEO) == 1);
  });
  valorActual.casoPrueba("cambiar un retardo válido reinicia el intervalo completo", [] {
    EntornoPrueba segundoValor;
    COMPROBAR(!aceptado(segundoValor.componente.establecerAutocierre(4, diagnostico)));
    COMPROBAR(!aceptado(segundoValor.componente.establecerAutocierre(121, diagnostico)));
    COMPROBAR(!aceptado(segundoValor.componente.establecerAutocierre(UINT32_MAX, diagnostico)));
    COMPROBAR(aceptado(segundoValor.componente.establecerAutocierre(120, diagnostico)));
    segundoValor.cerrar(); segundoValor.desbloquear(); Simulacion::ahora = 9000;
    COMPROBAR(aceptado(segundoValor.componente.establecerAutocierre(5, diagnostico)));
    Simulacion::ahora = 13999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    ++Simulacion::ahora; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 2);
  });
  valorActual.casoPrueba("el fallo del servo conserva el estado y no reporta movimiento", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.emitirOrden = false;
    COMPROBAR(!aceptado(segundoValor.bloquear()));
    COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESCONOCIDO);
    COMPROBAR(segundoValor.cantidad(TipoEvento::BLOQUEO) == 0);
    COMPROBAR(std::strcmp(segundoValor.eventos.back().motivo, "fallo_orden_servo") == 0);
    segundoValor.componente.alMover(nullptr); COMPROBAR(!aceptado(segundoValor.desbloquear()));
  });
  valorActual.casoPrueba("el fallo del autocierre no reintenta en cada ciclo", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear(); segundoValor.emitirOrden = false;
    Simulacion::ahora = 10000; segundoValor.componente.actualizar(); segundoValor.componente.actualizar(); segundoValor.componente.actualizar();
    COMPROBAR(segundoValor.movimientos == 2 && !segundoValor.componente.autocierrePendiente());
    COMPROBAR(segundoValor.componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
  });
  valorActual.casoPrueba("la notificación de movimiento precede al cambio de estado y al evento", [] {
    ControladorCerradura componente;
    componente.alMover([&](Accion) {
      COMPROBAR(componente.estadoCerrojo() == EstadoCerrojo::DESCONOCIDO); return true;
    });
    COMPROBAR(aceptado(componente.procesarAccion(Accion::DESBLOQUEAR, diagnostico)));
    COMPROBAR(componente.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
  });
  valorActual.casoPrueba("los eventos son copias con secuencia e indicador de simulación", [] {
    EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear(); const auto copia = segundoValor.eventos;
    segundoValor.abrir(); segundoValor.componente.establecerModo(ModoOperacion::MANUAL, diagnostico);
    for (size_t indice = 0; indice < segundoValor.eventos.size(); ++indice) {
      COMPROBAR(segundoValor.eventos[indice].secuencia == indice + 1 && segundoValor.eventos[indice].simulado);
    }
    COMPROBAR(copia[0].estadoPuerta == Puerta::CERRADA && copia[0].modoOperacion == ModoOperacion::AUTOMATICO);
    COMPROBAR(copia[0].origen == diagnostico && std::strcmp(copia[0].motivo, "sensor_conectado") == 0);
  });
  valorActual.casoPrueba("desbordamiento de millis durante autocierre y vencimiento del sensor", [] {
    Simulacion::ahora = UINT32_MAX - 5000; EntornoPrueba segundoValor; segundoValor.cerrar(); segundoValor.desbloquear();
    Simulacion::ahora += 9999; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 1);
    ++Simulacion::ahora; segundoValor.componente.actualizar(); COMPROBAR(segundoValor.movimientos == 2);
    Simulacion::ahora += 20000; segundoValor.componente.actualizar(); COMPROBAR(!segundoValor.componente.sensorVigente());
  });
  valorActual.casoPrueba("el servo permanece desconectado al iniciar y valida posiciones", [] {
    ServoCerradura servo(13, 700); COMPROBAR(servo.iniciar());
    COMPROBAR(Simulacion::escrituras == 0); COMPROBAR(!servo.moverA(45));
    Simulacion::falloConexion = true; COMPROBAR(!servo.bloquear() && Simulacion::escrituras == 0);
    Simulacion::falloConexion = false; COMPROBAR(servo.bloquear() && Simulacion::ultimoAngulo == 0);
    Simulacion::ahora = 700; servo.actualizar(); Simulacion::falloConexion = true;
    COMPROBAR(!servo.desbloquear()); ServoCerradura servoInvalido(35, 700);
    COMPROBAR(!servoInvalido.iniciar() && !servoInvalido.desbloquear());
  });
  valorActual.casoPrueba("el servo de banco recibe 0, 90 y 0 con reconexion entre ordenes", [] {
    ServoCerradura servo(Configuracion::PIN_SERVO, Configuracion::DESCONEXION_SERVO_MS);
    COMPROBAR(servo.iniciar() && Simulacion::escrituras == 0);
    COMPROBAR(servo.bloquear() && Simulacion::ultimoAngulo == 0);
    Simulacion::ahora += Configuracion::DESCONEXION_SERVO_MS;
    servo.actualizar();
    Simulacion::falloConexion = true;
    COMPROBAR(!servo.desbloquear() && Simulacion::escrituras == 1);
    Simulacion::falloConexion = false;
    COMPROBAR(servo.desbloquear() && Simulacion::ultimoAngulo == 90);
    Simulacion::ahora += 10000;
    servo.actualizar();
    COMPROBAR(Simulacion::escrituras == 2 && Simulacion::ultimoAngulo == 90);
    COMPROBAR(servo.bloquear() && Simulacion::escrituras == 3 && Simulacion::ultimoAngulo == 0);
  });
  valorActual.casoPrueba("el servo se desconecta correctamente al desbordarse millis", [] {
    ServoCerradura servo(13, 700); servo.iniciar(); Simulacion::ahora = UINT32_MAX - 300;
    COMPROBAR(servo.desbloquear()); Simulacion::ahora += 699; servo.actualizar();
    Simulacion::falloConexion = true; COMPROBAR(servo.bloquear()); // todavia conectado
    Simulacion::ahora += 700; servo.actualizar(); COMPROBAR(!servo.bloquear());
  });
  valorActual.casoPrueba("el analizador incremental descarta desbordamientos y valida enteros completos", [] {
    MonitorSerie mensajeActual;
    for (char componente : std::string("  ESTADO  ")) COMPROBAR(mensajeActual.recibir(componente) == MonitorSerie::Resultado::INCOMPLETO);
    COMPROBAR(mensajeActual.recibir('\r') == MonitorSerie::Resultado::LISTO);
    COMPROBAR(std::strcmp(mensajeActual.linea(), "estado") == 0);
    COMPROBAR(mensajeActual.recibir('\n') == MonitorSerie::Resultado::INCOMPLETO);
    for (int indice = 0; indice < 100; ++indice) mensajeActual.recibir('a');
    COMPROBAR(mensajeActual.recibir('\n') == MonitorSerie::Resultado::INVALIDO);
    mensajeActual.recibir('\0'); mensajeActual.recibir('x'); COMPROBAR(mensajeActual.recibir('\n') == MonitorSerie::Resultado::INVALIDO);
    uint32_t valor = 0; COMPROBAR(MonitorSerie::interpretarSinSigno("120", valor) && valor == 120);
    COMPROBAR(!MonitorSerie::interpretarSinSigno("10x", valor)); COMPROBAR(!MonitorSerie::interpretarSinSigno("-5", valor));
    COMPROBAR(!MonitorSerie::interpretarSinSigno("", valor)); COMPROBAR(!MonitorSerie::interpretarSinSigno("4294967296", valor));
    COMPROBAR(MonitorSerie::interpretarSinSigno("4294967295", valor) && valor == UINT32_MAX);
  });
  return valorActual.resultado();
}
