/*  #include <OneWire.h>                 //  Library if you want to use the DS18b20 temp sensor instead of the original mcp9701A thought the pinout is different and must be flipped on the pcb 
#include <DallasTemperature.h>  */       // and a 4.7k pullup resistor is required on the 'SENSOR_PIN' to 3.3V
#include <Wire.h>
#include <TDA7439.h>
#include <RotaryEncoder.h>
#include <IRremote.hpp>
#include "Menu.h"
#include "MCP4651.h"
#include "EEPROM_24LC64.h"
#include "AudioAnalyzer.h"

#define IRpin 2
#define buttonPin 29
#define encButtonPin 8
#define fan 11
#define pw 12
#define sp 13
#define bt_enable 9
#define cl 28
#define SENSOR_PIN 27
#define MSGEQ7_RESET 14
#define MSGEQ7_STROBE 15
#define MSGEQ7_ANALOG 26
#define LED_PIN 3
#define LEDS_PER_BAR 32

#define power 0xB34C
#define sleep 0xAB54
#define mute 0xFE01
#define radio 0xF906
#define cd 0xAC53
#define aux 0xF00F
#define vol_up 0xFC03
#define vol_down 0xFD02
#define pr1 0xF807
#define pr2 0xF708
#define pr3 0xF609
#define pr4 0xF50A
#define pr5 0xF40B
#define pr6 0xF30C
#define first 0xE718
#define last 0xE619
#define playPause 0xE41B
#define playStop 0xE51A
#define previous 0xA857
#define next 0xA758
#define minus 0x619E
#define plus 0xDB24
#define playMode 0xDE21
#define alarm1 0xDD22
#define alarm2 0x9D62
#define alarmSetup 0x5DA2

/*  OneWire oneWire(SENSOR_PIN);            //for ds18b20
DallasTemperature sensors(&oneWire);  */
RotaryEncoder encoder(6, 7, RotaryEncoder::LatchMode::FOUR3);
TDA7439 tda;
MCP4651 filter;
EEPROM_24LC64 eeprom;  // Defaults to 0x50 address
AudioAnalyzer analyzer(MSGEQ7_RESET, MSGEQ7_STROBE, MSGEQ7_ANALOG, LED_PIN, LEDS_PER_BAR);
// --- Data Structures ---
struct EQSettings {
  int sub = 0;   // 0 - 22
  int bass = 0;  // -7 - 7
  int mid = 0;   // -7 - 7
  int treb = 0;  // -7 - 7
};
// 6 EQ Presets (0 to 5) each holding their own Sub, Bass, Mid, and Treble
EQSettings eqPresets[6];
int eqPreset = 0;  // Current active EQ Preset index (0 - 5)
// --- Other Setting Variables ---
int volume = 15;  // 0 - 48
bool isMuted = false;
int balance = 0;                     // -15 - 15
int selectedInput = 0;               // 0 - 3
int inputGains[4] = { 0, 0, 0, 0 };  // 0 - 15 per input channel
volatile bool rgbOn = false;
volatile int brightness = 80;  // 0 - 100
// RGB Settings: 6 modes (0..5), 3 variables per mode (0: Color, 1: Speed, 2: Mixing)
volatile int rgbSettings[6][3] = {
  { 50, 50, 50 },
  { 50, 50, 50 },
  { 50, 50, 50 },
  { 50, 50, 50 },
  { 50, 50, 50 },
  { 50, 50, 50 }
};
volatile int selectedRgbMode = 0;    // 0 to 5
int selectedRgbEffect = 0;  // 0: Speed, 1: Color, 2: Mixing
// Mock / System status variables
int currentTemp = 35;  // °C
bool isClipping = false;
long oldPosition = -999;
bool standby = true;
bool last_standby = true;
bool refresh = true;
volatile bool startLEDs = false;
volatile bool updateBrightness = false;

// --- EEPROM Memory Address Map ---
const uint16_t ADDR_EQ_PRESETS = 0;
const uint16_t ADDR_EQ_PRESET = ADDR_EQ_PRESETS + sizeof(eqPresets);
const uint16_t ADDR_SELECTED_INPUT = ADDR_EQ_PRESET + sizeof(eqPreset);
const uint16_t ADDR_INPUT_GAINS = ADDR_SELECTED_INPUT + sizeof(selectedInput);
const uint16_t ADDR_RGB_ON = ADDR_INPUT_GAINS + sizeof(inputGains);
const uint16_t ADDR_BRIGHTNESS = ADDR_RGB_ON + sizeof(rgbOn);
const uint16_t ADDR_RGB_SETTINGS = ADDR_BRIGHTNESS + sizeof(brightness);
const uint16_t ADDR_SELECTED_RGB_MODE = ADDR_RGB_SETTINGS + sizeof(rgbSettings);
const uint16_t ADDR_BALANCE = ADDR_SELECTED_RGB_MODE + sizeof(selectedRgbMode);

