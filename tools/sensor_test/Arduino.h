#pragma once
#include <string>
#include <cstdint>
#include <cstdio>
#include <cmath>
#define RTC_DATA_ATTR
#define OUTPUT 1
#define HIGH 1
#define LOW 0
struct String:std::string{String(){} String(const char*s):std::string(s){} String(const std::string&s):std::string(s){}};
inline String operator+(const String&a,const char*b){return String((const std::string&)a+b);}
struct SerialT{void println(const String&s){printf("    %s\n",s.c_str());}};
extern SerialT Serial; extern int now,kind,ready,addr,powered,fail; // the bus: kind 0 none,1 bme280,2 bme680,3 sht,4 bmp280
inline void delay(int ms){now+=ms;} inline void pinMode(int,int){} inline void digitalWrite(int,int v){powered=v;}
inline bool there(int a){return powered&&now>=ready&&(kind==3?a==0x44:kind?a==addr:false);}
