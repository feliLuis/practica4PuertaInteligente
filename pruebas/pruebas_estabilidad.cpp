#include "SoporteEnlace.h"
#include "MonitorSerie.h"

int main() {
  ConjuntoPruebas pruebas;
  pruebas.casoPrueba("el autocierre no se rearma durante la confirmacion Reed", [] {
    EntornoControl entorno;
    int inicios = 0;
    entorno.controlador.alOcurrirEvento([&](const Evento& evento) {
      if (strcmp(evento.motivo, "temporizador_autocierre_iniciado") == 0) ++inicios;
    });
    entorno.cerrar(); entorno.desbloquear();
    for (uint32_t segundo = 1; segundo <= 10; ++segundo) {
      Simulacion::ahora = segundo * 1000;
      entorno.sensor(mensaje(Protocolo::Tipo::LATIDO, 200, segundo + 1, Protocolo::EstadoPuerta::CERRADA));
      entorno.gestor.actualizar();
    }
    COMPROBAR(entorno.gestor.confirmacionPendiente());
    const uint32_t solicitud = entorno.enlace.enviados.back().secuencia;
    entorno.sensor(mensaje(Protocolo::Tipo::LATIDO, 200, 12, Protocolo::EstadoPuerta::CERRADA));
    entorno.sensor(respuesta(200, 13, 100, solicitud, Protocolo::EstadoPuerta::CERRADA));
    COMPROBAR(inicios == 1 && entorno.movimientos == 3 && !entorno.controlador.autocierrePendiente());
  });
  pruebas.casoPrueba("descubrir la primera sesion conserva el reintento inicial", [] {
    EntornoControl entorno;
    entorno.sensor(mensaje(Protocolo::Tipo::ESTADO_REED, 200, 1, Protocolo::EstadoPuerta::CERRADA));
    Simulacion::ahora = 200; entorno.gestor.actualizar();
    COMPROBAR(entorno.canal.estadisticas().reintentos == 1);
  });
  pruebas.casoPrueba("los latidos confirmados mantienen disponibilidad bidireccional en reposo", [] {
    EnlaceSimulado enlace;
    CanalConfiable canal(enlace, 300);
    GestorEnlaceSensores sensores(canal);
    sensores.iniciar();
    for (uint32_t segundo = 1; segundo <= 12; ++segundo) {
      Simulacion::ahora = segundo * 1000;
      COMPROBAR(sensores.enviarLatido(Protocolo::EstadoPuerta::CERRADA));
      auto ack = mensaje(Protocolo::Tipo::ACK, 100, segundo);
      ack.sesionCorrelacionada = 300;
      ack.secuenciaCorrelacionada = enlace.enviados.back().secuencia;
      enlace.inyectar(ack);
      COMPROBAR(canal.enLinea());
    }
    Simulacion::ahora += 3000;
    COMPROBAR(!canal.enLinea());
    auto obsoleto = mensaje(Protocolo::Tipo::ACK, 100, 99);
    obsoleto.sesionCorrelacionada = 300; obsoleto.secuenciaCorrelacionada = 999;
    enlace.inyectar(obsoleto);
    COMPROBAR(!canal.enLinea());
  });
  pruebas.casoPrueba("UID sobredimensionado o nulo se rechaza antes de copiar", [] {
    EnlaceSimulado enlace; CanalConfiable canal(enlace, 10); canal.iniciar();
    uint8_t uid[11]{};
    COMPROBAR(canal.enviar(Protocolo::Tipo::RFID_PRESENTADO, Protocolo::EstadoPuerta::CERRADA, uid, 11) == 0);
    COMPROBAR(canal.enviar(Protocolo::Tipo::RFID_PRESENTADO, Protocolo::EstadoPuerta::CERRADA, nullptr, 4) == 0);
    COMPROBAR(enlace.enviados.empty());
  });
  pruebas.casoPrueba("consola incremental admite fragmentos y CRLF sin esperar", [] {
    MonitorSerie monitor;
    for (char caracter : std::string("enlace ")) COMPROBAR(monitor.recibir(caracter) == MonitorSerie::Resultado::INCOMPLETO);
    for (char caracter : std::string("estado")) monitor.recibir(caracter);
    COMPROBAR(monitor.recibir('\r') == MonitorSerie::Resultado::LISTO);
    COMPROBAR(strcmp(monitor.linea(), "enlace estado") == 0);
    COMPROBAR(monitor.recibir('\n') == MonitorSerie::Resultado::INCOMPLETO);
  });
  pruebas.casoPrueba("cambiar a manual cancela una confirmacion automatica anterior", [] {
    EntornoControl entorno; entorno.cerrar(); entorno.desbloquear();
    COMPROBAR(entorno.gestor.solicitarBloqueo(Origen::BORDE));
    const uint32_t solicitud = entorno.enlace.enviados.back().secuencia;
    entorno.controlador.establecerModo(ModoOperacion::MANUAL, Origen::DIAGNOSTICO);
    entorno.sensor(respuesta(200, 2, 100, solicitud, Protocolo::EstadoPuerta::CERRADA));
    COMPROBAR(!entorno.gestor.confirmacionPendiente() && entorno.movimientos == 2);
  });
  pruebas.casoPrueba("Reed perdido se reintenta antes de transmitir el latido posterior", [] {
    EnlaceSimulado salida, entrada;
    CanalConfiable emisor(salida,100), receptor(entrada,200);
    std::vector<Protocolo::EstadoPuerta> estados;
    receptor.alRecibirMensaje([&](const Protocolo::Mensaje& dato) {
      if (estados.empty()) COMPROBAR(entrada.enviados.empty()); // ACK posterior a entrega.
      estados.push_back(dato.estadoPuerta);
    });
    emisor.iniciar(); receptor.iniciar();
    auto reed=emisor.enviar(Protocolo::Tipo::ESTADO_REED,Protocolo::EstadoPuerta::ABIERTA);
    auto latido=emisor.enviar(Protocolo::Tipo::LATIDO,Protocolo::EstadoPuerta::CERRADA);
    COMPROBAR(salida.enviados.size()==1 && emisor.pendientes()==2);
    Simulacion::ahora=200; emisor.actualizar(); // Se pierde solo el primer intento.
    COMPROBAR(salida.enviados.back().secuencia==reed);
    entrada.inyectar(salida.enviados.back());
    salida.inyectar(entrada.enviados.back());
    COMPROBAR(salida.enviados.back().secuencia==latido);
    entrada.inyectar(salida.enviados.back());
    salida.inyectar(entrada.enviados.back());
    COMPROBAR(estados.size()==2 && estados[0]==Protocolo::EstadoPuerta::ABIERTA && estados[1]==Protocolo::EstadoPuerta::CERRADA);
    COMPROBAR(emisor.pendientes()==0);
  });
  pruebas.casoPrueba("duplicados conocidos reciben ACK pero atrasados no entregados no lo reciben", [] {
    EnlaceSimulado enlace; CanalConfiable canal(enlace,100); int entregas=0;
    canal.alRecibirMensaje([&](const Protocolo::Mensaje&){++entregas;}); canal.iniciar();
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,3));
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,4));
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,3)); // ACK perdido, entrega conocida.
    COMPROBAR(entregas==2 && enlace.enviados.size()==3 && canal.estadisticas().duplicados==1);
    enlace.inyectar(mensaje(Protocolo::Tipo::ESTADO_REED,200,2,Protocolo::EstadoPuerta::ABIERTA));
    COMPROBAR(entregas==2 && enlace.enviados.size()==3 && canal.estadisticas().rechazadosSinACK==1);
  });
  pruebas.casoPrueba("cola llena y desconexion no reproducen eventos despues del plazo", [] {
    EnlaceSimulado enlace; CanalConfiable canal(enlace,100); canal.iniciar();
    for(int i=0;i<4;++i) COMPROBAR(canal.enviar(Protocolo::Tipo::LATIDO)!=0);
    COMPROBAR(canal.enviar(Protocolo::Tipo::LATIDO)==0 && canal.pendientes()==4);
    COMPROBAR(enlace.enviados.size()==1);
    Simulacion::ahora=600; canal.actualizar();
    COMPROBAR(canal.pendientes()==0 && canal.estadisticas().agotados==4);
    COMPROBAR(canal.estadisticas().desbordamientosCola==1 && enlace.enviados.size()==1);
  });
  pruebas.casoPrueba("un ACK de un mensaje aun no transmitido no adelanta la cola", [] {
    EnlaceSimulado enlace; CanalConfiable canal(enlace,100); canal.iniciar();
    canal.enviar(Protocolo::Tipo::LATIDO);
    auto siguiente=canal.enviar(Protocolo::Tipo::LATIDO);
    auto ack=mensaje(Protocolo::Tipo::ACK,200,1);
    ack.sesionCorrelacionada=100;ack.secuenciaCorrelacionada=siguiente;enlace.inyectar(ack);
    COMPROBAR(canal.pendientes()==2 && canal.estadisticas().confirmaciones==0 && enlace.enviados.size()==1);
  });
  pruebas.casoPrueba("la secuencia admite vuelta a uno sin aceptar lecturas anteriores", [] {
    EnlaceSimulado enlace; CanalConfiable canal(enlace,100); int entregas=0;
    canal.alRecibirMensaje([&](const Protocolo::Mensaje&){++entregas;});canal.iniciar();
    for(uint32_t secuencia:{UINT32_MAX-1,UINT32_MAX,uint32_t(1)})
      enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,secuencia));
    COMPROBAR(entregas==3 && enlace.enviados.size()==3);
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,UINT32_MAX-2));
    COMPROBAR(entregas==3 && enlace.enviados.size()==3);
  });
  pruebas.casoPrueba("sin consumidor no hay ACK y el cambio de sesion contabiliza cancelaciones", [] {
    EnlaceSimulado enlace; CanalConfiable canal(enlace,100);canal.iniciar();
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,1));
    COMPROBAR(enlace.enviados.empty() && canal.estadisticas().entregados==0);
    canal.alRecibirMensaje([](const Protocolo::Mensaje&){});
    canal.enviar(Protocolo::Tipo::LATIDO);canal.enviar(Protocolo::Tipo::LATIDO);
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,201,1));
    COMPROBAR(canal.pendientes()==0 && canal.estadisticas().canceladosSesion==2);
    auto antes=enlace.enviados.size();
    enlace.inyectar(mensaje(Protocolo::Tipo::LATIDO,200,2));
    COMPROBAR(enlace.enviados.size()==antes);
  });
  return pruebas.resultado();
}