// --- Menu State Machine ---
enum MenuState {
  STATE_NORMAL,
  STATE_VOLUME,
  STATE_MAIN_MENU,
  STATE_SET_SUB,
  STATE_SET_BASS,
  STATE_SET_MID,
  STATE_SET_TREB,
  STATE_SET_EQ,
  STATE_SET_GAIN_SELECT,
  STATE_SET_GAIN_VALUE,
  STATE_SET_RGB_ON,
  STATE_SET_RGB_MODE_SELECT,
  STATE_SET_RGB_EFFECT_SELECT,
  STATE_SET_RGB_EFFECT_VALUE,
  STATE_SET_BRIGHTNESS,
  STATE_SET_DEFAULT_PRESET,
  STATE_SET_BALANCE
};
MenuState currentState = STATE_NORMAL;
int selectedMenuItem = 0;  // 0 to 9 in Main Menu
// --- Timing / Inactivity Timeout ---
unsigned long lastActivityTime = 0;
const unsigned long TIMEOUT_MS = 3500;  // Time idle before returning to normal display
// --- Button Event Enumeration ---
enum ButtonEvent { NONE,  SHORT_PRESS, LONG_PRESS };
// External/Custom button reading function prototype
volatile ButtonEvent btnEvent = NONE;
int currentPos;

void resetToNormalDisplay() {
  switch(currentState){       // Save settings
    case STATE_SET_SUB:
    case STATE_SET_BASS:
    case STATE_SET_MID:
    case STATE_SET_TREB:
    case STATE_SET_DEFAULT_PRESET:
      eeprom.put(ADDR_EQ_PRESETS, eqPresets);
    break;
    case STATE_SET_GAIN_VALUE:
      eeprom.put(ADDR_INPUT_GAINS, inputGains);
    break;
    case STATE_SET_RGB_EFFECT_VALUE:
      eeprom.put(ADDR_RGB_SETTINGS, rgbSettings);
    break;
    case STATE_SET_BRIGHTNESS:
      eeprom.put(ADDR_BRIGHTNESS, brightness);
    break;
    case STATE_SET_BALANCE:
      eeprom.put(ADDR_BALANCE, balance);
    break;
  }
  encoder.setPosition(volume);    // Turn display to home screen
  currentPos = volume;
  currentState = STATE_NORMAL;
}

void setup() {
  attachInterrupt(digitalPinToInterrupt(6), checkPosition, CHANGE);
  attachInterrupt(digitalPinToInterrupt(7), checkPosition, CHANGE);
  IrReceiver.begin(IRpin, DISABLE_LED_FEEDBACK);
  Wire.begin();
  analogReadResolution(12);
 // Serial.begin(115200);
  //unsigned long startWait = millis();
 // while (!Serial && (millis() - startWait < 3000)) {}
 // delay(500);
  //Serial.println("Hello, world!");
  pinMode(fan, OUTPUT);
  pinMode(pw, OUTPUT);
  pinMode(sp, OUTPUT);
  pinMode(bt_enable, OUTPUT);
  pinMode(buttonPin, INPUT);
  pinMode(encButtonPin, INPUT_PULLUP);
  pinMode(cl, INPUT);
  attachInterrupt(encButtonPin, ISR_button, CHANGE);
}

