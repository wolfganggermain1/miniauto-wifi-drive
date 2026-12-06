#pragma once
#include <Arduino.h>
class SoftwareSerial { public: SoftwareSerial(int,int){} void begin(long){} int available(){return 0;} int read(){return -1;} size_t write(uint8_t){return 1;} };
