# Alarma de Proximidad con ESP32 (ESP-NOW + HC-SR04 + OLED)

Sistema embebido distribuido de dos nodos basado en **ESP32 Dev Module (38 pines)** para medición de distancia por ultrasonido, transmisión inalámbrica sin infraestructura de red mediante **ESP-NOW** en la banda de **2,4 GHz (IEEE 802.11)**, visualización en pantalla **OLED 128×64 (SSD1306)** por **I2C** y alerta sonora con **buzzer**.

- **Materia:** Sistemas Digitales — Carrera de Ingeniería Electrónica
- **Autores:** Tomas Pais, Mateo Pose
- **Fecha:** Diciembre de 2026

---

## Arquitectura del Sistema

El proyecto se divide en dos nodos físicamente independientes que intercambian paquetes de medición de forma inalámbrica sin necesidad de un router ni pila TCP/IP:

- **Nodo 1 (Emisor / Adquisición):** Mide la distancia a un obstáculo mediante un sensor ultrasónico **HC-SR04** por tiempo de vuelo (*Time of Flight*) y envía la lectura vía **ESP-NOW**.
- **Nodo 2 (Receptor / Visualización y Alerta):** Recibe los paquetes por **ESP-NOW**, muestra la distancia y el estado en una pantalla **OLED 128×64 (`0x3C`)** y activa un **buzzer** al superar el umbral de proximidad configurado.

---

## Hardware y Asignación de Pines

> **Nota de diseño:** El ESP32 opera con lógica de E/S a **3,3 V** y no es tolerante a **5 V** en sus pines GPIO.

| Nodo | Periférico / Señal | Pin Periférico | Pin ESP32 | Nivel / Observaciones |
| :--- | :--- | :--- | :--- | :--- |
| **Nodo 1** | HC-SR04 Alimentación | `VCC` / `GND` | `VIN` / `GND` | `5 V` CC desde USB; masa común |
| **Nodo 1** | HC-SR04 Disparo | `TRIG` | `GPIO5` | Salida `3,3 V`; pulso $\ge 10\ \mu\text{s}$ (pin de *strapping*) |
| **Nodo 1** | HC-SR04 Eco | `ECHO` | `GPIO34` | `5 V` $\to$ `3,3 V` con divisor resistivo (`1 kΩ / 2 kΩ` o `10 kΩ / 20 kΩ`); pin *input-only* sin *pull-up/down* interno |
| **Nodo 2** | OLED 128×64 (SSD1306) | `VCC` / `GND` | `3V3` / `GND` | `3,3 V` CC |
| **Nodo 2** | OLED Datos I2C | `SDA` | `GPIO21` | `3,3 V`; bus I2C |
| **Nodo 2** | OLED Reloj I2C | `SCK` (`SCL`) | `GPIO22` | `3,3 V`; dirección I2C `0x3C` (`SA0` a masa) |
| **Nodo 2** | Buzzer de alerta | `+` / `-` | `[GPIO_BUZZER]` / `GND` | Salida `3,3 V` (usar etapa con transistor NPN si supera corriente segura del pin) |

---

## Protocolo ESP-NOW y Capa Física (2,4 GHz)

- **Enlace sin conexión:** ESP-NOW encapsula tramas *vendor-specific action frames* sobre la capa MAC/PHY de **IEEE 802.11** en **2,4 GHz**, con baja latencia y sin dependencia de un punto de acceso Wi-Fi.
- **Tasa física base (1 Mbps):** Por defecto opera a **1 Mbps** (modo básico heredado IEEE 802.11 / 802.11b) con ensanchamiento **DSSS** y modulación diferencial **DBPSK** ($0$ o $\pi\text{ rad}$ entre intervalos).
- **DSSS y código de Barker:** Cada bit ($1\ \mu\text{s}$ a $1\text{ Mbps}$) se multiplica por la secuencia fija de Barker de **11 chips** ($11\text{ Mcps}$, duración de chip $T_c \approx 90{,}9\text{ ns}$). El receptor correlaciona y des-ensancha de forma transparente en su capa física, aportando robustez frente a interferencias de banda angosta y multitrayecto.
- **Ancho de banda:** El lóbulo principal de la señal DSSS a $11\text{ Mcps}$ se extiende $\pm 11\text{ MHz}$ alrededor de la portadora ($\approx 22\text{ MHz}$ entre ceros), dentro de la grilla de canales de **2,4 GHz** (referidos habitualmente como canales de **20 MHz** nominales). Ambos nodos deben coincidir en el mismo canal.

---

## Lineamientos de Firmware

- **Adquisición ultrasónica (Nodo 1):** Disparo en `GPIO5` (`LOW` $2\ \mu\text{s}$ $\to$ `HIGH` $10\ \mu\text{s}$ $\to$ `LOW`), lectura de `ECHO` en `GPIO34` con `pulseIn(..., HIGH, 30000)` (`30 ms` de *timeout*, $\sim 5{,}15\text{ m}$ de ida y vuelta) y cálculo de distancia ($d\,[\text{cm}] \approx 0{,}01715 \cdot \Delta t$ a $\sim 20\ ^\circ\text{C}$). Estructura de datos empaquetada con `__attribute__((packed))`.
- **Separación de contexto (Nodo 2):** El *callback* de recepción ESP-NOW se mantiene liviano (valida tamaño, copia el paquete y activa una bandera o cola), dejando las transacciones I2C de la OLED (`Wire.begin(21, 22)`, `0x3C`) y la lógica del buzzer/umbral para `loop()`.

---

## Entorno y Librerías

- **IDE:** Arduino IDE (`ESP32 Dev Module`)
- **Driver serie:** `CP2102` a `115200` baudios
- **Librerías:** `Adafruit_GFX`, `Adafruit_SSD1306`,
