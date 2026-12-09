#include "SoportePruebas.h"
// Compila el punto de entrada de producción con dobles una vez por configuración.
#include "../programas_embebidos/esp32_control/src/main.cpp"

void entrada(const std::string& texto) {
  for (char componente : texto) Serial.entrada.push_back(componente);
  while (Serial.available()) loop();
}
int main() {
  ConjuntoPruebas valorActual;
  valorActual.casoPrueba("la consola aisla los modos normal, simulación y calibración", [] {
    setup();
    COMPROBAR(Simulacion::escrituras == 0);
    entrada("puerta cerrada\nuid 3961D706\n");
#if MODO_SIMULACION
    COMPROBAR(controlador.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    COMPROBAR(Serial.salida.find("simulado=si") != std::string::npos);
    entrada("uid 9C318B06\nuid 3961D706\n");
    COMPROBAR(controlador.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    COMPROBAR(Serial.salida.find("idCredencial=llavero-1") != std::string::npos);
    entrada("bloquear\nuid 9C318B06\n");
    COMPROBAR(controlador.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    entrada("modo bloqueado\nuid 3961D706\nuid 9C318B06\n");
    COMPROBAR(controlador.estadoCerrojo() == EstadoCerrojo::DESBLOQUEADO);
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
    COMPROBAR(Serial.salida.find("resultado=rechazado motivo=modo_bloqueado") != std::string::npos);
#else
    COMPROBAR(controlador.estadoCerrojo() == EstadoCerrojo::DESCONOCIDO);
    COMPROBAR(!controlador.sensorVigente());
#endif
    COMPROBAR(Simulacion::escrituras == 0);
    entrada("calibrar 0\ncalibrar 90\n");
#if MODO_CALIBRACION
    COMPROBAR(Simulacion::escrituras == 2 && Simulacion::ultimoAngulo == 90);
#else
    COMPROBAR(Simulacion::escrituras == 0);
#endif
    const int escriturasAnteriores = Simulacion::escrituras;
    entrada("servo 0\ncalibrate 45\ncalibrate abc\ncalibrate 0x\n");
    COMPROBAR(Simulacion::escrituras == escriturasAnteriores);
#if MODO_SIMULACION
    entrada("autocierre 10x\n"); COMPROBAR(controlador.segundosAutocierre() == 10);
    entrada("autocierre 5\n"); COMPROBAR(controlador.segundosAutocierre() == 5);
    entrada("autocierre 4294967296\n"); COMPROBAR(controlador.segundosAutocierre() == 5);
#endif
    entrada(std::string(100, 'x') + "calibrar 0\n");
    COMPROBAR(Simulacion::escrituras == escriturasAnteriores);
    entrada("ESTADO\r\n");
    COMPROBAR(Serial.salida.find("ultimaOrdenCerrojo=") != std::string::npos);
#if MODO_SIMULACION
    for (uint32_t ahora = 100; ahora <= 500; ahora += 100) {
      Simulacion::ahora = ahora;
      loop();
    }
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    entrada("puerta abierta\n");
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    for (uint32_t segundo = 1; segundo < 30; ++segundo) {
      Simulacion::ahora = 500 + segundo * 1000;
      controlador.recibirLatido(Protocolo::EstadoPuerta::ABIERTA);
      loop();
    }
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == LOW);
    Simulacion::ahora = 30500;
    controlador.recibirLatido(Protocolo::EstadoPuerta::ABIERTA);
    loop();
    COMPROBAR(Simulacion::nivel[Configuracion::PIN_BUZZER] == HIGH);
#endif
  });
  return valorActual.resultado();
}
