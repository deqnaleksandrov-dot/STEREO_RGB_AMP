#ifndef EEPROM_24LC64_H
#define EEPROM_24LC64_H

#include <Arduino.h>
#include <Wire.h>

class EEPROM_24LC64 {
public:
    EEPROM_24LC64(uint8_t i2cAddr = 0x50, TwoWire &wirePort = Wire);
    void begin();
    void writeByte(uint16_t memoryAddress, uint8_t data);
    uint8_t readByte(uint16_t memoryAddress);
    // Writes any type (int, float, array, struct) to EEPROM
    template <typename T>
    T& put(uint16_t address, const T& data) {
        const uint8_t* ptr = (const uint8_t*)&data;
        for (size_t i = 0; i < sizeof(T); i++) {
            writeByte(address + i, ptr[i]);
        }
        return (T&)data;
    }
    // Reads any type (int, float, array, struct) from EEPROM
    template <typename T>
    T& get(uint16_t address, T& data) {
        uint8_t* ptr = (uint8_t*)&data;
        for (size_t i = 0; i < sizeof(T); i++) {
            ptr[i] = readByte(address + i);
        }
        return data;
    }
private:
    uint8_t _i2cAddr;
    TwoWire* _wire;
};

#endif