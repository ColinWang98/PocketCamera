#pragma once
#include <cstddef>
#include <cstdint>
class Print {
public:
  virtual ~Print()=default;
  virtual size_t write(uint8_t)=0;
};
uint32_t millis();
void delay(unsigned long ms);
