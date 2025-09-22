#include "defines.h"

// Forward declarations ------------------------------------------------------|
void onEvent(ev_t ev);
void do_send(osjob_t* j);
uint8_t setBattLevel(void);
bool getModbusData(void);
bool getModbusFloat32(uint16_t reg, float *float_ptr);
float uint16_to_float32(uint16_t * wordArray);
float uint16_swap_to_float32(uint16_t * wordArray);
void getSensorData(void);
void setLED(uint colour);
void updateLED(void);
void printHex2(unsigned v);
void setupPins(void);
void setupAnalogue(void);
void setupModbus(void);
void setupLED(void);

// Setup ---------------------------------------------------------------------|

void setup() {
  Serial.begin(115200);
  debug = true;
  delay(5000);
  if (debug) {
    Serial.println(F("Starting"));
    Serial.println("DPS310 sensor start");
  }

  if (!dps.begin_I2C()) {
    if (debug) Serial.println("Failed to find DPS");
    //while (1) yield();
  }
  if (debug) Serial.println("DPS OK!");

  // Setup highest precision
  dps.configurePressure(DPS310_128HZ, DPS310_8SAMPLES);
  dps.configureTemperature(DPS310_128HZ, DPS310_8SAMPLES);

  dps_temp->printSensorDetails();
  dps_pressure->printSensorDetails();

  setupPins();
  setupAnalogue();
  setupModbus();
  setupLED();

  // LMIC init
  os_init_ex(&lorawan_pins);
  // Reset the MAC state. Session and pending data transfers will be discarded.
  LMIC_reset();
  // Disable link-check mode and ADR, because ADR tends to complicate testing.
  LMIC_setLinkCheckMode(1);
  // Set the data rate to Spreading Factor 7.  This is the fastest supported rate for 125 kHz channels, and it
  // minimizes air time and battery power. Set the transmission power to 14 dBi (25 mW).
  LMIC_setDrTxpow(DR_SF7, 14);

  LMIC_setBatteryLevel(setBattLevel());

  do_send(&sendjob);
  LED_update_ts = millis();
}

// Loop ----------------------------------------------------------------------|

void loop() {
  os_runloop_once();
  if (txCounter >= 10) LMIC_setBatteryLevel(setBattLevel());
  if ((millis() - LED_update_ts) > 20) {
    LED_update_ts = millis();
    updateLED();
  }
}

// ISR callbacks -------------------------------------------------------------|

