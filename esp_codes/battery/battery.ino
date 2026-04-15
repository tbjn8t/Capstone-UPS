/*
 * ESP2 - Battery / Charger Node
 * DC battery sensing with local safety enforcement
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

#define NODE_ID 2

/* ==================== MODES ==================== */
#define MODE_ADC 0
#define MODE_UDP 1

/* ==================== ADC PINS ==================== */
#define VBAT_ADC_PIN 1
#define IBAT_ADC_PIN 2
#define TEMP_ADC_PIN 3

/* ==================== CHARGER OUTPUT PINS ==================== */
// One-hot encoding: only ONE pin HIGH at a time
#define PIN_CHARGE_DISABLE  9   // HIGH = charging disabled
#define PIN_CHARGE_FULL    10   // HIGH = full current charging
#define PIN_CHARGE_LIMITED 11   // HIGH = taper/limited charging

/* ==================== ADC SCALING ==================== */
#define ADC_RESOLUTION 4095.0f
#define VREF           3.3f
#define ADC_TO_VOLTS   (VREF / ADC_RESOLUTION)

#define VBAT_GAIN 0.02f
#define IBAT_SENS 0.185f
#define TEMP_GAIN 100.0f

/* ==================== BATTERY LIMITS ==================== */
#define VBAT_TAPER_START  14.0f
#define VBAT_FULL         14.4f
#define VBAT_MAX          15.0f
#define VBAT_MIN          10.5f

#define IBAT_MAX          5.0f
#define TEMP_MAX          50.0f

/* ==================== FAULTS ==================== */
#define BAT_FAULT_NONE  0
#define BAT_FAULT_OV    1
#define BAT_FAULT_UV    2
#define BAT_FAULT_OC    3
#define BAT_FAULT_OT    4
#define BAT_FAULT_FULL  5

WiFiUDP udp_tx, udp_cmd, udp_stream;

uint8_t  currentMode = MODE_ADC;   // default = ADC
uint32_t cycle_id = 0;

bool  charge_enable  = false;
bool  charge_limited = false;
float charge_limit   = 0.0f;

/* ==================== PACKET ==================== */
typedef struct {
  uint32_t node_id;
  uint32_t cycle_id;
  float    vbat;
  float    ibat;
  float    temp_bat;
  uint8_t  bat_fault;
} __attribute__((packed)) esp2_bat_packet_t;

/* ==================== INPUT ==================== */
bool getNextSample(float *v, float *i, float *t)
{
  if (currentMode == MODE_ADC) {
    *v = analogRead(VBAT_ADC_PIN);
    *i = analogRead(IBAT_ADC_PIN);
    *t = analogRead(TEMP_ADC_PIN);
    return true;
  }

  if (currentMode == MODE_UDP) {
    if (!udp_stream.parsePacket()) return false;

    char buf[64];
    int r = udp_stream.read(buf, sizeof(buf) - 1);
    buf[r] = '\0';

    return sscanf(buf, "DC|%f|%f|%f", v, i, t) == 3;
  }

  return false;
}

/* ==================== COMMAND ==================== */
void processCommand(char *msg)
{
  // Tokenize into up to 4 fields
  char *tok[4] = {0};
  int n = 0;

  for (char *p = strtok(msg, "|"); p && n < 4; p = strtok(NULL, "|")) {
    tok[n++] = p;
  }

  if (n < 3) return;  // need at least CMD|ARG|TGT  (MODE) or CMD|ARG|VAL|TGT (CHARGE)

  char *cmd = tok[0];
  char *arg = tok[1];

  // MODE messages are 3 fields: MODE|ADC|2  or MODE|UDP|2
  // CHARGE messages are 3 or 4 fields:
  //   CHARGE|ENABLE|2
  //   CHARGE|DISABLE|2
  //   CHARGE|LIMIT|2.00|2
  char *val = (n == 4) ? tok[2] : NULL;
  char *tgt = (n == 4) ? tok[3] : tok[2];

  if (!cmd || !arg || !tgt) return;
  if (atoi(tgt) != NODE_ID && atoi(tgt) != -1) return;

  /* ---- MODE CONTROL ---- */
  if (!strcmp(cmd, "MODE")) {
    if (!strcmp(arg, "ADC")) {
      currentMode = MODE_ADC;
      Serial.println("[ESP2] Mode -> ADC");
    }
    else if (!strcmp(arg, "UDP")) {
      currentMode = MODE_UDP;
      Serial.println("[ESP2] Mode -> UDP");
    }
  }

  /* ---- CHARGE CONTROL ---- */
  else if (!strcmp(cmd, "CHARGE")) {
    if (!strcmp(arg, "DISABLE")) {
      charge_enable  = false;
      charge_limited = false;
      charge_limit   = 0.0f;
    }
    else if (!strcmp(arg, "ENABLE")) {
      charge_enable  = true;
      charge_limited = false;
    }
    else if (!strcmp(arg, "LIMIT") && val) {
      charge_enable  = true;
      charge_limited = true;
      charge_limit   = atof(val);
    }
  }
}

