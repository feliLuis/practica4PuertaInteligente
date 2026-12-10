#include "ContenidoTelemetriaAWS.h"
#include "SoportePruebas.h"
#include <cstring>

int main() {
  ConjuntoPruebas conjuntoPruebas;
  constexpr char id[] = "1795550000000#0123456789abcdef0123456789abcdef";
  ContenidoAWS::Instantanea instantanea{Protocolo::EstadoPuerta::DESCONOCIDO, EstadoCerrojo::DESCONOCIDO,
                                ModoOperacion::BLOQUEADO, 21};
  char contenido[640];
  conjuntoPruebas.casoPrueba("Shadow reporta el estado estimado mediante el contrato de Alexa", [&] {
    COMPROBAR(ContenidoAWS::estadoReportado(contenido, sizeof(contenido), instantanea, 1795550000000LL) &&
              strcmp(contenido, "{\"state\":{\"reported\":{\"estadoPuerta\":\"desconocido\","
                  "\"estadoCerrojo\":\"desconocido\",\"modoOperacion\":\"bloqueado\",\"segundosAutocierre\":21,"
                  "\"sensoresDisponibles\":false,\"marcaTiempo\":1795550000000}}}") == 0);
  });
  conjuntoPruebas.casoPrueba("Shadow del banco separa autorización, orden y posición mecánica", [&] {
    auto banco = instantanea;
    banco.bancoRFID.activo = true;
    COMPROBAR(ContenidoAWS::estadoReportado(contenido, sizeof(contenido), banco, 1795550000000LL));
    COMPROBAR(strstr(contenido, "\"activo\":true") &&
              strstr(contenido, "\"ultimoAlias\":null") &&
              strstr(contenido, "\"resultadoAutorizacion\":\"sin_lectura\"") &&
              strstr(contenido, "\"posicionOrdenadaSG90\":null") &&
              strstr(contenido, "\"marcaTiempo\":null") &&
              strstr(contenido, "\"marcaTiempoServo\":null"));
    banco.bancoRFID.alias = ContenidoAWS::AliasBanco::TARJETA_1;
    banco.bancoRFID.autorizada = true;
    banco.bancoRFID.posicionOrdenadaSG90 = 90;
    banco.bancoRFID.marcaTiempo = 1795550000001LL;
    banco.bancoRFID.marcaTiempoServo = 1795550000002LL;
    COMPROBAR(ContenidoAWS::estadoReportado(contenido, sizeof(contenido), banco, 1795550000003LL));
    COMPROBAR(strstr(contenido, "\"ultimoAlias\":\"tarjeta-1\"") &&
              strstr(contenido, "\"posicionOrdenadaSG90\":90") &&
              strstr(contenido, "\"posicionMecanicaConfirmada\":false") &&
              strstr(contenido, "\"marcaTiempo\":1795550000001") &&
              strstr(contenido, "\"marcaTiempoServo\":1795550000002"));
    const auto orden90 = banco;
    banco.bancoRFID.posicionOrdenadaSG90 = 0;
    banco.bancoRFID.marcaTiempoServo = 1795550000003LL;
    COMPROBAR(!ContenidoAWS::mismoEstado(orden90, banco));
    COMPROBAR(ContenidoAWS::estadoReportado(contenido, sizeof(contenido), banco, 1795550000004LL));
    COMPROBAR(strstr(contenido, "\"posicionOrdenadaSG90\":0") &&
              strstr(contenido, "\"marcaTiempo\":1795550000001") &&
              strstr(contenido, "\"marcaTiempoServo\":1795550000003"));
    banco = orden90;
    banco.bancoRFID.alias = ContenidoAWS::AliasBanco::TARJETA_2;
    banco.bancoRFID.autorizada = false;
    COMPROBAR(!ContenidoAWS::mismoEstado(orden90, banco));
    COMPROBAR(ContenidoAWS::estadoReportado(contenido, sizeof(contenido), banco, 1795550000004LL));
    COMPROBAR(strstr(contenido, "\"resultadoAutorizacion\":\"rechazada\"") &&
              strstr(contenido, "\"posicionOrdenadaSG90\":90"));
  });
  conjuntoPruebas.casoPrueba("Marca anterior a SNTP se reconstruye desde el reloj monotónico", [&] {
    COMPROBAR(ContenidoAWS::reconstruirMarca(0, 1000, 6000, 1795550001000LL) == 1795549996000LL);
    COMPROBAR(ContenidoAWS::reconstruirMarca(0, 0xFFFFFFF0u, 0x10u, 1795550001000LL) == 1795550000968LL);
    COMPROBAR(ContenidoAWS::reconstruirMarca(1795550000001LL, 1000, 6000, 1795550001000LL) == 1795550000001LL);
  });
  conjuntoPruebas.casoPrueba("Shadow tras arranque sin lectura RFID conserva solo marcas válidas", [&] {
    auto arranque = instantanea;
    arranque.modoOperacion = ModoOperacion::AUTOMATICO;
    arranque.segundosAutocierre = 10;
    arranque.bancoRFID.activo = true;
    arranque.bancoRFID.posicionOrdenadaSG90 = 0;
    arranque.bancoRFID.marcaTiempoServo =
        ContenidoAWS::reconstruirMarca(0, 1000, 6000, 1795550001000LL);
    COMPROBAR(arranque.bancoRFID.marcaTiempoServo == 1795549996000LL);
    COMPROBAR(ContenidoAWS::estadoReportado(contenido, sizeof(contenido), arranque, 1795550002000LL) &&
              strcmp(contenido, "{\"state\":{\"reported\":{\"estadoPuerta\":\"desconocido\","
                  "\"estadoCerrojo\":\"desconocido\",\"modoOperacion\":\"automatico\","
                  "\"segundosAutocierre\":10,\"sensoresDisponibles\":false,\"marcaTiempo\":1795550002000,"
                  "\"bancoRFID\":{\"activo\":true,\"ultimoAlias\":null,"
                  "\"resultadoAutorizacion\":\"sin_lectura\",\"posicionOrdenadaSG90\":0,"
                  "\"posicionMecanicaConfirmada\":false,\"marcaTiempo\":null,"
                  "\"marcaTiempoServo\":1795549996000}}}}") == 0);
  });

  Evento acceso{};
  acceso.tipo = TipoEvento::ACCESO;
  acceso.origen = Origen::RFID;
  acceso.resultado = ResultadoEvento::EJECUTADO;
  acceso.estadoCerrojo = EstadoCerrojo::DESBLOQUEADO;
  acceso.estadoPuerta = Protocolo::EstadoPuerta::CERRADA;
  acceso.modoOperacion = ModoOperacion::AUTOMATICO;
  acceso.secuencia = 8;
  strcpy(acceso.motivo, "credencial_autorizada");
  strcpy(acceso.idCredencial, "identificador-local");
  conjuntoPruebas.casoPrueba("Los eventos RFID omiten la identificación local y conservan el identificador del evento", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), acceso, 10, id, true) &&
              strstr(contenido, "\"tipoEvento\":\"acceso\"") && strstr(contenido, "\"origen\":\"rfid\"") &&
              strstr(contenido, "\"idEvento\":\"1795550000000#0123456789abcdef0123456789abcdef\"") &&
              strstr(contenido, "\"marcaTiempo\":1795550000000") &&
              strstr(contenido, "\"sensoresDisponibles\":true") &&
              strstr(contenido, "\"motivo\":\"credencial_autorizada\"") &&
              strstr(contenido, "\"diferido\":true") && !strstr(contenido, "identificador-local"));
  });

  Evento alertaPuerta{};
  alertaPuerta.tipo = TipoEvento::PUERTA;
  alertaPuerta.origen = Origen::BORDE;
  alertaPuerta.resultado = ResultadoEvento::EJECUTADO;
  alertaPuerta.estadoPuerta = Protocolo::EstadoPuerta::ABIERTA;
  alertaPuerta.estadoCerrojo = EstadoCerrojo::DESCONOCIDO;
  alertaPuerta.modoOperacion = ModoOperacion::AUTOMATICO;
  alertaPuerta.secuencia = 11;
  strcpy(alertaPuerta.motivo, "puerta_abierta_prolongada");
  conjuntoPruebas.casoPrueba("la alerta de puerta prolongada se serializa con los valores permitidos", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), alertaPuerta, 10, id, false));
    COMPROBAR(strstr(contenido, "\"tipoEvento\":\"puerta\"") &&
              strstr(contenido, "\"resultado\":\"ejecutado\"") &&
              strstr(contenido, "\"origen\":\"borde\"") &&
              strstr(contenido, "\"estadoPuerta\":\"abierta\"") &&
              strstr(contenido, "\"motivo\":\"puerta_abierta_prolongada\""));
  });

  Evento salida{};
  salida.tipo = TipoEvento::ACCESO;
  salida.origen = Origen::BORDE;
  salida.resultado = ResultadoEvento::EJECUTADO;
  salida.estadoPuerta = Protocolo::EstadoPuerta::CERRADA;
  salida.estadoCerrojo = EstadoCerrojo::DESBLOQUEADO;
  salida.modoOperacion = ModoOperacion::AUTOMATICO;
  salida.secuencia = 12;
  strcpy(salida.motivo, "salida_sensor");
  conjuntoPruebas.casoPrueba("la salida por sensor usa enums aceptados y omite la credencial", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), salida, 10, id, false));
    COMPROBAR(strstr(contenido, "\"tipoEvento\":\"acceso\"") &&
              strstr(contenido, "\"origen\":\"borde\"") &&
              strstr(contenido, "\"resultado\":\"ejecutado\"") &&
              strstr(contenido, "\"motivo\":\"salida_sensor\"") &&
              !strstr(contenido, "idCredencial"));
  });

  acceso.tipo = TipoEvento::BLOQUEO;
  acceso.origen = Origen::BORDE;
  acceso.estadoCerrojo = EstadoCerrojo::BLOQUEADO;
  conjuntoPruebas.casoPrueba("La orden PWM de bloqueo se registra sin confirmar el movimiento fisico", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), acceso, 10, id, false) &&
          strstr(contenido, "\"tipoEvento\":\"bloqueo\"") && strstr(contenido, "\"estadoCerrojo\":\"bloqueado\""));
  });
  acceso.resultado = ResultadoEvento::RECHAZADO;
  conjuntoPruebas.casoPrueba("Las solicitudes de bloqueo rechazadas no se clasifican como orden PWM emitida", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), acceso, 10, id, false) &&
          strstr(contenido, "\"tipoEvento\":\"solicitud\"") && strstr(contenido, "\"resultado\":\"rechazado\""));
  });

  Evento pwmBanco{};
  pwmBanco.tipo = TipoEvento::SOLICITUD;
  pwmBanco.origen = Origen::BORDE;
  pwmBanco.resultado = ResultadoEvento::EJECUTADO;
  pwmBanco.estadoPuerta = Protocolo::EstadoPuerta::CERRADA;
  pwmBanco.estadoCerrojo = EstadoCerrojo::DESCONOCIDO;
  pwmBanco.modoOperacion = ModoOperacion::AUTOMATICO;
  pwmBanco.secuencia = 9;
  strcpy(pwmBanco.motivo, "orden_pwm_0_emitida_bloqueo_control");
  conjuntoPruebas.casoPrueba("El retorno PWM se publica como solicitud sin confirmación mecánica", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), pwmBanco, 10, id, false) &&
              strstr(contenido, "\"origen\":\"borde\"") &&
              strstr(contenido, "\"tipoEvento\":\"solicitud\"") &&
              strstr(contenido, "\"estadoCerrojo\":\"desconocido\"") &&
              strstr(contenido, "\"motivo\":\"orden_pwm_0_emitida_bloqueo_control\""));
  });

  Evento voz{};
  voz.tipo = TipoEvento::DESBLOQUEO;
  voz.origen = Origen::VOZ;
  voz.resultado = ResultadoEvento::EJECUTADO;
  voz.estadoPuerta = Protocolo::EstadoPuerta::DESCONOCIDO;
  voz.estadoCerrojo = EstadoCerrojo::DESBLOQUEADO;
  voz.modoOperacion = ModoOperacion::AUTOMATICO;
  voz.secuencia = 10;
  strcpy(voz.motivo, "orden_sg90_90_emitida");
  strcpy(voz.idCredencial, "tarjeta-2");
  conjuntoPruebas.casoPrueba("Las ordenes por voz se registran sin identidad de tarjeta", [&] {
    COMPROBAR(ContenidoAWS::evento(contenido, sizeof(contenido), voz, 10, id, false) &&
              strstr(contenido, "\"tipoEvento\":\"desbloqueo\"") &&
              strstr(contenido, "\"origen\":\"voz\"") &&
              strstr(contenido, "\"motivo\":\"orden_sg90_90_emitida\"") &&
              !strstr(contenido, "idCredencial"));
  });

  acceso.simulado = true;
  bool simuladoOmitido = !ContenidoAWS::evento(contenido, sizeof(contenido), acceso, 10, id, false);
  acceso.simulado = false;
  acceso.origen = Origen::DIAGNOSTICO;
  conjuntoPruebas.casoPrueba("Los eventos de diagnóstico y simulación permanecen locales", [&] {
    COMPROBAR(simuladoOmitido && !ContenidoAWS::evento(contenido, sizeof(contenido), acceso, 10, id, false));
  });

  conjuntoPruebas.casoPrueba("Las lecturas periódicas conservan el Reed desconocido y rechazan JSON truncado", [&] {
    COMPROBAR(ContenidoAWS::lectura(contenido, sizeof(contenido), instantanea, id) &&
              strstr(contenido, "\"tipoEvento\":\"lectura\"") && strstr(contenido, "\"estadoPuerta\":\"desconocido\"") &&
              !ContenidoAWS::lectura(contenido, 8, instantanea, id));
  });
  return conjuntoPruebas.resultado();
}