void loop() {
  read_buttons();
  read_ir();

  if (standby) {  // Turn everything off in standby
  if (!last_standby){
    last_standby = true;
    startLEDs = false;
    analyzer.off();
    pinMode(MSGEQ7_RESET, INPUT);
    pinMode(MSGEQ7_STROBE, INPUT);
    pinMode(LED_PIN, INPUT);
    digitalWrite(sp, LOW);
    digitalWrite(pw, LOW);
    digitalWrite(fan, LOW);
    digitalWrite(bt_enable, LOW);
  }
  } else {
    resume();
    checkClipping();
    currentTemp = getTemperature();
    static unsigned long lastRefresh = 0;
    static int lastPos = 0;
    currentPos = encoder.getPosition();
    // Activity detection via position change
    if (currentPos != lastPos) {
      lastActivityTime = millis();
      lastPos = currentPos;
    }
    // Inactivity timeout handling
    if (currentState != STATE_NORMAL && (millis() - lastActivityTime > TIMEOUT_MS)) {
      resetToNormalDisplay();
    }
    ButtonEvent localBtnEvent = NONE;
    if (btnEvent != NONE) {
      noInterrupts();  // Briefly disable interrupts to prevent race conditions
      localBtnEvent = btnEvent;
      btnEvent = NONE;  // Reset global event
      interrupts();
    }
    // --- State Machine ---
    switch (currentState) {
      // --------------------------------------------------
      case STATE_NORMAL:
        if (millis() - lastRefresh > 3500 || refresh) {
          Menu.updateNormalDisplay(volume, currentTemp, selectedInput, eqPreset, isMuted, isClipping);
          lastRefresh = millis();
          refresh = false;
        }
        if (currentPos != volume) {
          // Enforce range directly in encoder position
          volume = constrain(currentPos, 0, 48);
          encoder.setPosition(volume);
          Menu.setVol(volume);
          tda.setVolume(volume);
          refresh = true;
          currentState = STATE_VOLUME;
        } else if (localBtnEvent == SHORT_PRESS) {
          isMuted = !isMuted;
          if (isMuted) digitalWrite(sp, LOW);
          else digitalWrite(sp, HIGH);
          refresh = true;
        } else if (localBtnEvent == LONG_PRESS) {
          selectedMenuItem = 0;
          encoder.setPosition(selectedMenuItem);
          Menu.setItem(0, selectedMenuItem);
          currentState = STATE_MAIN_MENU;
        }
        break;
      // --------------------------------------------------
      case STATE_VOLUME:
        if (currentPos != volume) {
          volume = constrain(currentPos, 0, 48);
          encoder.setPosition(volume);
          Menu.setVol(volume);
          tda.setVolume(volume);
          refresh = true;
        }
        if (localBtnEvent == SHORT_PRESS) {
          isMuted = !isMuted;
          if (isMuted) digitalWrite(sp, LOW);
          else digitalWrite(sp, HIGH);
          refresh = true;
          resetToNormalDisplay();
        }
        break;
      // --------------------------------------------------
      case STATE_MAIN_MENU:
        if (currentPos != selectedMenuItem) {
          selectedMenuItem = currentPos;
          if (selectedMenuItem > 10) selectedMenuItem = 0;
          if (selectedMenuItem < 0) selectedMenuItem = 10;
          encoder.setPosition(selectedMenuItem);
          Menu.setItem(0, selectedMenuItem);
        }
        if (localBtnEvent == SHORT_PRESS) {
          switch (selectedMenuItem) {
            case 0:  // Sub
              encoder.setPosition(eqPresets[eqPreset].sub);
              Menu.setSub(eqPreset, eqPresets[eqPreset].sub);
              currentState = STATE_SET_SUB;
              break;
            case 1:  // Bass
              encoder.setPosition(eqPresets[eqPreset].bass);
              Menu.setBass(eqPreset, eqPresets[eqPreset].bass);
              currentState = STATE_SET_BASS;
              break;
            case 2:  // Mid
              encoder.setPosition(eqPresets[eqPreset].mid);
              Menu.setMid(eqPreset, eqPresets[eqPreset].mid);
              currentState = STATE_SET_MID;
              break;
            case 3:  // Treb
              encoder.setPosition(eqPresets[eqPreset].treb);
              Menu.setTreb(eqPreset, eqPresets[eqPreset].treb);
              currentState = STATE_SET_TREB;
              break;
            case 4:  // EQ Presets
              encoder.setPosition(eqPreset);
              Menu.setItem(2, eqPreset);
              refresh = true;
              currentState = STATE_SET_EQ;
              break;
            case 5:  // Input Gain Selection
              encoder.setPosition(selectedInput);
              Menu.setItem(1, selectedInput);
              refresh = true;
              currentState = STATE_SET_GAIN_SELECT;
              break;
            case 6:  // RGB on/off
              currentState = STATE_SET_RGB_ON;
              break;
            case 7:  // RGB Mode Entry
              encoder.setPosition(selectedRgbMode);
              Menu.setItem(3, selectedRgbMode);
              currentState = STATE_SET_RGB_MODE_SELECT;
              break;
            case 8:  // Brightness
              encoder.setPosition(brightness);
              Menu.setBrightness(brightness);
              currentState = STATE_SET_BRIGHTNESS;
              break;
            case 9:  // Reset defaut presets
              currentState = STATE_SET_DEFAULT_PRESET;
              break;
            case 10:  // Speaker balance
              encoder.setPosition(balance);
              int L = balance * (-1);
              L = constrain(L, 0, 15);
              int R = balance;
              R = constrain(R, 0, 15);
              Menu.setBalance(L, R);
              currentState = STATE_SET_BALANCE;
              break;
          }
        }
        break;
      // --------------------------------------------------
      case STATE_SET_SUB:
        if (currentPos != eqPresets[eqPreset].sub) {
          eqPresets[eqPreset].sub = constrain(currentPos, 0, 23);
          encoder.setPosition(eqPresets[eqPreset].sub);
          if (eqPresets[eqPreset].sub <= 12) filter.setBoost(eqPresets[eqPreset].sub);
          else if (eqPresets[eqPreset].sub > 12) filter.setExtraBass(eqPresets[eqPreset].sub - 13);
          Menu.setSub(eqPreset, eqPresets[eqPreset].sub);
        }
        if (localBtnEvent == SHORT_PRESS) {
          eeprom.put(ADDR_EQ_PRESETS, eqPresets);
          encoder.setPosition(selectedMenuItem);
          Menu.setItem(0, selectedMenuItem);
          currentState = STATE_MAIN_MENU;
        }
        break;
      // --------------------------------------------------
      case STATE_SET_BASS:
        if (currentPos != eqPresets[eqPreset].bass) {
          eqPresets[eqPreset].bass = constrain(currentPos, -7, 7);
          encoder.setPosition(eqPresets[eqPreset].bass);
          Menu.setBass(eqPreset, eqPresets[eqPreset].bass);
          tda.setSnd(eqPresets[eqPreset].bass, 1);
        }
        if (localBtnEvent == SHORT_PRESS) {
          eeprom.put(ADDR_EQ_PRESETS, eqPresets);
          encoder.setPosition(selectedMenuItem);
          Menu.setItem(0, selectedMenuItem);
          currentState = STATE_MAIN_MENU;
        }
        break;
      // --------------------------------------------------
      case STATE_SET_MID:
        if (currentPos != eqPresets[eqPreset].mid) {
          eqPresets[eqPreset].mid = constrain(currentPos, -7, 7);
          encoder.setPosition(eqPresets[eqPreset].mid);
          Menu.setMid(eqPreset, eqPresets[eqPreset].mid);
          tda.setSnd(eqPresets[eqPreset].mid, 2);
        }
        if (localBtnEvent == SHORT_PRESS) {
          eeprom.put(ADDR_EQ_PRESETS, eqPresets);
          encoder.setPosition(selectedMenuItem);
          Menu.setItem(0, selectedMenuItem);
          currentState = STATE_MAIN_MENU;
        }
        break;
      // --------------------------------------------------
      case STATE_SET_TREB:
        if (currentPos != eqPresets[eqPreset].treb) {
          eqPresets[eqPreset].treb = constrain(currentPos, -7, 7);
          encoder.setPosition(eqPresets[eqPreset].treb);
          Menu.setTreb(eqPreset, eqPresets[eqPreset].treb);
          tda.setSnd(eqPresets[eqPreset].treb, 3);
        }
        if (localBtnEvent == SHORT_PRESS) {
          eeprom.put(ADDR_EQ_PRESETS, eqPresets);
          encoder.setPosition(selectedMenuItem);
          Menu.setItem(0, selectedMenuItem);
          currentState = STATE_MAIN_MENU;
        }
        break;
      // --------------------------------------------------
      case STATE_SET_EQ:
        if (currentPos != eqPreset) {
          eqPreset = currentPos;
          if (eqPreset > 5) eqPreset = 0;
          if (eqPreset < 0) eqPreset = 5;
          encoder.setPosition(eqPreset);
          Menu.setItem(2, eqPreset);
          tda.setSnd(eqPresets[eqPreset].bass, 1);  //-7 to +7 , 1 - Bass | 2 - Mids | 3 - Trebble
          tda.setSnd(eqPresets[eqPreset].mid, 2);
          tda.setSnd(eqPresets[eqPreset].treb, 3);
          eeprom.put(ADDR_EQ_PRESET, eqPreset);
        }
        if (localBtnEvent == SHORT_PRESS) resetToNormalDisplay();
        break;
      // --------------------------------------------------
      case STATE_SET_GAIN_SELECT:
        if (currentPos != selectedInput) {
          selectedInput = currentPos;
          if (selectedInput > 3) selectedInput = 0;
          if (selectedInput < 0) selectedInput = 3;
          encoder.setPosition(selectedInput);
          Menu.setItem(1, selectedInput);
          eeprom.put(ADDR_SELECTED_INPUT, selectedInput);
          if (selectedInput == 0) digitalWrite(bt_enable, HIGH);
          else digitalWrite(bt_enable, LOW);
        }
        if (localBtnEvent == SHORT_PRESS) {
          encoder.setPosition(inputGains[selectedInput]);
          Menu.setGain(selectedInput, inputGains[selectedInput]);
          currentState = STATE_SET_GAIN_VALUE;
        }
        break;
      // --------------------------------------------------
      case STATE_SET_GAIN_VALUE:
        if (currentPos != inputGains[selectedInput]) {
          inputGains[selectedInput] = constrain(currentPos, 0, 15);
          encoder.setPosition(inputGains[selectedInput]);
          Menu.setGain(selectedInput, inputGains[selectedInput]);
          tda.setInput(selectedInput + 1);
          tda.inputGain(inputGains[selectedInput]);
        }
        if (localBtnEvent == SHORT_PRESS) resetToNormalDisplay();
        break;
      // --------------------------------------------------
      case STATE_SET_RGB_ON:
        if (localBtnEvent == SHORT_PRESS) {
          rgbOn = !rgbOn;
          eeprom.put(ADDR_RGB_ON, rgbOn);
          if(!rgbOn){
              delay(10);
              analyzer.off();
            }
          resetToNormalDisplay();
        }
        break;
      // --------------------------------------------------
      case STATE_SET_RGB_MODE_SELECT:
        if (currentPos != selectedRgbMode) {
          selectedRgbMode = currentPos;
          if (selectedRgbMode > 5) selectedRgbMode = 0;
          if (selectedRgbMode < 0) selectedRgbMode = 5;
          encoder.setPosition(selectedRgbMode);
          eeprom.put(ADDR_SELECTED_RGB_MODE, selectedRgbMode);
          Menu.setItem(3, selectedRgbMode);
          analyzer.setMode(selectedRgbMode);
          analyzer.setEffect(rgbSettings[selectedRgbMode][0], rgbSettings[selectedRgbMode][1], rgbSettings[selectedRgbMode][2]);
        }
        if (localBtnEvent == SHORT_PRESS) {
          selectedRgbEffect = 0;
          encoder.setPosition(selectedRgbEffect);
          Menu.setItem(4, selectedRgbEffect);  // Open Effects Menu
          currentState = STATE_SET_RGB_EFFECT_SELECT;
        }
        break;
      // --- RGB Effect Selection (3 items: 0=Speed, 1=Color, 2=Mixing) ---
      case STATE_SET_RGB_EFFECT_SELECT:
        if (currentPos != selectedRgbEffect) {
          selectedRgbEffect = currentPos;
          if (selectedRgbEffect > 3) selectedRgbEffect = 0;
          if (selectedRgbEffect < 0) selectedRgbEffect = 3;
          encoder.setPosition(selectedRgbEffect);
          Menu.setItem(4, selectedRgbEffect);
        }
        if (localBtnEvent == SHORT_PRESS) {
          if(selectedRgbEffect != 3){
            encoder.setPosition(rgbSettings[selectedRgbMode][selectedRgbEffect]);
            Menu.setRGBMode(selectedRgbMode, selectedRgbEffect, rgbSettings[selectedRgbMode][selectedRgbEffect]);
            currentState = STATE_SET_RGB_EFFECT_VALUE;
          }else{
            encoder.setPosition(selectedRgbMode);
            Menu.setItem(3, selectedRgbMode);
            currentState = STATE_SET_RGB_MODE_SELECT;
          }
        }
        break;
      // --- Adjust Selected RGB Effect Value ---
      case STATE_SET_RGB_EFFECT_VALUE:
        if (currentPos != rgbSettings[selectedRgbMode][selectedRgbEffect]) {
          if(selectedRgbEffect == 1){
          currentPos = constrain(currentPos, 0, 50);
          }else{
            if(currentPos < 0) currentPos = 50;
            if(currentPos > 50) currentPos = 0;
          }
          rgbSettings[selectedRgbMode][selectedRgbEffect] = currentPos;
          encoder.setPosition(rgbSettings[selectedRgbMode][selectedRgbEffect]);
          Menu.setRGBMode(selectedRgbMode, selectedRgbEffect, rgbSettings[selectedRgbMode][selectedRgbEffect]);
          analyzer.setEffect(rgbSettings[selectedRgbMode][0], rgbSettings[selectedRgbMode][1], rgbSettings[selectedRgbMode][2]);
        }
        if (localBtnEvent == SHORT_PRESS) {
          eeprom.put(ADDR_RGB_SETTINGS, rgbSettings);
          encoder.setPosition(selectedRgbEffect);
          Menu.setItem(4, selectedRgbEffect);  // go back to Effects Menu
          currentState = STATE_SET_RGB_EFFECT_SELECT;
        }
        break;
      // --------------------------------------------------
      case STATE_SET_BRIGHTNESS:
        if (currentPos != brightness) {
          brightness = constrain(currentPos, 1, 25);
          encoder.setPosition(brightness);
          Menu.setBrightness(brightness);
          updateBrightness = true;
        }
        if (localBtnEvent == SHORT_PRESS) resetToNormalDisplay();
        break;
      // --------------------------------------------------
      case STATE_SET_DEFAULT_PRESET:
        if (localBtnEvent == SHORT_PRESS) {
          loadDefaultEQPresets();
          resetToNormalDisplay();
        }
        break;
      // --------------------------------------------------
      case STATE_SET_BALANCE:
        if (currentPos != balance) {
          balance = constrain(currentPos, -15, 15);
          encoder.setPosition(balance);
          int L = balance * (-1);
          L = constrain(L, 0, 15);
          int R = balance;
          R = constrain(R, 0, 15);
          tda.spkAtt(L, R);
          Menu.setBalance(L, R);
        }
        if (localBtnEvent == SHORT_PRESS) resetToNormalDisplay();
        break;
    }
  }
}

