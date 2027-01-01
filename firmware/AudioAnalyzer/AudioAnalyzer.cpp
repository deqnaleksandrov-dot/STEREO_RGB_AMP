#include "AudioAnalyzer.h"

AudioAnalyzer::AudioAnalyzer(uint8_t resetPin, uint8_t strobePin, uint8_t analogPin, uint8_t ledPin, uint16_t ledsPerBar)
    : _resetPin(resetPin), _strobePin(strobePin), _analogPin(analogPin),
      _ledPin(ledPin), _ledsPerBar(ledsPerBar), _mode(0), 
      _effectSpeed(25), _effectColor(25), _effectMixing(25),
      _autoSense(1.0f), _autoSmooth(300.0f) {
    
    _totalLeds = _ledsPerBar * 7;
    // Dynamically allocate NeoPixel object to prevent copy-assignment memory corruption
    _strip = new Adafruit_NeoPixel(_totalLeds, _ledPin, NEO_GRB + NEO_KHZ800);
    for (int i = 0; i < 7; i++) {
        _raw[i] = 0;
        _smooth[i] = 0.0f;
        _level[i] = 0.0f;
        _peak[i] = 0.0f;
    }
}

AudioAnalyzer::~AudioAnalyzer() {
    if (_strip) {
        delete _strip;
    }
}

void AudioAnalyzer::begin() {
    pinMode(_resetPin, OUTPUT);
    pinMode(_strobePin, OUTPUT);
    pinMode(_analogPin, INPUT);
    // Create an initial state for our pins
  digitalWrite (_resetPin,  LOW);
  digitalWrite (_strobePin, LOW);
  delay(1);
  // Reset the MSGEQ7 as per the datasheet timing diagram
  digitalWrite (_resetPin,  HIGH);
  delay(1);
  digitalWrite (_resetPin,  LOW);
  digitalWrite (_strobePin, HIGH); 
  delay(1);
    _strip->begin();
    _strip->show();
}

void AudioAnalyzer::setBrightness(uint8_t brightness) {
    int finalBrightness = map(brightness, 1, 25, 25, 250);
    _strip->setBrightness(finalBrightness);
}

void AudioAnalyzer::setMode(uint8_t mode) {
    if (mode < 6) {
        _mode = mode;
    }
}

void AudioAnalyzer::setEffect(uint8_t color, uint8_t speed, uint8_t mixing) {
    // Constrain user inputs between 0 and 50
    _effectSpeed = constrain(speed, 0, 50);
    _effectColor = constrain(color, 0, 50);
    _effectMixing = constrain(mixing, 0, 50);
}

uint32_t AudioAnalyzer::getActiveColor(uint32_t hueOffset, uint32_t speedOffset) {
    // Map input color (0-50) to 16-bit hue range (0-65536)
    uint32_t baseHue = map(_effectColor, 0, 50, 0, 65536);
    uint16_t finalHue = (baseHue + hueOffset + speedOffset) % 65536;
    return _strip->gamma32(_strip->ColorHSV(finalHue, 255, 255));
}

void AudioAnalyzer::off() {
    _strip->clear();
    _strip->show();
}

void AudioAnalyzer::update() {
    unsigned long now = millis();
    static unsigned long lastRender = 0;
    static unsigned long lastProcess = 0;
    readMSGEQ7();
    if(now - lastProcess > 20){
    processAudio();
    lastProcess = now;
    }
    if(now - lastRender > 40){
    render();
    lastRender = now;
    }
}

void AudioAnalyzer::readMSGEQ7() {
    int maxRaw = 0;
    for (int i = 0; i < 7; i++) {
        digitalWrite(_strobePin, LOW);
        delayMicroseconds(100); // Output settling time
        _raw[i] = analogRead(_analogPin);
        if (_raw[i] > maxRaw) {
            maxRaw = _raw[i];
        }
         // Channel raw input smoothing
        _smooth[i] = (_smooth[i] * 0.88f) + (_raw[i] * 0.12f);
        digitalWrite(_strobePin, HIGH);
        delayMicroseconds(100); // Reset/strobe cycle time
    }
    // Auto sensitivity logic based on the maximum peak across all 7 channels
    if (maxRaw > _autoSense) {
        _autoSense = (float)maxRaw;
    }
}

