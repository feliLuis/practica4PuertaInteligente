# Esquemas de conexión de la maqueta

Cableado físico declarado por el equipo. Los dos ESP32 intercambian datos por ESP-NOW. Los diagramas muestran los puentes de tierra de cada placa y los pines de los módulos de la maqueta.

## ESP32 de control

```mermaid
flowchart LR
    V["ESP32 · 5V"] --- SR["SG90 · rojo / alimentación"]
    P13["ESP32 · GPIO13"] --- SY["SG90 · amarillo / señal"]
    G["ESP32 · GND"] --- GB(("Puente GND"))
    GB --- SG["SG90 · retorno"]
    GB --- BZ0["Buzzer · negativo"]
    GB --- LG0["LED verde · retorno"]
    GB --- LY0["LED amarillo · retorno"]
    P26["ESP32 · GPIO26"] --- RG["R verde · marca 222"]
    RG --- LG["LED verde · terminal hacia resistencia"]
    LG --- LG0
    P25["ESP32 · GPIO25"] --- RY["R amarillo · marca 222"]
    RY --- LY["LED amarillo · terminal hacia resistencia"]
    LY --- LY0
    P33["ESP32 · GPIO33"] --- BZ["Buzzer · positivo"]
    BZ --- BZ0
```

| Circuito | Significado y comprobación |
| --- | --- |
| SG90 | Rojo al pin 5V de la placa, retorno al puente GND y señal amarilla a **GPIO13**, confirmado por el equipo y coincidente con el firmware. |
| LED verde | GPIO26 a resistencia marcada `222` y LED a GND. GPIO26 representa **puerta abierta** en el firmware. |
| LED amarillo | GPIO25 a resistencia marcada `222` y LED a GND. GPIO25 representa **cerrojo desbloqueado**. |
| Buzzer | Positivo a GPIO33 y negativo a GND, según la conexión declarada. El tipo y la corriente del componente aún requieren identificación. |

Si `222` es el código de tres dígitos impreso en una resistencia, corresponde a **2,2 kΩ**. Confirma el valor con la pieza o un multímetro. Registra además qué alimenta el pin 5V y si cae la tensión o se reinicia la placa cuando el servo actúa. [GPIO del firmware](../programas_embebidos/esp32_control/include/configuracion.h#L13)

## ESP32 de sensores

```mermaid
flowchart LR
    V3["ESP32 · 3V3"] --- R1["RC522 · 3.3V"]
    V5["ESP32 · 5V"] --- H1["HC-SR04 · VCC"]
    G["ESP32 · GND"] --- GB(("Puente GND"))
    GB --- H0["HC-SR04 · GND"]
    GB --- R0["RC522 · GND"]
    G2["ESP32 · otro GND"] --- RD0["Reed · terminal 2"]
    P27["ESP32 · GPIO27"] --- RD1["Reed · terminal 1"]
    RD1 --- RD0
    P25["ESP32 · GPIO25"] --- TR["HC-SR04 · TRIG"]
    P32["ESP32 · GPIO32"] --- EC["HC-SR04 · ECHO"]
    P23["ESP32 · GPIO23"] --- MO["RC522 · MOSI"]
    P22["ESP32 · GPIO22"] --- RS["RC522 · RST"]
    P21["ESP32 · GPIO21"] --- SS["RC522 · SDA / SS"]
    P19["ESP32 · GPIO19"] --- MI["RC522 · MISO"]
    P18["ESP32 · GPIO18"] --- CK["RC522 · SCK"]
    classDef revisar fill:#fff1de,stroke:#ab4b0e,color:#322015
    class P32,EC revisar
```

El lector está en SPI: `SDA` en el RC522 cumple la función **SS/CS** en este montaje. El Reed cierra hacia tierra y el firmware usa lectura con pull-up y cerrado en bajo. [Configuración de sensores](../programas_embebidos/esp32_sensores/include/configuracion.h#L10) · [Lectura Reed](../programas_embebidos/esp32_sensores/src/SensorPuerta.cpp)

**ECHO.** El equipo confirmó la conexión directa de ECHO a GPIO32, sin adaptación de nivel. Con la placa apagada, verifica el módulo antes de volver a conectar ECHO al ESP32. Si ECHO entrega 5 V, intercala un divisor, por ejemplo **2,2 kΩ entre ECHO y el nodo GPIO32** y **3,3 kΩ entre ese nodo y GND**, que deja unos 3,0 V para una salida de 5 V. El divisor es una corrección propuesta; el esquema de arriba refleja la conexión declarada. [Características eléctricas del ESP32](https://documentation.espressif.com/esp32_datasheet_en.pdf#page=52)

## Comprobaciones antes del ensayo

1. Verificar la tensión de ECHO y proteger GPIO32 si la salida es de 5 V.
2. Registrar la adaptación instalada en ECHO y los valores de resistencias.
3. Tomar las fotos de detalle y comprobar arranque, servo e indicadores simultáneos. [Guía de evidencias](../GUIA_PRUEBAS_MAQUETA.md)
