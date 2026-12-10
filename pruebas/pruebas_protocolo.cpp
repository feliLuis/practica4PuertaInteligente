#include "SoportePruebas.h"
#include "Protocolo.h"

#include <cstring>

int main() {
  ConjuntoPruebas conjuntoPruebas;
  conjuntoPruebas.casoPrueba("los nombres de estado de puerta utilizan valores en español y minúsculas", [] {
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::EstadoPuerta::ABIERTA), "abierta") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::EstadoPuerta::CERRADA), "cerrada") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::EstadoPuerta::DESCONOCIDO), "desconocido") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(static_cast<Protocolo::EstadoPuerta>(255)), "desconocido") == 0);
  });
  conjuntoPruebas.casoPrueba("los nombres de tipo de mensaje utilizan valores en español y minúsculas", [] {
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::ESTADO_REED), "estado_reed") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::RFID_PRESENTADO), "rfid_presentado") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::LATIDO), "latido") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::ACK), "ack") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::SOLICITUD_ESTADO), "solicitud_estado") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::RESPUESTA_ESTADO), "respuesta_estado") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(Protocolo::Tipo::SOLICITUD_SALIDA), "solicitud_salida") == 0);
    COMPROBAR(std::strcmp(Protocolo::nombre(static_cast<Protocolo::Tipo>(255)), "desconocido") == 0);
  });
  conjuntoPruebas.casoPrueba("el formato UID produce texto hexadecimal en mayúsculas", [] {
    const uint8_t uid[] = {0x00, 0x39, 0xA5, 0xFF};
    char salida[9];
    COMPROBAR(Protocolo::uidAHexadecimal(uid, sizeof(uid), salida, sizeof(salida)));
    COMPROBAR(std::strcmp(salida, "0039A5FF") == 0);
  });
  conjuntoPruebas.casoPrueba("el formato UID rechaza punteros, longitudes y capacidades inválidos", [] {
    const uint8_t uid[11]{};
    char salida[23];
    COMPROBAR(!Protocolo::uidAHexadecimal(nullptr, 4, salida, sizeof(salida)));
    COMPROBAR(!Protocolo::uidAHexadecimal(uid, 4, nullptr, sizeof(salida)));
    COMPROBAR(!Protocolo::uidAHexadecimal(uid, 11, salida, sizeof(salida)));
    COMPROBAR(!Protocolo::uidAHexadecimal(uid, 4, salida, 8));
  });
  conjuntoPruebas.casoPrueba("el análisis UID admite mayúsculas, minúsculas y espacios", [] {
    uint8_t uid[10]{};
    uint8_t longitud = 0;
    COMPROBAR(Protocolo::hexadecimalAUID(" 39 61 d7 06 ", uid, sizeof(uid), longitud));
    COMPROBAR(longitud == 4);
    COMPROBAR(uid[0] == 0x39 && uid[1] == 0x61 && uid[2] == 0xD7 && uid[3] == 0x06);
  });
  conjuntoPruebas.casoPrueba("el análisis UID rechaza texto mal formado o excesivo", [] {
    uint8_t uid[10]{};
    uint8_t longitud = 99;
    COMPROBAR(!Protocolo::hexadecimalAUID(nullptr, uid, sizeof(uid), longitud) && longitud == 0);
    COMPROBAR(!Protocolo::hexadecimalAUID("00", nullptr, sizeof(uid), longitud) && longitud == 0);
    COMPROBAR(!Protocolo::hexadecimalAUID("", uid, sizeof(uid), longitud) && longitud == 0);
    COMPROBAR(!Protocolo::hexadecimalAUID("123", uid, sizeof(uid), longitud) && longitud == 0);
    COMPROBAR(!Protocolo::hexadecimalAUID("GG", uid, sizeof(uid), longitud) && longitud == 0);
    COMPROBAR(!Protocolo::hexadecimalAUID("0011", uid, 1, longitud) && longitud == 0);
    COMPROBAR(!Protocolo::hexadecimalAUID("00112233445566778899AA", uid, sizeof(uid), longitud) && longitud == 0);
  });
  conjuntoPruebas.casoPrueba("el protocolo v2 tiene una trama fija de 34 bytes independiente del orden de bytes del procesador", [] {
    Protocolo::Mensaje mensaje{};
    mensaje.version = Protocolo::VERSION;
    mensaje.tipo = Protocolo::Tipo::LATIDO;
    mensaje.idSesion = 0x11223344;
    mensaje.secuencia = 42;
    mensaje.estadoPuerta = Protocolo::EstadoPuerta::CERRADA;
    mensaje.tiempoActivoMs = 1234;
    uint8_t trama[Protocolo::TAMANO_TRAMA]{};
    COMPROBAR(Protocolo::VERSION == 2 && Protocolo::TAMANO_TRAMA == 34);
    COMPROBAR(Protocolo::codificar(mensaje, trama, sizeof(trama)));
    COMPROBAR(trama[2] == 0x44 && trama[3] == 0x33 && trama[4] == 0x22 && trama[5] == 0x11);
    Protocolo::Mensaje decodificado{};
    COMPROBAR(Protocolo::decodificar(trama, sizeof(trama), decodificado) == Protocolo::ErrorValidacion::NINGUNO);
    COMPROBAR(decodificado.secuencia == 42 && decodificado.estadoPuerta == Protocolo::EstadoPuerta::CERRADA);
  });
  conjuntoPruebas.casoPrueba("la solicitud de salida usa el tipo nuevo en la trama v2 de 34 bytes", [] {
    Protocolo::Mensaje mensaje{};
    mensaje.version = Protocolo::VERSION;
    mensaje.tipo = Protocolo::Tipo::SOLICITUD_SALIDA;
    mensaje.idSesion = 17;
    mensaje.secuencia = 23;
    mensaje.estadoPuerta = Protocolo::EstadoPuerta::DESCONOCIDO;
    mensaje.tiempoActivoMs = 456;
    uint8_t trama[Protocolo::TAMANO_TRAMA]{};
    COMPROBAR(Protocolo::TAMANO_TRAMA == 34 && Protocolo::codificar(mensaje, trama, sizeof(trama)));
    COMPROBAR(trama[0] == Protocolo::VERSION && trama[1] == 7);
    Protocolo::Mensaje decodificado{};
    COMPROBAR(Protocolo::decodificar(trama, sizeof(trama), decodificado) ==
              Protocolo::ErrorValidacion::NINGUNO);
    COMPROBAR(decodificado.tipo == Protocolo::Tipo::SOLICITUD_SALIDA &&
              decodificado.idSesion == 17 && decodificado.secuencia == 23 &&
              decodificado.longitudUID == 0 &&
              decodificado.estadoPuerta == Protocolo::EstadoPuerta::DESCONOCIDO);
  });
  conjuntoPruebas.casoPrueba("el decodificador rechaza tamaños, versiones, tipos, sesiones y secuencias incorrectos", [] {
    Protocolo::Mensaje mensajeActual{}; uint8_t trama[Protocolo::TAMANO_TRAMA]{};
    COMPROBAR(Protocolo::decodificar(trama, sizeof(trama)-1, mensajeActual) == Protocolo::ErrorValidacion::TAMANO);
    mensajeActual.version=Protocolo::VERSION;mensajeActual.tipo=Protocolo::Tipo::LATIDO;mensajeActual.idSesion=1;mensajeActual.secuencia=1;
    COMPROBAR(Protocolo::codificar(mensajeActual,trama,sizeof(trama)));trama[0]=99;
    COMPROBAR(Protocolo::decodificar(trama,sizeof(trama),mensajeActual)==Protocolo::ErrorValidacion::VERSION);
    trama[0]=Protocolo::VERSION;trama[1]=99;
    COMPROBAR(Protocolo::decodificar(trama,sizeof(trama),mensajeActual)==Protocolo::ErrorValidacion::TIPO);
    trama[1]=uint8_t(Protocolo::Tipo::LATIDO);memset(trama+2,0,4);
    COMPROBAR(Protocolo::decodificar(trama,sizeof(trama),mensajeActual)==Protocolo::ErrorValidacion::SESION);
    trama[2]=1;memset(trama+6,0,4);
    COMPROBAR(Protocolo::decodificar(trama,sizeof(trama),mensajeActual)==Protocolo::ErrorValidacion::SECUENCIA);
  });
  conjuntoPruebas.casoPrueba("el validador rechaza estado UID inválido y contenido incoherente", [] {
    Protocolo::Mensaje mensajeActual{};mensajeActual.version=Protocolo::VERSION;mensajeActual.idSesion=1;mensajeActual.secuencia=1;
    mensajeActual.tipo=Protocolo::Tipo::RFID_PRESENTADO;mensajeActual.longitudUID=3;
    COMPROBAR(Protocolo::validar(mensajeActual)==Protocolo::ErrorValidacion::CONTENIDO);
    mensajeActual.longitudUID=4;mensajeActual.estadoPuerta=static_cast<Protocolo::EstadoPuerta>(9);
    COMPROBAR(Protocolo::validar(mensajeActual)==Protocolo::ErrorValidacion::ESTADO_PUERTA);
    mensajeActual.estadoPuerta=Protocolo::EstadoPuerta::DESCONOCIDO;mensajeActual.tipo=Protocolo::Tipo::ESTADO_REED;mensajeActual.longitudUID=0;
    COMPROBAR(Protocolo::validar(mensajeActual)==Protocolo::ErrorValidacion::CONTENIDO);
    mensajeActual.tipo=Protocolo::Tipo::ACK;mensajeActual.sesionCorrelacionada=0;mensajeActual.secuenciaCorrelacionada=0;
    COMPROBAR(Protocolo::validar(mensajeActual)==Protocolo::ErrorValidacion::CONTENIDO);
  });
  return conjuntoPruebas.resultado();
}