void onEvent(ev_t ev) {
  switch (ev) {
    case EV_SCAN_TIMEOUT:
      if (debug) Serial.println(F("EV_SCAN_TIMEOUT"));
      break;
    case EV_BEACON_FOUND:
      if (debug) Serial.println(F("EV_BEACON_FOUND"));
      break;
    case EV_BEACON_MISSED:
      if (debug) Serial.println(F("EV_BEACON_MISSED"));
      break;
    case EV_BEACON_TRACKED:
      if (debug) Serial.println(F("EV_BEACON_TRACKED"));
      break;
    case EV_JOINING:
      if (debug) Serial.println(F("EV_JOINING"));
      system_status = JOINING;
      setLED(system_status);
      break;
    case EV_JOINED:
      if (debug) Serial.println(F("EV_JOINED"));
      system_status = JOINED_IDLE;
      setLED(system_status);
      {
        u4_t netid = 0;
        devaddr_t devaddr = 0;
        u1_t nwkKey[16];
        u1_t artKey[16];
        LMIC_getSessionKeys(&netid, &devaddr, nwkKey, artKey);
        if (debug) {
          Serial.print("netid: ");
          Serial.println(netid, DEC);
          Serial.print("devaddr: ");
          Serial.println(devaddr, HEX);
          Serial.print("AppSKey: ");
          for (size_t i = 0; i < sizeof(artKey); ++i) {
            if (i != 0)
              Serial.print("-");
            printHex2(artKey[i]);
          }
          Serial.println("");
          Serial.print("NwkSKey: ");
          for (size_t i = 0; i < sizeof(nwkKey); ++i) {
            if (i != 0)
              Serial.print("-");
            printHex2(nwkKey[i]);
          }
          Serial.println();
        }
      }
      break;
    case EV_RFU1:
      if (debug) Serial.println(F("EV_RFU1"));
      break;
    case EV_JOIN_FAILED:
      if (debug) Serial.println(F("EV_JOIN_FAILED"));
      system_status = SYS_ERROR;
      setLED(system_status);
      break;
    case EV_REJOIN_FAILED:
      if (debug) Serial.println(F("EV_REJOIN_FAILED"));
      system_status = SYS_ERROR;
      setLED(system_status);
      break;
    case EV_TXCOMPLETE:
      if (debug) Serial.println(F("EV_TXCOMPLETE (includes waiting for RX windows)"));
      system_status = JOINED_IDLE;
      setLED(system_status);
      if (LMIC.txrxFlags & TXRX_ACK)
        if (debug) Serial.println(F("Received ack"));
      if (LMIC.dataLen) {
        if (debug) {
          Serial.print(F("Received "));
          Serial.print(LMIC.dataLen);
          Serial.println(F(" bytes of payload."));

          float setpoint;
          memcpy(&setpoint, LMIC.frame + LMIC.dataBeg, sizeof(float));
          Serial.print("Receievd new setpoint: ");
          Serial.println(setpoint, 2);

          if (setpoint >= 0 && setpoint <= 80) sensor.set_point = setpoint;
        }
      }
      // Schedule next transmission
      os_setTimedCallback(&sendjob, os_getTime() + sec2osticks(TX_INTERVAL), do_send);
      break;
    case EV_LOST_TSYNC:
      if (debug) Serial.println(F("EV_LOST_TSYNC"));
      break;
    case EV_RESET:
      if (debug) Serial.println(F("EV_RESET"));
      break;
    case EV_RXCOMPLETE:
      // data received in ping slot
      if (debug) Serial.println(F("EV_RXCOMPLETE"));
      break;
    case EV_LINK_DEAD:
      if (debug) Serial.println(F("EV_LINK_DEAD"));
      system_status = SYS_ERROR;
      setLED(system_status);
      break;
    case EV_LINK_ALIVE:
      if (debug) Serial.println(F("EV_LINK_ALIVE"));
      system_status = JOINED_IDLE;
      setLED(system_status);
      break;
    case EV_SCAN_FOUND:
      if (debug) Serial.println(F("EV_SCAN_FOUND"));
      break;
    case EV_TXSTART:
      if (debug) Serial.println(F("EV_TXSTART"));
      system_status = TRANSMITTING;
      setLED(system_status);
      break;
    case EV_TXCANCELED:
      if (debug) Serial.println(F("EV_TXCANCELED"));
      break;
    case EV_RXSTART:
      /* do not print anything -- it wrecks timing */
      break;
    case EV_JOIN_TXCOMPLETE:
      if (debug) Serial.println(F("EV_JOIN_TXCOMPLETE: no JoinAccept"));
      system_status = NOT_JOINED;
      setLED(system_status);
      break;

    default:
      if (debug) Serial.print(F("Unknown event: "));
      if (debug) Serial.println((unsigned)ev);
      break;
  }
}

void do_send(osjob_t* j) {
  // Check if there is not a current TX/RX job running
  if (LMIC.opmode & OP_TXRXPEND) {
    if (debug) Serial.println(F("OP_TXRXPEND, not sending"));
  } else {
    setLED(CYAN);
    //if (!getModbusData()) Serial.println("Modbus error");
    getSensorData();
    memcpy(payload, &sensor, sizeof(sensor));

    // prepare upstream data transmission at the next possible time.
    // transmit on port 1 (the first parameter); you can use any value from 1 to 223 (others are reserved).
    // don't request an ack (the last parameter, if not zero, requests an ack from the network).
    // Remember, acks consume a lot of network resources; don't ask for an ack unless you really need it.
    LMIC_setTxData2(1, payload, sizeof(payload) - 1, 1);

    txCounter++;
    setLED(system_status);
  }
  // Next TX is scheduled after TX_COMPLETE event.
}

// Main loop functions -------------------------------------------------------|

