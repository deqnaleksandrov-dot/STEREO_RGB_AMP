#ifndef MENU_H
#define MENU_H

#include <Arduino.h>
#include <U8g2lib.h>

class MenuClass {
public:
    MenuClass();
    void begin();
    void setItem(int current_screen, int item_selected);
    void setSub(int item, int value);
    void setBass(int item, int value);
    void setMid(int item, int value);
    void setTreb(int item, int value);
    void setGain(int item, int value);
    void setVol(int value);
    void setBalance(int l, int r);
    void setBrightness(int value);
    void setRGBMode(int currentMode, int variable, int value);
    void updateNormalDisplay(int vol, int temp, int input, int preset, bool mute, bool clipping);
private:
  void showGraph(int progress, int disp);
};
extern MenuClass Menu;

#endif