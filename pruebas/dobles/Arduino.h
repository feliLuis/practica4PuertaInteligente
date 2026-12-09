#pragma once
// Los dobles de pruebas evitan acceder a GPIO, puertos USB y dispositivos físicos.
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string>
#include <deque>

using byte = uint8_t;
constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int OUTPUT = 1;
constexpr int INPUT_PULLUP = 2;
namespace Simulacion {
extern uint32_t ahora;
extern int nivel[40];
extern int modoOperacion[40];
extern bool falloConexion;
extern int escrituras;
extern int ultimoAngulo;
extern byte versionRFID;
extern bool tarjetaPresente;
extern bool lecturaRFIDCorrecta;
extern bool limpiarUIDAlDetener;
extern byte uid[10];
extern byte longitudUID;
extern int inicializacionesRFID;
extern int spi[4];
void reiniciar();
}
inline uint32_t millis() { return Simulacion::ahora; }
inline int digitalRead(uint8_t pin) { return Simulacion::nivel[pin]; }
inline void pinMode(uint8_t pin, int modoOperacion) { Simulacion::modoOperacion[pin] = modoOperacion; }
inline void digitalWrite(uint8_t pin, int nivel) { Simulacion::nivel[pin] = nivel; }

struct SerieSimulada {
  std::string salida;
  std::deque<char> entrada;
  void begin(uint32_t) {}
  int available() const { return static_cast<int>(entrada.size()); }
  int read() { const char componente = entrada.front(); entrada.pop_front(); return componente; }
  void println(const char* texto) { salida += texto; salida += '\n'; }
  void printf(const char* formato, ...) {
    char bufer[1024];
    va_list argumentos;
    va_start(argumentos, formato);
    vsnprintf(bufer, sizeof(bufer), formato, argumentos);
    va_end(argumentos);
    salida += bufer;
  }
};
extern SerieSimulada Serial;
