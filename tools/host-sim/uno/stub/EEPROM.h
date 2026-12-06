#pragma once
#include <Arduino.h>
struct EEPROMT { uint8_t m[16]={0}; uint8_t read(int i){return m[i];} void update(int i,uint8_t v){m[i]=v;} };
extern EEPROMT EEPROM;
