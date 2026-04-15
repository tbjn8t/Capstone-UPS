/*
 * ESP1 - Regulator Node
 * DC Voltage + DC Current sensing
 * Regulator health monitoring only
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

#define NODE_ID 1

/* ==================== MODES ==================== */
#define MODE_ADC 0
#define MODE_UDP 1

/* ==================== ADC PINS ==================== */
#define V_ADC_PIN 1
#define I_ADC_PIN 2

/* ==================== ADC SCALING ==================== */
#define ADC_RESOLUTION 4095.0f
#define VREF           3.3f
#define ADC_TO_VOLTS   (VREF / ADC_RESOLUTION)

#define V_SENSOR_GAIN  0.02f
#define I_SENSOR_SENS  0.185f

/* ==================== REGULATOR LIMITS ==================== */
#define REG_V_NOMINAL  14.4f
#define REG_UV_LIMIT  13.5f   // Regulator sag / dropout
#define REG_OV_LIMIT  15.0f   // Overshoot / fault
#define REG_OC_LIMIT  7.5f    // Slight margin over 7A rating

/* ==================== FAULT CODES ==================== */
#define REG_FAULT_NONE 0
#define REG_FAULT_OV   1
#define REG_FAULT_UV   2
#define REG_FAULT_OC   3

WiFiUDP udp_tx;
WiFiUDP udp_stream;
WiFiUDP udp_cmd;

uint32_t cycle_id = 0;

/* Default mode = ADC (real sensors) */
uint8_t  currentMode = MODE_ADC;

/* ==================== PACKET ==================== */
typedef struct {
  uint32_t node_id;
  uint32_t cycle_id;
  float    vreg;
  float    ireg;
  uint8_t  reg_fault;
} __attribute__((packed)) esp1_reg_packet_t;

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
      Serial.println("[ESP1] Mode -> ADC");
    }
    else if (!strcmp(arg, "UDP")) {
      currentMode = MODE_UDP;
      Serial.println("[ESP1] Mode -> UDP");
    }
  }
}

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

/* ==================== SETUP ==================== */
void setup()
{
  Serial.begin(115200);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
    delay(200);

  udp_tx.begin(DATA_TX_PORT);
  udp_cmd.begin(CMD_PORT);
  udp_stream.begin(STREAM_RX_PORT);

  Serial.println("[ESP1] Regulator node ready (ADC default)");
}

/* ==================== LOOP ==================== */
void loop()
{
  /* ---- Handle mode commands ---- */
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

  float vreg = (v_adc * ADC_TO_VOLTS) / V_SENSOR_GAIN;
  float ireg = (i_adc * ADC_TO_VOLTS) / I_SENSOR_SENS;

  uint8_t fault = REG_FAULT_NONE;
  if (vreg > REG_OV_LIMIT)      fault = REG_FAULT_OV;
  else if (vreg < REG_UV_LIMIT) fault = REG_FAULT_UV;
  else if (ireg > REG_OC_LIMIT) fault = REG_FAULT_OC;

  esp1_reg_packet_t pkt = {
    NODE_ID,
    cycle_id++,
    vreg,
    ireg,
    fault
  };

  udp_tx.beginPacket(SERVER_IP, DATA_TX_PORT);
  udp_tx.write((uint8_t*)&pkt, sizeof(pkt));
  udp_tx.endPacket();

  delay(100);
}
