#pragma once
#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#endif

// Una linea por escritura; evita mezclar las tareas local, WiFi y MQTT.
// Memoria acotada: no utiliza String ni el bufer dinamico de Print::printf.
inline void registrarSerieV(bool salto, const char* formato, va_list argumentos) {
  char linea[512];
  int longitud = vsnprintf(linea, sizeof(linea) - 1, formato, argumentos);
  if (longitud < 0) return;
  size_t cantidad = static_cast<size_t>(longitud);
  if (cantidad > sizeof(linea) - 2) cantidad = sizeof(linea) - 2;
  if (salto || (cantidad && linea[cantidad - 1] != '\n')) linea[cantidad++] = '\n';
  linea[cantidad] = '\0';
#if defined(ARDUINO_ARCH_ESP32)
  static SemaphoreHandle_t exclusion = xSemaphoreCreateMutex();
  // No retrasa la operacion local si otra tarea ocupa el monitor.
  if (!exclusion || xSemaphoreTake(exclusion, pdMS_TO_TICKS(20)) != pdTRUE) return;
  Serial.write(reinterpret_cast<const uint8_t*>(linea), cantidad);
  xSemaphoreGive(exclusion);
#else
  Serial.printf("%s", linea);
#endif
}
inline void registrarSerie(const char* formato, ...) {
  va_list argumentos;
  va_start(argumentos, formato);
  registrarSerieV(false, formato, argumentos);
  va_end(argumentos);
}
inline void registrarMemoriaSerie() {
#if defined(ARDUINO_ARCH_ESP32)
  registrarSerie("[EVENTO] memoriaHeapLibreBytes=%lu memoriaHeapMinimaBytes=%lu.",
    static_cast<unsigned long>(ESP.getFreeHeap()), static_cast<unsigned long>(ESP.getMinFreeHeap()));
#endif
}
inline void registrarLinea(const char* texto) {
  registrarSerie("%s", texto);
}
