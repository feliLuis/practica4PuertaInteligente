#include "SoportePruebas.h"
#include "IndicadoresLocales.h"
#include "configuracion.h"

int main() {
  ConjuntoPruebas valorActual;
  valorActual.casoPrueba("inicia los pines y refleja el estado de cerrojo y puerta", [] {
    IndicadoresLocales indicadores;
    indicadores.iniciar();
    COMPROBAR(Simulacion::modoOperacion[Configuracion::PIN_LED_DESBLOQUEADO] == OUTPUT);
    COMPROBAR(Simulacion::modoOperacion[Configuracion::PIN_LED_PUERTA_ABIERTA] == OUTPUT);
    COMPROBAR(Simulacion::modoOperacion[Configuracion::PIN_BUZZER] == OUTPUT);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_DESBLOQUEADO] == LOW);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_PUERTA_ABIERTA] == LOW);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);

    indicadores.actualizarEstado(EstadoCerrojo::DESBLOQUEADO, Protocolo::EstadoPuerta::CERRADA);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_DESBLOQUEADO] == HIGH);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_PUERTA_ABIERTA] == LOW);
    indicadores.actualizarEstado(EstadoCerrojo::BLOQUEADO, Protocolo::EstadoPuerta::ABIERTA);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_DESBLOQUEADO] == LOW);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_PUERTA_ABIERTA] == HIGH);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
  });
  valorActual.casoPrueba("el LED de puerta desconocida alterna cada 500 ms", [] {
    IndicadoresLocales indicadores;
    indicadores.iniciar();
    indicadores.actualizarEstado(EstadoCerrojo::DESCONOCIDO, Protocolo::EstadoPuerta::DESCONOCIDO);
    Simulacion::ahora = 499; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_PUERTA_ABIERTA] == LOW);
    Simulacion::ahora = 500; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_PUERTA_ABIERTA] == HIGH);
    Simulacion::ahora = 1000; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_LED_PUERTA_ABIERTA] == LOW);
  });
  valorActual.casoPrueba("los patrones autorizado y denegado generan uno y tres pitidos", [] {
    IndicadoresLocales indicadores;
    indicadores.iniciar();
    indicadores.patronAutorizado();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    Simulacion::ahora = 100; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    Simulacion::ahora = 1000; indicadores.patronDenegado(); indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    Simulacion::ahora = 1100; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    Simulacion::ahora = 1200; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    Simulacion::ahora = 1300; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    Simulacion::ahora = 1400; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    Simulacion::ahora = 1500; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
  });
  valorActual.casoPrueba("la alerta de puerta abierta es intermitente y se detiene al cerrar", [] {
    IndicadoresLocales indicadores;
    indicadores.iniciar();
    indicadores.actualizarEstado(EstadoCerrojo::DESBLOQUEADO, Protocolo::EstadoPuerta::ABIERTA);
    indicadores.iniciarAlertaPuertaAbierta();
    indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    Simulacion::ahora = 100; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    Simulacion::ahora = Configuracion::INTERVALO_PITIDO_ALERTA_MS; indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    Simulacion::ahora += 50;
    indicadores.actualizarEstado(EstadoCerrojo::DESBLOQUEADO, Protocolo::EstadoPuerta::CERRADA);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    indicadores.actualizar();
    Simulacion::ahora += Configuracion::INTERVALO_PITIDO_ALERTA_MS;
    indicadores.actualizar();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
  });
  return valorActual.resultado();
}
