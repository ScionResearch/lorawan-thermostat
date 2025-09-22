/************************************************************************************************************
LoRaWAN random keys (MSB first)
DevEUI  ae3a148eefd990a1
JoinEUI 93fa659747146cf5
AppKey  a56bd19cf26fe728206aeb8c687fb438

LSB first, byte arrays for LMIC lib
DevEUI (LSB):  { 0xa1, 0x90, 0xd9, 0xef, 0x8e, 0x14, 0x3a, 0xae, }
JoinEUI (LSB): { 0xf5, 0x6c, 0x14, 0x47, 0x97, 0x65, 0xfa, 0x93, }
AppKey (MSB):  { 0xa5, 0x6b, 0xd1, 0x9c, 0xf2, 0x6f, 0xe7, 0x28, 0x20, 0x6a, 0xeb, 0x8c, 0x68, 0x7f, 0xb4, 0x38, }

************************************************************************************************************/

// DEVEUI -> This should also be in little endian format.
static const u1_t PROGMEM DEVEUI[8] = { 0xa1, 0x90, 0xd9, 0xef, 0x8e, 0x14, 0x3a, 0xae };

// APPEUI (or JOINEUI) -> This must be in little-endian format, so least-significant-byte first.
static const u1_t PROGMEM APPEUI[8] = { 0xf5, 0x6c, 0x14, 0x47, 0x97, 0x65, 0xfa, 0x93 };

// APPKEY -> This key should be in big endian format.
static const u1_t PROGMEM APPKEY[16] = { 0xa5, 0x6b, 0xd1, 0x9c, 0xf2, 0x6f, 0xe7, 0x28, 0x20, 0x6a, 0xeb, 0x8c, 0x68, 0x7f, 0xb4, 0x38 };

void os_getDevEui(uint8_t* buf) {
  memcpy_P(buf, DEVEUI, 8);
}

void os_getArtEui(uint8_t* buf) {
  memcpy_P(buf, APPEUI, 8);
}

void os_getDevKey(uint8_t* buf) {
  memcpy_P(buf, APPKEY, 16);
}