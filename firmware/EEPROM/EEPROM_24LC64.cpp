#include "EEPROM_24LC64.h"

EEPROM_24LC64::EEPROM_24LC64(uint8_t i2cAddr, TwoWire &wirePort) {
    _i2cAddr = i2cAddr;
    _wire = &wirePort;
}

void EEPROM_24LC64::begin() {
    _wire->begin();
}

void EEPROM_24LC64::writeByte(uint16_t memoryAddress, uint8_t data) {
    _wire->beginTransmission(_i2cAddr);
    _wire->write((uint8_t)(memoryAddress >> 8));   // High Byte Address
    _wire->write((uint8_t)(memoryAddress & 0xFF)); // Low Byte Address
    _wire->write(data);
    _wire->endTransmission();
    delay(5); // Internal write cycle delay (T_wc max 5ms)
}

uint8_t EEPROM_24LC64::readByte(uint16_t memoryAddress) {
    uint8_t data = 0;
    _wire->beginTransmission(_i2cAddr);
    _wire->write((uint8_t)(memoryAddress >> 8));   // High Byte Address
    _wire->write((uint8_t)(memoryAddress & 0xFF)); // Low Byte Address
    _wire->endTransmission();

    _wire->requestFrom(_i2cAddr, (uint8_t)1);
    if (_wire->available()) {
        data = _wire->read();
    }
    return data;
}