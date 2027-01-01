#ifndef MCP4651_H
#define MCP4651_H

#include <Arduino.h>
#include <Wire.h>

class MCP4651 {
public:
    MCP4651();

    void begin(TwoWire &wirePort = Wire);
    void setBoost(uint8_t level);       // Range: 0 to 12
    void setExtraBass(uint8_t level);   // Range: 0 to 10

private:
    TwoWire *_wire;

    static const uint8_t ADDR_IC1   = 0x28; // Channel 1
    static const uint8_t ADDR_IC2   = 0x2A; // Channel 2
    static const uint8_t WIPER0_REG = 0x00;
    static const uint8_t WIPER1_REG = 0x01;

    void setResistanceAW(uint8_t address, uint8_t wiper, float kOhm);
    bool writeRegister(uint8_t address, uint8_t reg, uint16_t value);
};

#endif // MCP4651_H