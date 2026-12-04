// =====================================================================
// EMISOR (nodo sensor): mide la distancia con el HC-SR04 y la envía
// por ESP-NOW (802.11b = DSSS) a la central.
// Compatible con Arduino-ESP32 core 3.x
//
// Conexiones:
//   HC-SR04 VCC -> VIN (5V), GND -> GND
//   HC-SR04 TRIG -> GPIO 5
//   HC-SR04 ECHO -> GPIO 34 (con divisor 1k/2k si el sensor va a 5V)
// =====================================================================

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#define TRIG_PIN 5
#define ECHO_PIN 34

const float VELOCIDAD_SONIDO_CM_US = 0.0343;

// =====================================================================
// ==== COMUNICACIÓN ===================================================
// =====================================================================

uint8_t direccionReceptor[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  // broadcast

// Formato del mensaje: DEBE ser idéntico en emisor y receptor
typedef struct {
  uint32_t numero;      // contador de paquetes (para detectar pérdidas)
  float distanciaCm;    // -1 = sin lectura / fuera de rango
} Mensaje;

Mensaje msg;
uint32_t contador = 0;

// CORE 2.x: void alEnviar(const uint8_t *mac, esp_now_send_status_t status)
void alEnviar(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  if (status != ESP_NOW_SEND_SUCCESS) Serial.println("  -> fallo el envio");
}

void comunicacionIniciar() {
  WiFi.mode(WIFI_STA);
  // Solo 802.11b: la capa física usa DSSS (1 Mbps, Barker de 11 chips + DBPSK)
  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    return;
  }
  esp_now_register_send_cb(alEnviar);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, direccionReceptor, 6);
  peer.channel = 0;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("Error agregando peer");
}

void comunicacionEnviar(float distanciaCm) {
  msg.numero = contador++;
  msg.distanciaCm = distanciaCm;
  esp_now_send(direccionReceptor, (uint8_t *)&msg, sizeof(msg));
}

// =====================================================================
// ==== SENSOR =========================================================
// =====================================================================

float medirDistanciaCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Timeout de 30 ms para no colgarse si no hay eco
  unsigned long duracionUs = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duracionUs == 0) return -1.0;

  return (duracionUs * VELOCIDAD_SONIDO_CM_US) / 2.0;
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(5);

  comunicacionIniciar();
  Serial.println("Emisor (sensor) listo");
}

void loop() {
  float distancia = medirDistanciaCm();
  comunicacionEnviar(distancia);

  Serial.print("Enviado #");
  Serial.print(msg.numero);
  Serial.print("  distancia: ");
  if (distancia < 0) Serial.println("sin eco");
  else {
    Serial.print(distancia, 1);
    Serial.println(" cm");
  }

  delay(200);  // 5 mediciones por segundo
}
