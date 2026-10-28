#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define PSTR(x) x
#define PROGMEM
#define strcpy_P strcpy
#define snprintf_P snprintf
inline void yield(){}
class Print {public:virtual ~Print()=default;virtual size_t write(uint8_t){return 1;}template<class...T>void printf_P(const char*,T...){};void flush(){}};
inline Print Serial;