void checkPosition() {
  encoder.tick();
}

void resume() {
  if (last_standby) {
    last_standby = false;
    refresh = true;
    digitalWrite(pw, HIGH);
    delay(750);
    Menu.begin();
    filter.begin();
/*    sensors.begin();         // for ds18b20
    sensors.setWaitForConversion(false);  */  
    analyzer.begin();
    encoder.setPosition(volume);
    // Read all settings from EEPROM at startup
    eeprom.get(ADDR_EQ_PRESETS, eqPresets);
    eeprom.get(ADDR_EQ_PRESET, eqPreset);
    eeprom.get(ADDR_SELECTED_INPUT, selectedInput);
    eeprom.get(ADDR_INPUT_GAINS, inputGains);
    eeprom.get(ADDR_RGB_ON, rgbOn);
    eeprom.get(ADDR_BRIGHTNESS, brightness);
    eeprom.get(ADDR_RGB_SETTINGS, rgbSettings);
    eeprom.get(ADDR_SELECTED_RGB_MODE, selectedRgbMode);
    eeprom.get(ADDR_BALANCE, balance);
    analyzer.setBrightness(brightness);
    analyzer.setMode(selectedRgbMode);
    analyzer.setEffect(rgbSettings[selectedRgbMode][0], rgbSettings[selectedRgbMode][1], rgbSettings[selectedRgbMode][2]);  // Color, Speed, Mixing parameters
    tda.setInput(selectedInput + 1);
    tda.inputGain(inputGains[selectedInput]);
    int L = balance * (-1);
    L = constrain(L, 0, 15);
    int R = balance;
    R = constrain(R, 0, 15);
    tda.spkAtt(L, R);
    setTone(eqPreset);
    tda.setVolume(volume);
    if (selectedInput == 0) digitalWrite(bt_enable, HIGH);
    delay(650);
    startLEDs = true;
    digitalWrite(sp, HIGH);
  }
}