void AudioAnalyzer::processAudio() {
    unsigned long now = millis();
    static unsigned long freeze[7] {};
    // Slowly decay autoSense over time
    _autoSense -= 0.01f;
    if (_autoSense < 1.0f) {
        _autoSense = 1.0f;
    }
    // Smooth overall dynamic range scale factor
    _autoSmooth = (_autoSmooth * 0.97f) + (_autoSense * 0.03f);
    if (_autoSmooth < 300.0f) {
        _autoSmooth = 300.0f; // Maximum sensitivity limit
    }
    for (int i = 0; i < 7; i++) {
        // Map height relative to the global autoSmooth scaling factor
        int height = map((long)_smooth[i], 0, (long)_autoSmooth, 0, _ledsPerBar);
        if (height > _ledsPerBar) height = _ledsPerBar;
        if (height < 0) height = 0;
          if (height > _level[i]) {
            _level[i] = (float)height;
        } else {
            _level[i] -= 0.4f;   // Level falloff
        }
        if (_level[i] < 0) _level[i] = 0.0f;
        // Peak indicator falloff
        if (_peak[i] < _level[i]) {
            _peak[i] = _level[i];
            freeze[i] = now;
        } else {
            if(now - freeze[i] > 640){
            _peak[i] -= 0.17f;
            }
        }
        if (_peak[i] < 0) _peak[i] = 0.0f;
    }  
}

void AudioAnalyzer::render() {
    if(_effectSpeed == 0){
        _speedOffset = 0;
    } else{
        _speedOffset += map(_effectSpeed, 0, 50, 0, 1000);
        if(_speedOffset > 65535) _speedOffset = 0;
    }
    _strip->clear();
    switch (_mode) {
        case 0: renderMode0(); break;
        case 1: renderMode1(); break;
        case 2: renderMode2(); break;
        case 3: renderMode3(); break;
        case 4: renderMode4(); break;
        case 5: renderMode5(); break;
    }
    _strip->show();
}

void AudioAnalyzer::renderMode0() { // Solid Color fading white Bar with Peak Dot
    uint32_t peakColor = getActiveColor(0, _speedOffset);
     uint32_t hue = map(_effectColor, 0, 50, 0, 65536);
     uint32_t Hue = (hue + _speedOffset) % 65536;
    for (int b = 0; b < 7; b++) {
        int currentLevel = (int)_level[b];
        int currentPeak = (int)_peak[b];
        int barStart = b * _ledsPerBar;
        for (int l = 0; l < currentLevel; l++) {
            uint16_t sat = map(l, 0, _ledsPerBar, 0, (_effectMixing*14.));
            sat = constrain(sat, 0, 255);
            uint32_t barColor = _strip->gamma32(_strip->ColorHSV(Hue, 255 - sat, 255));
            _strip->setPixelColor(barStart + l, barColor);
        }
        if (currentPeak >= 0 && currentPeak < _ledsPerBar) {
            _strip->setPixelColor(barStart + currentPeak, peakColor);
        }
    }
}

void AudioAnalyzer::renderMode1() { // Rainbow Bar Gradient offset by mixing & color
    for (int b = 0; b < 7; b++) {
        int currentLevel = (int)_level[b];
        int currentPeak = (int)_peak[b];
        int barStart = b * _ledsPerBar;

        for (int l = 0; l < currentLevel; l++) {
            uint32_t hueOffset = map(l, 0, _ledsPerBar, 0, map(_effectMixing, 0, 50, 1000, 65535));
            _strip->setPixelColor(barStart + l, getActiveColor(hueOffset, _speedOffset));
        }
        if (currentPeak >= 0 && currentPeak < _ledsPerBar) {
            _strip->setPixelColor(barStart + currentPeak, 255, 255, 255);
        }
    }
}

void AudioAnalyzer::renderMode2() { // Band Static Spectrum Palette
    for (int b = 0; b < 7; b++) {
        int currentLevel = (int)_level[b];
        int currentPeak = (int)_peak[b];
        int barStart = b * _ledsPerBar;
        uint32_t bandHueOffset = map(b, 0, 6, 0, map(_effectMixing, 0, 50, 5000, 55000));
        uint32_t bandColor = getActiveColor(bandHueOffset, _speedOffset);

        for (int l = 0; l < currentLevel; l++) {
            _strip->setPixelColor(barStart + l, bandColor);
        }
        if (currentPeak >= 0 && currentPeak < _ledsPerBar) {
            _strip->setPixelColor(barStart + currentPeak, 255, 255, 255);
        }
    }
}

