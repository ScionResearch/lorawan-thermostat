// Modbus defines
#define MB_BAUD 9600
#define MB_SLAVE_ID 1

// Lib includes --------------------------->
#include <stdint.h>
#include <delay.h>
#include <lmic.h>
#include <hal/hal.h>
#include <SPI.h>
#include <Adafruit_DPS310.h>
#include <Wire.h>
#include <Adafruit_NeoPixel.h>

// Modbus interface
#include <ModbusRTUMaster.h>

#include "loraKeys.h"

// Pin defines ---------------------------->
#define PIN_XIN32 0
#define PIN_XOUT32 1
#define PIN_V_BATT 2
#define PIN_IO_0 3
#define PIN_IO_1 4
#define PIN_IO_2 5
#define PIN_IO_3 6
#define PIN_RFM_RESET 7
#define PIN_RFM_MOSI 8
#define PIN_RFM_SCK 9
#define PIN_RFM_MISO 10
#define PIN_RFM_CS 11
#define PIN_RS485_TX 14
#define PIN_RS485_RX 15
#define PIN_SHT_SDA 16
#define PIN_SHT_SCL 14
#define PIN_PER_PWR 18
#define PIN_RFM_DIO0 19
#define PIN_RFM_DIO1 22
#define PIN_RFM_DIO2 23
#define PIN_USB_D_N 24
#define PIN_USB_D_P 25
#define PIN_IO_4 27
#define PIN_IO_5 28
#define PIN_LED_DATA 28
#define PIN_SWCLK 30
#define PIN_SWDIO 31

#define mV_PER_LSB  1.188

// LED colours ---------------------------->
#define RED     0xFF0000
#define GREEN   0x00FF00
#define BLUE    0x0000FF
#define YELLOW  0xFFFF00
#define CYAN    0x00FFFF
#define MAGENTA 0xFF00FF
#define AMBER   0xFFAA00
#define WHITE   0xFFFFFF
#define BLACK   0

// Status colours
#define JOINING       MAGENTA
#define NOT_JOINED    AMBER
#define TRANSMITTING  BLUE
#define JOINED_IDLE   GREEN
#define SYS_ERROR     RED
#define MODBUS_REQ    CYAN

// Objects -------------------------------->

Adafruit_DPS310 dps;
Adafruit_Sensor* dps_temp = dps.getTemperatureSensor();
Adafruit_Sensor* dps_pressure = dps.getPressureSensor();
ModbusRTUMaster modbus(Serial1);
Adafruit_NeoPixel LED(1, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);

// Data structures ------------------------>

// Modbus registers for TUF-2000M ultrasonic flow sensor
struct sensor_data {
  float set_point;
  float temperature;
  float pressure;
};

// Globals -------------------------------->

// Boolean flags
bool debug = true;

// Status variables
uint32_t system_status = JOINING;
uint8_t brightness = 100;
bool brightening = false;
float mV;

// Counters and time stamps
uint32_t currentMillis = 0;
uint32_t txMillis = 0;
uint32_t txCounter = 0;
uint32_t LED_update_ts;

// payload to send to gateway
static uint8_t payload[sizeof(sensor_data) + 1];
static osjob_t sendjob;

// Schedule TX every this many seconds (might become longer due to duty cycle limitations).
const unsigned TX_INTERVAL = 60;

// LoRaWAN Basic Module
const lmic_pinmap lorawan_pins = {
  .nss = PIN_RFM_CS,
  .rxtx = LMIC_UNUSED_PIN,
  .rst = PIN_RFM_RESET,
  .dio = { PIN_RFM_DIO0, PIN_RFM_DIO1, PIN_RFM_DIO2 },
  .rxtx_rx_active = 0,
  .rssi_cal = 8,  // LBT cal for the Adafruit Feather M0 LoRa, in dB
  .spi_freq = 8000000,
};

// Modbus data
sensor_data sensor;
uint16_t holding_register[100];

