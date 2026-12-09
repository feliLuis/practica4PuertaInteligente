#pragma once

#include <ctype.h>
#include <stdint.h>
#include <string.h>

// El analizador evita String, esperas bloqueantes y asignación dinámica.
class MonitorSerie {
public:
  enum class Resultado { INCOMPLETO, LISTO, INVALIDO };

  Resultado recibir(char caracter) {
    if (caracter == '\r' || caracter == '\n') {
      if (descartando_) {
        longitud_ = 0;
        descartando_ = false;
        return Resultado::INVALIDO;
      }
      while (longitud_ > 0 && bufer_[longitud_ - 1] == ' ') --longitud_;
      bufer_[longitud_] = '\0';
      longitud_ = 0;
      return bufer_[0] == '\0' ? Resultado::INCOMPLETO : Resultado::LISTO;
    }
    const auto caracterSinSigno = static_cast<unsigned char>(caracter);
    if (descartando_) return Resultado::INCOMPLETO;
    if (caracterSinSigno < 32 || caracterSinSigno > 126 || longitud_ >= sizeof(bufer_) - 1) {
      descartando_ = true; // Nunca ejecutes el sufijo de una linea truncada.
      return Resultado::INCOMPLETO;
    }
    if (longitud_ == 0 && caracter == ' ') return Resultado::INCOMPLETO;
    bufer_[longitud_++] = static_cast<char>(tolower(caracterSinSigno));
    return Resultado::INCOMPLETO;
  }

  const char* linea() const { return bufer_; }

  static bool interpretarSinSigno(const char* texto, uint32_t& valor) {
    if (texto == nullptr || *texto == '\0') return false;
    uint32_t interpretado = 0;
    for (const char* elementoActual = texto; *elementoActual != '\0'; ++elementoActual) {
      if (*elementoActual < '0' || *elementoActual > '9') return false;
      const uint32_t digito = static_cast<uint32_t>(*elementoActual - '0');
      if (interpretado > (UINT32_MAX - digito) / 10) return false;
      interpretado = interpretado * 10 + digito;
    }
    valor = interpretado;
    return true;
  }

private:
  char bufer_[80]{};
  uint8_t longitud_ = 0;
  bool descartando_ = false;
};
