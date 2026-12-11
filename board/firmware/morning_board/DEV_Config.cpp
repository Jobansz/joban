// Waveshare's e-paper glue, changed to use the ESP32-S3's hardware SPI (the original toggles pins by hand,
// which takes seconds per page). Pins are the ESP32-S3-ePaper-3.97 board's.
#include "DEV_Config.h"
#include <SPI.h>

static SPISettings epdSpi(16000000, MSBFIRST, SPI_MODE0);

void GPIO_Config(void) {
  pinMode(EPD_BUSY_PIN, INPUT);
  pinMode(EPD_RST_PIN, OUTPUT);
  pinMode(EPD_DC_PIN, OUTPUT);
  pinMode(EPD_CS_PIN, OUTPUT);
  digitalWrite(EPD_CS_PIN, HIGH);
}

void GPIO_Mode(UWORD GPIO_Pin, UWORD Mode) { pinMode(GPIO_Pin, Mode == 0 ? INPUT : OUTPUT); }

UBYTE DEV_Module_Init(void) {
  GPIO_Config();
  SPI.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, -1);
  return 0;
}

void DEV_SPI_WriteByte(UBYTE data) {
  SPI.beginTransaction(epdSpi);
  digitalWrite(EPD_CS_PIN, LOW);
  SPI.transfer(data);
  digitalWrite(EPD_CS_PIN, HIGH);
  SPI.endTransaction();
}

// many data bytes in one go (DC must already be high)
void DEV_SPI_Write_nByte(UBYTE *pData, UDOUBLE len) {
  SPI.beginTransaction(epdSpi);
  digitalWrite(EPD_CS_PIN, LOW);
  SPI.writeBytes(pData, len);
  digitalWrite(EPD_CS_PIN, HIGH);
  SPI.endTransaction();
}

UBYTE DEV_SPI_ReadByte() { return 0xFF; } // never needed: the board only writes to the panel

void DEV_Module_Exit(void) { digitalWrite(EPD_RST_PIN, LOW); }
