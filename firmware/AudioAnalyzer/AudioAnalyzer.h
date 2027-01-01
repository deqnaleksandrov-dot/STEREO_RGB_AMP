#ifndef AUDIO_ANALYZER_H
#define AUDIO_ANALYZER_H

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

class AudioAnalyzer {
public:
    AudioAnalyzer(uint8_t resetPin, uint8_t strobePin, uint8_t analogPin, uint8_t ledPin, uint16_t ledsPerBar);
    ~AudioAnalyzer();
    void begin();
    void update();
    void off();
    void setBrightness(uint8_t brightness);
    void setMode(uint8_t mode);
    void setEffect(uint8_t color, uint8_t speed, uint8_t mixing);

private:
    uint8_t _resetPin;
    uint8_t _strobePin;
    uint8_t _analogPin;
    uint8_t _ledPin;
    uint16_t _ledsPerBar;
    uint16_t _totalLeds;
    Adafruit_NeoPixel* _strip;
    // Signal processing arrays & variables
    int _raw[7];
    float _smooth[7];
    float _level[7];
    float _peak[7];
    float _autoSense;
    float _autoSmooth;
    // Display configuration
    uint8_t _mode;
    uint8_t _effectSpeed;
    uint8_t _effectColor;
    uint8_t _effectMixing;
    uint16_t _speedOffset;
    void readMSGEQ7();
    void processAudio();
    void render();
    uint32_t getActiveColor(uint32_t hueOffset = 0, uint32_t speedOffset = 0);
    // Private mode render functions (0 to 5)
    void renderMode0(); // Solid bar with peak
    void renderMode1(); // Rainbow gradient per bar
    void renderMode2(); // Channel-based static color palette
    void renderMode3(); // Dynamic color shift on intensity
    void renderMode4(); // Center-out fill bar
    void renderMode5(); // Peak dots only
};

#endif