void AudioAnalyzer::renderMode5() { // Dynamic Intensity Color Shift
    for (int b = 0; b < 7; b++) {
        int currentLevel = (int)_level[b];
        int currentPeak = (int)_peak[b];
        int barStart = b * _ledsPerBar;
        uint32_t intensityOffset = map(currentLevel, 0, _ledsPerBar, 0, map(_effectMixing, 0, 50, 2500, 50000));
        uint32_t dynamicColor = getActiveColor(intensityOffset, _speedOffset);
        for (int l = 0; l < currentLevel; l++) {
            _strip->setPixelColor(barStart + l, dynamicColor);
        }
        if (currentPeak >= 0 && currentPeak < _ledsPerBar) {
            _strip->setPixelColor(barStart + currentPeak, 255, 255, 255);
        }
    }
}

void AudioAnalyzer::renderMode4() { // Center-Out Split with Background LEDs starting above the Peak
    int halfBar = _ledsPerBar / 2;
    uint32_t barColor = getActiveColor(0, _speedOffset);
    uint32_t mixHueOffset = map(_effectMixing, 0, 50, 0, 65536);
    uint32_t baseHue = map(_effectColor, 0, 50, 0, 65536);
    uint16_t finalHue = (baseHue + mixHueOffset + _speedOffset) % 65536;
    uint32_t topFillColor = _strip->gamma32(_strip->ColorHSV(finalHue, 150, 70));
    for (int b = 0; b < 7; b++) {
        int scaledLevel = map((int)_level[b], 0, _ledsPerBar, 0, halfBar);
        int scaledPeak = map((int)_peak[b], 0, _ledsPerBar, 0, halfBar);
        if (scaledPeak < scaledLevel) scaledPeak = scaledLevel;
        int barStart = b * _ledsPerBar;
        for (int l = 0; l < halfBar; l++) {
            uint32_t col = 0; // Off (black) for gap between level and peak
            if (l < scaledLevel) {
                col = barColor;
            } else if (l >= scaledPeak) {
                col = topFillColor; // Background color lit only from peak outward to outer edges
            }
            _strip->setPixelColor(barStart + halfBar + l, col);
            _strip->setPixelColor(barStart + halfBar - 1 - l, col);
        }
        // Handle remaining odd LED if total length per bar is odd
        for (int l = halfBar * 2; l < _ledsPerBar; l++) {
            _strip->setPixelColor(barStart + l, topFillColor);
        }
    }
}

void AudioAnalyzer::renderMode3() { // Solid Level Bar with Multiple Random Falling Rain Dots
    uint32_t barColor = getActiveColor(0, _speedOffset);
    uint32_t mixHueOffset = map(_effectMixing, 0, 50, 0, 65536);
    uint32_t dotColor = getActiveColor(mixHueOffset, _speedOffset);
    const int MAX_DOTS_PER_BAR = 8;
    struct FallingDot {
        bool active = false;
        float pos = 0.0f;
        float speed = 0.0f;
    };
    static FallingDot dots[7][MAX_DOTS_PER_BAR];
    for (int b = 0; b < 7; b++) {
        int currentLevel = (int)_level[b];
        int barStart = b * _ledsPerBar;
        // Render solid level bar
        for (int l = 0; l < currentLevel; l++) {
            _strip->setPixelColor(barStart + l, barColor);
        }
        // Try spawning a new falling dot 
            //uint16_t spawnChance = map(_effectSpeed, 1, 50, 10, 200);
            uint16_t spawnChance = 38;
            if ((uint16_t)random(0, 1000) < spawnChance) {
                for (int d = 0; d < MAX_DOTS_PER_BAR; d++) {
                    if (!dots[b][d].active) {
                        dots[b][d].active = true;
                        dots[b][d].pos = (float)(_ledsPerBar - 1);
                        dots[b][d].speed = (float)random(12, 40) / 100.0f;
                        break;
                    }
                }
            }
        // Update and render all active falling dots for this bar
        for (int d = 0; d < MAX_DOTS_PER_BAR; d++) {
            if (dots[b][d].active) {
                int dotPos = (int)dots[b][d].pos;
                // Stop dot if it hits or sinks below the current audio level
                if (dots[b][d].pos <= _level[b] || dotPos < currentLevel) {
                    dots[b][d].active = false;
                } else {
                    if (dotPos < _ledsPerBar) {
                        _strip->setPixelColor(barStart + dotPos, dotColor);
                    }
                    dots[b][d].pos -= dots[b][d].speed;
                }
            }
        }
    }
}