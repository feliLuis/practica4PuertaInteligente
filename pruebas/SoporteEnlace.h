#pragma once
#include "SoportePruebas.h"
#include "CanalConfiable.h"
#include "GestorEnlaceControl.h"
#include "GestorEnlaceSensores.h"
#include "configuracion.h"
#include <vector>
#include <cstring>

struct EnlaceSimulado:EnlaceLocal{
 bool inicioCorrecto=true,estaListo=true,envioCorrecto=true;std::vector<Protocolo::Mensaje> enviados;std::function<void(const Protocolo::Mensaje&)> receptor;
 bool iniciar()override{return inicioCorrecto;}bool enviar(const Protocolo::Mensaje&mensajeActual)override{if(envioCorrecto)enviados.push_back(mensajeActual);return envioCorrecto;}
 void alRecibir(std::function<void(const Protocolo::Mensaje&)>componente)override{receptor=componente;}bool listo()const override{return estaListo;}
 void inyectar(const Protocolo::Mensaje&mensajeActual){if(receptor)receptor(mensajeActual);}
};
Protocolo::Mensaje mensaje(Protocolo::Tipo tipo,uint32_t session,uint32_t secuencia,Protocolo::EstadoPuerta puerta=Protocolo::EstadoPuerta::DESCONOCIDO){Protocolo::Mensaje mensajeActual{};mensajeActual.version=Protocolo::VERSION;mensajeActual.tipo=tipo;mensajeActual.idSesion=session;mensajeActual.secuencia=secuencia;mensajeActual.estadoPuerta=puerta;return mensajeActual;}
Protocolo::Mensaje respuesta(uint32_t session,uint32_t secuencia,uint32_t sesionDestino,uint32_t secuenciaDestino,Protocolo::EstadoPuerta puerta){auto mensajeActual=mensaje(Protocolo::Tipo::RESPUESTA_ESTADO,session,secuencia,puerta);mensajeActual.sesionCorrelacionada=sesionDestino;mensajeActual.secuenciaCorrelacionada=secuenciaDestino;return mensajeActual;}

struct EntornoControl{
 EnlaceSimulado enlace;CanalConfiable canal{enlace,100};ControladorCerradura controlador{true};GestorEnlaceControl gestor{controlador,canal};int movimientos=0;std::vector<Evento> eventos;
 EntornoControl(){controlador.alOcurrirEvento([this](const Evento&eventoActual){eventos.push_back(eventoActual);});controlador.alMover([this](Accion){++movimientos;return true;});COMPROBAR(gestor.iniciar());}
 void sensor(Protocolo::Mensaje mensajeActual){enlace.inyectar(mensajeActual);}void cerrar(uint32_t secuencia=1){
 // El doble confirma la solicitud inicial, igual que un par real.
 auto ack=mensaje(Protocolo::Tipo::ACK,200,1);ack.sesionCorrelacionada=100;
 ack.secuenciaCorrelacionada=enlace.enviados.front().secuencia;enlace.inyectar(ack);
 sensor(mensaje(Protocolo::Tipo::ESTADO_REED,200,secuencia,Protocolo::EstadoPuerta::CERRADA));}
 void desbloquear(){COMPROBAR(controlador.procesarAccion(Accion::DESBLOQUEAR,Origen::DIAGNOSTICO).resultado==ResultadoEvento::EJECUTADO);}
 uint32_t solicitud(){COMPROBAR(gestor.solicitarBloqueo(Origen::DIAGNOSTICO));return enlace.enviados.back().secuencia;}
};