uint8_t setBattLevel(void) {
  txCounter = 0;
  digitalWrite(PIN_PER_PWR, HIGH);
  delay(1);
  uint32_t vBatRaw = analogRead(PIN_V_BATT);
  mV = (float)vBatRaw * mV_PER_LSB;
  digitalWrite(PIN_PER_PWR, LOW);
  if (debug) Serial.printf("Batt mV: %imV\n", (uint32_t)mV);
  if ((mV > 3700) || (mV < 100)) return MCMD_DEVS_EXT_POWER;  // Assume plugged in to external supply
  if (mV < 3400) return 1;                    // Battery dead
  uint32_t Vrange = mV - 3400;
  if (Vrange > 199) Vrange = 199;
  if (debug) Serial.printf("V range: %imV\n", Vrange);
  uint8_t bLevel = (uint8_t)(Vrange * 1.27) + 1;
  if (debug) Serial.printf("LoRa batt level: %i\n", bLevel);
  return bLevel;
}

// User configured - gets specified registers and loads correct types into struct for radio payload
bool getModbusData(void) {
  return true;
}

// Uint16 byes are swapped for the TUF-2000M water meter!
bool getModbusFloat32(uint16_t reg, float *float_ptr) {
  digitalWrite(PIN_PER_PWR, HIGH);
  if (!modbus.readHoldingRegisters(MB_SLAVE_ID, reg, holding_register, 2)) {
    if (debug) Serial.println("Modbus comm fail");
    digitalWrite(PIN_PER_PWR, LOW);
    return false;
  }
  *float_ptr = uint16_swap_to_float32(&holding_register[0]); // Swap MSB with LSB for each uint16, and return resulting float32 (TUF-2000M specific!)
  digitalWrite(PIN_PER_PWR, LOW);
  return true;
}

// Takes array of 2 uint16 variables and returns combined as float32
float uint16_to_float32(uint16_t * wordArray) {
  float tempFloat;
  memcpy(&tempFloat, wordArray, sizeof(float));
  return tempFloat;
}

// Takes array of 2 uint16 variables, swaps MSByte and LSbyte for each and returns combined as float32
float uint16_swap_to_float32(uint16_t * wordArray) {
  uint16_t swapArray[2] = {wordArray[1], wordArray[0]};
  return uint16_to_float32(swapArray);
}

// Get DPS310 pressure and temperature
void getSensorData(void) {
  sensors_event_t temp_event, pressure_event;

  dps_temp->getEvent(&temp_event);
  dps_pressure->getEvent(&pressure_event);
  sensor.temperature = temp_event.temperature;
  if (debug) {
    Serial.print("Temperature: ");
    Serial.print(sensor.temperature);
    Serial.println("°C");
  }

  sensor.pressure = pressure_event.pressure;
  if (debug) {
    Serial.print("Pressure: ");
    Serial.print(sensor.pressure);
    Serial.println("hPa");
  }
}

// Utility functions ---------------------------------------------------------|

void setLED(uint colour) {
  LED.setPixelColor(0, colour);
  LED.show();
}

// Breathe effect so we know the MCU is not stalled
void updateLED(void) {
  uint8_t red = 0xFF & (system_status >> 16);
  uint8_t green = 0xFF & (system_status >> 8);
  uint8_t blue = 0xFF & system_status;
  if (brightening && (brightness >= 100)) brightening = false;
  else if (!brightening && (brightness == 0)) brightening = true;
  if (brightening) brightness ++;
  else brightness --;
  float scale_factor = (float)brightness/100.0;
  red *= scale_factor;
  green *= scale_factor;
  blue *= scale_factor;
  uint32_t colour = red << 16 | green << 8 | blue;
  setLED(colour);
}

void printHex2(unsigned v) {
  v &= 0xff;
  if (v < 16)
    Serial.print('0');
  Serial.print(v, HEX);
}

// Debug functions -----------------------------------------------------------|



// Setup functions -----------------------------------------------------------|

void setupPins(void) {
  pinMode(PIN_PER_PWR, OUTPUT);
  digitalWrite(PIN_PER_PWR, LOW);
}

void setupAnalogue(void) {
  analogReference(AR_INTERNAL1V65);
  analogReadResolution(12);
}

void setupModbus(void) {
  modbus.begin(MB_BAUD);
}

void setupLED(void) {
  LED.begin();
  LED.clear();
  LED.setPixelColor(0, AMBER);
  LED.show();
}