void checkClipping() {
  int v = analogRead(cl);
  if (v > 2700) isClipping = true;
  if (v < 1500) isClipping = false;
  if (v > 3225) {
    digitalWrite(sp, LOW);
    isMuted = true;
    refresh = true;
  }
}

void read_buttons() {
  static unsigned long lastDebounceTime = 0;
  static int lastRawButton = 0;
  static int currentButton = 0;
  int rawVal = analogRead(buttonPin);
  int detectedButton = getButtonID(rawVal);
  // Reset timer if the physical signal changes (due to press, release, or bounce)
  if (detectedButton != lastRawButton) {
    lastDebounceTime = millis();
    lastRawButton = detectedButton;
  }
  // Process state change only after the signal stays stable for 50ms
  if ((millis() - lastDebounceTime) > 50) {
    if (detectedButton != currentButton) {
      currentButton = detectedButton;
      // Trigger action ONCE on initial press down (transition from 0 to a button ID)
      if (currentButton != 0) {
        switch (currentButton) {
          case 1:
            standby = !standby;
//            Serial.println("button 1");
            break;
          case 2:
            if (!standby) {
              selectedInput++;
              if (selectedInput > 3) selectedInput = 0;
              if (selectedInput == 0) digitalWrite(bt_enable, HIGH);
              else digitalWrite(bt_enable, LOW);
              tda.setInput(selectedInput + 1);
              tda.inputGain(inputGains[selectedInput]);
              eeprom.put(ADDR_SELECTED_INPUT, selectedInput);
              refresh = true;
//              Serial.println("button 2");
            }
            break;
          case 3:
            if (!standby) {
              eqPreset++;
              if (eqPreset > 5) eqPreset = 0;
              setTone(eqPreset);
              eeprom.put(ADDR_EQ_PRESET, eqPreset);
              refresh = true;
//              Serial.println("button 3");
            }
            break;
          case 4:
            if (!standby) {
              selectedRgbMode++;
              if (selectedRgbMode > 5) selectedRgbMode = 0;
              eeprom.put(ADDR_SELECTED_RGB_MODE, selectedRgbMode);
              analyzer.setMode(selectedRgbMode);
              analyzer.setEffect(rgbSettings[selectedRgbMode][0], rgbSettings[selectedRgbMode][1], rgbSettings[selectedRgbMode][2]);
//              Serial.println("button 4");
            }
            break;
        }
      }
    }
  }
}
int getButtonID(int val) {
  if (val < 100) return 1;
  if (val > 626 && val < 850) return 2;
  if (val > 1176 && val < 1591) return 3;
  if (val > 1737 && val < 2358) return 4;
  return 0;  // Idle state / no button pressed (val > 3000)
}
//------Reading the encoder button
void ISR_button() {
  lastActivityTime = millis();  // Track activity
  static unsigned long pressStartTime = 0;
  bool pinState = digitalRead(encButtonPin);
  if (pinState == LOW) {
    // Button pressed: Record start time
    pressStartTime = millis();
  } else {
    // Button released: Measure duration
    unsigned long duration = millis() - pressStartTime;
    // Ignore noise / debounce (< 50ms)
    if (duration >= 50 && duration < 500) {
      btnEvent = SHORT_PRESS;
    } else if (duration >= 500) {
      btnEvent = LONG_PRESS;
    }
  }
}