/* ==================== SETUP ==================== */
void setup()
{
  Serial.begin(115200);

  /* Charger output pins (one-hot) */
  pinMode(PIN_CHARGE_DISABLE, OUTPUT);
  pinMode(PIN_CHARGE_FULL, OUTPUT);
  pinMode(PIN_CHARGE_LIMITED, OUTPUT);

  /* Start with charging disabled */
  digitalWrite(PIN_CHARGE_DISABLE, HIGH);
  digitalWrite(PIN_CHARGE_FULL, LOW);
  digitalWrite(PIN_CHARGE_LIMITED, LOW);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(200);

  udp_tx.begin(DATA_TX_PORT);
  udp_cmd.begin(CMD_PORT);
  udp_stream.begin(STREAM_RX_PORT);

  Serial.println("[ESP2] Battery node ready (ADC default)");
}

/* ==================== LOOP ==================== */
void loop()
{
  /* ---- Commands ---- */
  if (udp_cmd.parsePacket()) {
    char msg[64];
    int r = udp_cmd.read(msg, sizeof(msg) - 1);
    msg[r] = '\0';
    processCommand(msg);
  }

  /* ---- Sample ---- */
  float v_adc, i_adc, t_adc;
  if (!getNextSample(&v_adc, &i_adc, &t_adc)) return;

  float vbat = (v_adc * ADC_TO_VOLTS) / VBAT_GAIN;
  float ibat = (i_adc * ADC_TO_VOLTS) / IBAT_SENS;
  float temp = (t_adc * ADC_TO_VOLTS) * TEMP_GAIN;

  uint8_t fault = BAT_FAULT_NONE;
  if (temp > TEMP_MAX)          fault = BAT_FAULT_OT;
  else if (vbat > VBAT_MAX)     fault = BAT_FAULT_OV;
  else if (vbat >= VBAT_FULL)   fault = BAT_FAULT_FULL;
  else if (vbat < VBAT_MIN)     fault = BAT_FAULT_UV;
  else if (ibat > IBAT_MAX)     fault = BAT_FAULT_OC;

  /* ---- CHARGE CONTROL (one-hot output) ---- */
  if (!charge_enable || fault != BAT_FAULT_NONE) {
    // DISABLE: no charging
    digitalWrite(PIN_CHARGE_DISABLE, HIGH);
    digitalWrite(PIN_CHARGE_FULL, LOW);
    digitalWrite(PIN_CHARGE_LIMITED, LOW);
  }
  else if (vbat >= VBAT_TAPER_START || (charge_limited && ibat > charge_limit)) {
    // LIMITED: taper charging
    digitalWrite(PIN_CHARGE_DISABLE, LOW);
    digitalWrite(PIN_CHARGE_FULL, LOW);
    digitalWrite(PIN_CHARGE_LIMITED, HIGH);
  }
  else {
    // FULL: full current charging
    digitalWrite(PIN_CHARGE_DISABLE, LOW);
    digitalWrite(PIN_CHARGE_FULL, HIGH);
    digitalWrite(PIN_CHARGE_LIMITED, LOW);
  }

  esp2_bat_packet_t pkt = {
    NODE_ID, cycle_id++, vbat, ibat, temp, fault
  };

  udp_tx.beginPacket(SERVER_IP, DATA_TX_PORT);
  udp_tx.write((uint8_t*)&pkt, sizeof(pkt));
  udp_tx.endPacket();

  delay(100);
}
