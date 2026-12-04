// =====================================================================
// RECEPTOR (central): recibe la distancia por ESP-NOW (802.11b = DSSS),
// la muestra en la pantalla OLED y activa el buzzer si hay un objeto cerca.
// Compatible con Arduino-ESP32 core 3.x
//
// Conexiones:
//   OLED SSD1306: VCC -> 3V3, GND -> GND, SDA -> GPIO 21, SCL -> GPIO 22
//   Buzzer activo: (+) -> GPIO 4, el otro pin -> GND
//   LED de la placa: GPIO 2 (opcional, acompaña al buzzer)
// =====================================================================

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#define BUZZER_PIN 4
#define LED_PIN 2

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
bool pantallaOk = false;

// ---- Parámetros de la alarma (ajustables) ----
const float DISTANCIA_ALARMA_CM = 50.0;  // por debajo de esto suena la alarma
const unsigned long TIMEOUT_MS = 1000;   // sin datos por 1 s = sin señal

// =====================================================================
// ==== COMUNICACIÓN ===================================================
// =====================================================================

// Formato del mensaje: DEBE ser idéntico en emisor y receptor
typedef struct {
  uint32_t numero;
  float distanciaCm;
} Mensaje;

volatile float distanciaActual = -1;       // última distancia recibida
volatile unsigned long ultimoMensaje = 0;  // millis() del último paquete
volatile uint32_t recibidos = 0;
volatile uint32_t perdidos = 0;
volatile int32_t ultimoNumero = -1;

// CORE 2.x: void alRecibir(const uint8_t *mac, const uint8_t *datos, int len)
void alRecibir(const esp_now_recv_info_t *info, const uint8_t *datos, int len) {
  if (len != sizeof(Mensaje)) return;
  Mensaje m;
  memcpy(&m, datos, sizeof(m));

  if (ultimoNumero >= 0 && (int32_t)m.numero > ultimoNumero + 1) {
    perdidos = perdidos + (m.numero - ultimoNumero - 1);
  }
  ultimoNumero = m.numero;
  recibidos = recibidos + 1;

  distanciaActual = m.distanciaCm;
  ultimoMensaje = millis();
}

void comunicacionIniciar() {
  WiFi.mode(WIFI_STA);
  // Solo 802.11b: la capa física usa DSSS (1 Mbps, Barker de 11 chips + DBPSK)
  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B);

  Serial.print("MAC de esta placa: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    return;
  }
  esp_now_register_recv_cb(alRecibir);
}

bool hayComunicacion() {
  return (millis() - ultimoMensaje) <= TIMEOUT_MS && recibidos > 0;
}

// =====================================================================
// ==== PANTALLA Y ALARMA ==============================================
// =====================================================================

void mostrarPantalla(float d, bool senal, bool alarma) {
  if (!pantallaOk) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Distancia medida:");

  display.setCursor(0, 18);
  display.setTextSize(2);
  if (!senal) {
    display.println("Sin senal");
  } else if (d < 0) {
    display.println("Sin eco");
  } else {
    display.print(d, 1);
    display.println(" cm");
  }

  display.setTextSize(1);
  display.setCursor(0, 44);
  if (!senal) display.println("Estado: SIN COMUNIC.");
  else if (alarma) display.println("Estado: ALARMA!");
  else display.println("Estado: OK");

  display.setCursor(0, 56);
  display.printf("Rx:%u Perd:%u", (unsigned)recibidos, (unsigned)perdidos);

  display.display();
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  comunicacionIniciar();

  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("Aviso: no se pudo iniciar la OLED. Sigo sin pantalla.");
    pantallaOk = false;
  } else {
    pantallaOk = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 10);
    display.println("Esperando datos...");
    display.display();
  }
  Serial.println("Receptor (central) listo");
}

void loop() {
  static unsigned long tPantalla = 0;
  static unsigned long tSerie = 0;
  static unsigned long tBuzzer = 0;
  static bool estadoBuzzer = false;

  unsigned long ahora = millis();

  // Copia local de los datos (los actualiza el callback)
  float d = distanciaActual;
  bool senal = hayComunicacion();
  bool alarma = senal && d > 0 && d < DISTANCIA_ALARMA_CM;

  // ---- Alarma: más cerca = pitidos más rápidos (de 500 ms a 50 ms) ----
  if (alarma) {
    long intervalo = constrain((long)map((long)d, 0, (long)DISTANCIA_ALARMA_CM, 50, 500), 50, 500);
    if (ahora - tBuzzer >= (unsigned long)intervalo) {
      tBuzzer = ahora;
      estadoBuzzer = !estadoBuzzer;
      digitalWrite(BUZZER_PIN, estadoBuzzer);
      digitalWrite(LED_PIN, estadoBuzzer);
    }
  } else {
    estadoBuzzer = false;
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_PIN, LOW);
  }

  // ---- Pantalla (cada 200 ms) ----
  if (ahora - tPantalla >= 200) {
    tPantalla = ahora;
    mostrarPantalla(d, senal, alarma);
  }

  // ---- Monitor Serie (cada 500 ms) ----
  if (ahora - tSerie >= 500) {
    tSerie = ahora;
    if (senal) {
      Serial.printf("Distancia: %.1f cm | recibidos: %u | perdidos: %u | %s\n",
                    d, (unsigned)recibidos, (unsigned)perdidos, alarma ? "ALARMA" : "ok");
    } else {
      Serial.println("SIN SENAL del emisor");
    }
  }

  // No usar delay() acá: bloquearía el buzzer y la pantalla.
}