void read_ir() {
  if (IrReceiver.decode()) {
    //Serial.println(IrReceiver.decodedIRData.decodedRawData, HEX);
    uint16_t command = IrReceiver.decodedIRData.decodedRawData;
    unsigned long now = millis();
    static uint32_t lastCommand = 0;
    static unsigned long firstPressTime = 0;
    static unsigned long lastStepTime = 0;
    static unsigned long lastPowerToggle = 0;
    bool isNewPress = (command != lastCommand) || ((now - lastStepTime) > 400);
    if (isNewPress) {
      lastCommand = command;
      firstPressTime = now;
      lastStepTime = now;
    }
    lastActivityTime = now;
    // Helper boolean to handle short press vs continuous hold timing
    bool allowStep = false;
    if (isNewPress) {
      allowStep = true;  // Immediate execution on initial click
    } else if (now - firstPressTime >= 350) {
      if (now - lastStepTime >= 50) { // Enforce exactly 50ms repeat
        allowStep = true;
        lastStepTime = now; // Only update when a step is actually allowed
      }
    }
    if (isNewPress && command == power && (now - lastPowerToggle > 2200)) {
      standby = !standby;  // Power button
      lastPowerToggle = now;
//      Serial.println("button power");
    }
    if (!standby) {
      switch (command) {
        case sleep:
          if (isNewPress) {
            selectedInput = 0;  // Bluetooth button
            digitalWrite(bt_enable, HIGH);
            tda.setInput(selectedInput + 1);
            tda.inputGain(inputGains[selectedInput]);
            eeprom.put(ADDR_SELECTED_INPUT, selectedInput);
            refresh = true;
          }
          break;
        case mute:
          if (isNewPress) {
            isMuted = !isMuted;  // Mute button
            if (isMuted) digitalWrite(sp, LOW);
            else digitalWrite(sp, HIGH);
            refresh = true;
          }
          break;
        case radio:
          if (isNewPress) {
            selectedInput = 3;  // USB button
            digitalWrite(bt_enable, LOW);
            tda.setInput(selectedInput + 1);
            tda.inputGain(inputGains[selectedInput]);
            eeprom.put(ADDR_SELECTED_INPUT, selectedInput);
            refresh = true;
          }
          break;
        case cd:
          if (isNewPress) {
            selectedInput = 2;  // RCA button
            digitalWrite(bt_enable, LOW);
            tda.setInput(selectedInput + 1);
            tda.inputGain(inputGains[selectedInput]);
            eeprom.put(ADDR_SELECTED_INPUT, selectedInput);
            refresh = true;
          }
          break;
        case aux:
          if (isNewPress) {
            selectedInput = 1;  // AUX button
            digitalWrite(bt_enable, LOW);
            tda.setInput(selectedInput + 1);
            tda.inputGain(inputGains[selectedInput]);
            eeprom.put(ADDR_SELECTED_INPUT, selectedInput);
            refresh = true;
          }
          break;
        case vol_up:
          if (allowStep) {
            volume = constrain(volume + 1, 0, 48);
            encoder.setPosition(volume);
            Menu.setVol(volume);
            tda.setVolume(volume);
            refresh = true;
            currentState = STATE_VOLUME;  // Volume up
          }
          break;
        case vol_down:
          if (allowStep) {
            volume = constrain(volume - 1, 0, 48);
            encoder.setPosition(volume);
            Menu.setVol(volume);
            tda.setVolume(volume);
            refresh = true;
            currentState = STATE_VOLUME;  // Volume down
          }
          break;
        case pr1:  // Preset 1
          if (isNewPress) setTone(eqPreset = 0);
          break;
        case pr2:  // Preset 2
          if (isNewPress) setTone(eqPreset = 1);
          break;
        case pr3:  // Preset 3
          if (isNewPress) setTone(eqPreset = 2);
          break;
        case pr4:  // Preset 4
          if (isNewPress) setTone(eqPreset = 3);
          break;
        case pr5:  // Preset 5
          if (isNewPress) setTone(eqPreset = 4);
          break;
        case pr6:  // Preset 6
          if (isNewPress) setTone(eqPreset = 5);
          break;
        case first:
          encoder.setPosition(eqPresets[eqPreset].sub);
          Menu.setSub(eqPreset, eqPresets[eqPreset].sub);
          currentState = STATE_SET_SUB;  // set sub
          break;
        case last:
          encoder.setPosition(eqPresets[eqPreset].bass);
          Menu.setBass(eqPreset, eqPresets[eqPreset].bass);
          currentState = STATE_SET_BASS;  // set bass
          break;
        case playPause:
          encoder.setPosition(eqPresets[eqPreset].mid);
          Menu.setMid(eqPreset, eqPresets[eqPreset].mid);
          currentState = STATE_SET_MID;  // set mid
          break;
        case playStop:
          encoder.setPosition(eqPresets[eqPreset].treb);
          Menu.setTreb(eqPreset, eqPresets[eqPreset].treb);
          currentState = STATE_SET_TREB;  // set treb
          break;
        case previous:
          if (isNewPress) {
            rgbOn = !rgbOn;
            eeprom.put(ADDR_RGB_ON, rgbOn);  // Power RGB
            if(!rgbOn){
              delay(10);
              analyzer.off();
            }
          }
          break;
        case next:
          encoder.setPosition(brightness);
          Menu.setBrightness(brightness);
          currentState = STATE_SET_BRIGHTNESS;
          break;
        case minus:
          if (allowStep && currentState != STATE_NORMAL) encoder.setPosition(encoder.getPosition() - 1);  // Minus
          break;
        case plus:
          if (allowStep && currentState != STATE_NORMAL) encoder.setPosition(encoder.getPosition() + 1);  // Plus
          break;
        case playMode:
          if (isNewPress) {  // Play mode
            encoder.setPosition(selectedRgbMode + 1);
            currentState = STATE_SET_RGB_MODE_SELECT;
          }
          break;
        case alarm1:
          selectedRgbEffect = 0;  // Set RGB color
          encoder.setPosition(rgbSettings[selectedRgbMode][selectedRgbEffect]);
          Menu.setRGBMode(selectedRgbMode, selectedRgbEffect, rgbSettings[selectedRgbMode][selectedRgbEffect]);
          currentState = STATE_SET_RGB_EFFECT_VALUE;
          break;
        case alarm2:
          selectedRgbEffect = 2;  // Set RGB mixing
          encoder.setPosition(rgbSettings[selectedRgbMode][selectedRgbEffect]);
          Menu.setRGBMode(selectedRgbMode, selectedRgbEffect, rgbSettings[selectedRgbMode][selectedRgbEffect]);
          currentState = STATE_SET_RGB_EFFECT_VALUE;
          break;
        case alarmSetup:
          selectedRgbEffect = 1;  // Set RGB speed
          encoder.setPosition(rgbSettings[selectedRgbMode][selectedRgbEffect]);
          Menu.setRGBMode(selectedRgbMode, selectedRgbEffect, rgbSettings[selectedRgbMode][selectedRgbEffect]);
          currentState = STATE_SET_RGB_EFFECT_VALUE;
          break;
      }
    }
    IrReceiver.resume();
  }
}

