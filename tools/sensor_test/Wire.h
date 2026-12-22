#pragma once
#include "Arduino.h"
struct TwoWire{int a=0;TwoWire(int){}void begin(int,int,int){}void end(){}void beginTransmission(int x){a=x;}void write(int){}int endTransmission(){return there(a)?0:2;}int requestFrom(uint8_t x,uint8_t){return there(x);}int read(){return kind==1?0x60:kind==2?0x61:0x58;}};
