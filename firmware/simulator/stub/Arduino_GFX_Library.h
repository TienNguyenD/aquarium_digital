#pragma once
#include <cstdint>
#include <cstdio>
#include <unistd.h>
#include <stdio.h>
#include <strings.h>
#include <time.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <string>
#include <algorithm>
#include <vector>
#include <functional>
#include <memory>
#define GFX_NOT_DEFINED -1
#define OUTPUT 1
#define INPUT_PULLUP 5
#define LOW 0
#define HIGH 1
void pinMode(int,int);void digitalWrite(int,int);int digitalRead(int);uint32_t millis();void delay(int);uint32_t esp_random();
struct Arduino_DataBus{};struct Arduino_ESP32SPI:Arduino_DataBus{Arduino_ESP32SPI(int8_t,int8_t,int8_t,int8_t,int8_t){}};
struct Arduino_GFX{bool begin(int32_t);void setRotation(uint8_t);void fillScreen(uint16_t);void draw16bitRGBBitmap(int16_t,int16_t,uint16_t*,int16_t,int16_t);};
struct Arduino_ST7789:Arduino_GFX{Arduino_ST7789(Arduino_DataBus*,int8_t,uint8_t,bool,int16_t,int16_t,uint8_t,uint8_t,uint8_t,uint8_t){}};
struct SerialT{void begin(int);void println(const char*);int printf(const char*,...)__attribute__((format(printf,2,3)));};extern SerialT Serial;
struct ESPT{uint32_t getFreeHeap();};extern ESPT ESP;