void setTone(uint8_t prst) {
  eeprom.put(ADDR_EQ_PRESET, prst);
  tda.setSnd(eqPresets[prst].bass, 1);  //-7 to +7 , 1 - Bass | 2 - Mids | 3 - Trebble
  tda.setSnd(eqPresets[prst].mid, 2);
  tda.setSnd(eqPresets[prst].treb, 3);
  if (eqPresets[prst].sub <= 12) filter.setBoost(eqPresets[prst].sub);
  else if (eqPresets[prst].sub > 12) filter.setExtraBass(eqPresets[prst].sub - 13);
  refresh = true;
}

int getTemperature() {                               // MCP9701A  analog sensor
  static int temperature = 0;
  static unsigned long lastMeasurement = 0;
  const unsigned long measurementInterval = 4000; // 4 seconds (ms)
  const float V_REF = 3.3;
  const float ADC_MAX = 4095.0;
  const float V_ZERO_C = 0.400;    // 400 mV at 0°C
  const float TEMP_COEFF = 0.0195; // 19.5 mV/°C
  unsigned long noW = millis();
  // 1. Read and convert temperature every 4 seconds
  if (noW - lastMeasurement >= measurementInterval) {
    lastMeasurement = noW;
    int rawAdc = analogRead(SENSOR_PIN);
    // Guard against dead shorts to GND (0) or 3V3 (4095)
    if (rawAdc > 0 && rawAdc < 4095) {
      float voltage = (rawAdc / ADC_MAX) * V_REF;
      float tem = (voltage - V_ZERO_C) / TEMP_COEFF;
      temperature = round(tem);
    }
  }
  // 2. Fan & mute control
  if (temperature > 60) digitalWrite(fan, HIGH);
  if (temperature < 50) digitalWrite(fan, LOW);
  if (temperature > 75) {
    digitalWrite(sp, LOW);
    isMuted = true;
  }

  return temperature;
}

