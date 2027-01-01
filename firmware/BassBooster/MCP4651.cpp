#include "MCP4651.h"

const float gain_map [13] {
    1.3,
    1.6,
    1.8,
    2.2,
    3.,
    4.,
    4.7,
    6.,
    7.3,
    9.4,
    12.3,
    15.9,
    23.5
};

MCP4651::MCP4651() {
    _wire = &Wire;
}

void MCP4651::begin(TwoWire &wirePort) {
    _wire = &wirePort;
    _wire->begin();
}

void MCP4651::setBoost(uint8_t level) {
    if (level > 12) level = 12;
    float t = (float)level / 12.0f;
    float r0 = 10.0f + t * (85.0f - 10.0f);  // Pot0 (A-W): 10k to 85k
    // float r1 = 1.5f + t * (22.0f - 1.5f);   // Pot1 (A-W): 1.5k -> 22k
    //r1 = 1.25f + 0.45f * expf(0.32f * level);
    float r1 = gain_map[level];
    setResistanceAW(ADDR_IC1, 0, r0);
    setResistanceAW(ADDR_IC1, 1, r1);
    setResistanceAW(ADDR_IC2, 0, r0);
    setResistanceAW(ADDR_IC2, 1, r1);
}

void MCP4651::setExtraBass(uint8_t level) {
    if (level > 10) level = 10;
    float t = (float)level / 10.0f;
    float r0 = 85.0f + t * (100.0f - 85.0f); // Pot0 (A-W): 85k to 100k
    float r1 = 23.5f;                        // Pot1 (A-W): Fixed at 23.5k
    //float r1 = 23.5f + t * (40.0f - 23.5f);
    setResistanceAW(ADDR_IC1, 0, r0);
    setResistanceAW(ADDR_IC1, 1, r1);
    setResistanceAW(ADDR_IC2, 0, r0);
    setResistanceAW(ADDR_IC2, 1, r1);
}

// Private helper calculating steps specifically for Terminal A to Wiper (R_AW)
void MCP4651::setResistanceAW(uint8_t address, uint8_t wiper, float kOhm) {
    if (kOhm < 0.0f) kOhm = 0.0f;
    if (kOhm > 100.0f) kOhm = 100.0f;
    // Convert requested R_AW to internal R_WB (R_WB = 100k - R_AW)
    float rWB = 100.0f - kOhm;
    uint16_t step = (uint16_t)roundf((rWB / 100.0f) * 256.0f);
    uint8_t reg = (wiper == 0) ? WIPER0_REG : WIPER1_REG;
    writeRegister(address, reg, step);
}

bool MCP4651::writeRegister(uint8_t address, uint8_t reg, uint16_t value) {
    if (value > 256) value = 256;
    // MCP4651 Bit-packing:
    // Byte 1: [ AD3 AD2 AD1 AD0 C1 C0 D9 D8 ]  (D9=0, D8=value bit 8)
    // Byte 2: [ D7  D6  D5  D4  D3 D2 D1 D0 ]  (D7..D0 = value bits 7..0)
    uint8_t cmdByte = (reg << 4) | ((value >> 8) & 0x01);
    uint8_t dataByte = value & 0xFF;
    _wire->beginTransmission(address);
    _wire->write(cmdByte);
    _wire->write(dataByte);

    return (_wire->endTransmission() == 0);
}