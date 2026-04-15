/*
 * ESP3 - MOSFET / Load Monitor Node
 * DC voltage + current sensing for load power calculation
 */

#include <WiFi.h>
#include <WiFiUdp.h>
#include <string.h>
#include <stdlib.h>

/* ==================== NETWORK ==================== */
const char* ssid     = "capstone";
const char* password = "group1234";

#define SERVER_IP      "192.168.4.1"
#define DATA_TX_PORT   5005
#define CMD_PORT       6000
#define STREAM_RX_PORT 6001

#define NODE_ID 3

/* ==================== MODES ==================== */
#define MODE_ADC 0
#define MODE_UDP 1

/* ==================== ADC PINS ==================== */
#define V_ADC_PIN 1
#define I_ADC_PIN 2

/* ==================== MOSFET CONTROL PIN ==================== */
#define SOURCE_SELECT_PIN  3   // LOW = MAIN, HIGH = BATTERY

/* ==================== POWER SOURCE ==================== */
#define SOURCE_MAIN    0
#define SOURCE_BATTERY 1

uint8_t currentSource = SOURCE_MAIN;  // default = main power

/* ==================== ADC SCALING ==================== */
#define ADC_RESOLUTION 4095.0f
#define VREF           3.3f
#define ADC_TO_VOLTS   (VREF / ADC_RESOLUTION)

#define V_SENSOR_GAIN  0.02f
#define I_SENSOR_SENS  0.185f

WiFiUDP udp_tx, udp_cmd, udp_stream;

uint8_t  currentMode = MODE_ADC;   // default = real sensors
uint32_t cycle_id = 0;

/* ==================== PACKET ==================== */
typedef struct {
  uint32_t node_id;
  uint32_t cycle_id;
  float    v_load;
  float    i_load;
} __attribute__((packed)) esp3_load_packet_t;

/* ==================== INPUT ==================== */
bool getNextSample(float *v_adc, float *i_adc)
{
  if (currentMode == MODE_ADC) {
    *v_adc = analogRead(V_ADC_PIN);
    *i_adc = analogRead(I_ADC_PIN);
    return true;
  }

  if (currentMode == MODE_UDP) {
    if (!udp_stream.parsePacket())
      return false;

    char buf[64];
    int r = udp_stream.read(buf, sizeof(buf) - 1);
    buf[r] = '\0';

    return sscanf(buf, "DC|%f|%f", v_adc, i_adc) == 2;
  }

  return false;
}

/* ==================== SOURCE SWITCHING ==================== */
void switchToMain(void)
{
  digitalWrite(SOURCE_SELECT_PIN, LOW);    // LOW = MAIN
  currentSource = SOURCE_MAIN;
  Serial.println("[ESP3] Source -> MAIN");
}

void switchToBattery(void)
{
  digitalWrite(SOURCE_SELECT_PIN, HIGH);   // HIGH = BATTERY
  currentSource = SOURCE_BATTERY;
  Serial.println("[ESP3] Source -> BATTERY");
}

/* ==================== COMMAND ==================== */
void processCommand(char *msg)
{
  char *cmd = strtok(msg, "|");
  char *arg = strtok(NULL, "|");
  char *tgt = strtok(NULL, "|");

  if (!cmd || !arg || !tgt)
    return;

  if (atoi(tgt) != NODE_ID && atoi(tgt) != -1)
    return;

  if (!strcmp(cmd, "MODE")) {
    if (!strcmp(arg, "ADC")) {
      currentMode = MODE_ADC;
      Serial.println("[ESP3] Mode -> ADC");
    }
    else if (!strcmp(arg, "UDP")) {
      currentMode = MODE_UDP;
      Serial.println("[ESP3] Mode -> UDP");
    }
  }
  else if (!strcmp(cmd, "SOURCE")) {
    if (!strcmp(arg, "MAIN")) {
      switchToMain();
    }
    else if (!strcmp(arg, "BATTERY")) {
      switchToBattery();
    }
  }
}

/* ==================== SETUP ==================== */
void setup(void)
{
  Serial.begin(115200);

  // Initialize MOSFET control pin
  pinMode(SOURCE_SELECT_PIN, OUTPUT);

  // Default: main power (LOW)
  digitalWrite(SOURCE_SELECT_PIN, LOW);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
    delay(200);

  udp_tx.begin(DATA_TX_PORT);
  udp_cmd.begin(CMD_PORT);
  udp_stream.begin(STREAM_RX_PORT);

  Serial.println("[ESP3] Load monitor ready (ADC default, MAIN source)");
}

/* ==================== LOOP ==================== */
void loop(void)
{
  /* ---- Handle MODE commands ---- */
  if (udp_cmd.parsePacket()) {
    char msg[64];
    int r = udp_cmd.read(msg, sizeof(msg) - 1);
    msg[r] = '\0';
    processCommand(msg);
  }

  /* ---- Sample input ---- */
  float v_adc, i_adc;
  if (!getNextSample(&v_adc, &i_adc))
    return;

  float v_load = (v_adc * ADC_TO_VOLTS) / V_SENSOR_GAIN;
  float i_load = (i_adc * ADC_TO_VOLTS) / I_SENSOR_SENS;

  esp3_load_packet_t pkt = {
    NODE_ID,
    cycle_id++,
    v_load,
    i_load
  };

  udp_tx.beginPacket(SERVER_IP, DATA_TX_PORT);
  udp_tx.write((uint8_t*)&pkt, sizeof(pkt));
  udp_tx.endPacket();

  delay(100);
}