/*
int getTemperature() {                                // DS18b20 digital sensor
  static int temperature = 0;
  static bool conversionRunning = false;
  static unsigned long conversionStart = 0;
  static unsigned long lastMeasurement = 0;
  const unsigned long measurementInterval = 3000;  // ms
  const unsigned long conversionTime = 750;        // ms @ 12-bit
  unsigned long now = millis(); // 1. Start measure
  if (!conversionRunning && now - lastMeasurement >= measurementInterval) {
    lastMeasurement = now;
    if (sensors.getDeviceCount() > 0) {
      sensors.requestTemperatures();
      conversionStart = now;
      conversionRunning = true;
    }
  }  // 2. Check if finished
  if (conversionRunning && now - conversionStart >= conversionTime) {
    float tem = sensors.getTempCByIndex(0);
    conversionRunning = false;
    // Check if sensor exists
    if (tem != DEVICE_DISCONNECTED_C) {
      temperature = round(tem);
    }
  }  // 3. Fan control
  if (temperature > 60) digitalWrite(fan, HIGH);
  if (temperature < 50) digitalWrite(fan, LOW);
  if (temperature > 75) isMuted = true;
  return temperature;
} */

void loadDefaultEQPresets() {
  eqPresets[0] = {
    8,    // Sub   = +8 dB       1 - Loudness
    3,    // Bass  = +6 dB       Full sound at lower listening volumes
   -1,    // Mid   = -2 dB
    2     // Treb  = +4 dB
  };
  eqPresets[1] = {
    12,   // Sub   = +12 dB       2 - Depth
    5,    // Bass  = +10 dB       Emphasized low frequencies for a deeper, fuller sound
   -1,    // Mid   = -2 dB
    1     // Treb  = +2 dB
  };
  eqPresets[2] = {
    5,    // Sub   = +5 dB       3 - Punchy
    4,    // Bass  = +8 dB       Strong kick and bass with slightly enhanced highs
    1,    // Mid   = +2 dB
    3     // Treb  = +6 dB
  };
  eqPresets[3] = {
    5,    // Sub   = +5 dB        4 - Vivid
    2,    // Bass  = +4 dB        Brighter and more detailed sound
    0,    // Mid   = 0 dB
    4     // Treb  = +8 dB
  };
  eqPresets[4] = {
    8,    // Sub   = +8 dB        5 - Movie
    1,    // Bass  = +2 dB        Deep impact and clear dialogue
    3,    // Mid   = +6 dB
    4     // Treb  = +8 dB
  };
  eqPresets[5] = {
    0,    // Sub   = 0 dB       6 - Natural
    0,    // Bass  = 0 dB       Neutral reference sound
    0,    // Mid   = 0 dB
    0     // Treb  = 0 dB
  };
}

void setup1() {   // CORE 1
}

void loop1() {    // CORE 1
  if(startLEDs){
    if(rgbOn) analyzer.update();
    if(updateBrightness){
      analyzer.setBrightness(brightness);
      updateBrightness = false;
    }
  }
}