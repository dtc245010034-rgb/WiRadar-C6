// Minimal host stand-ins so firmware/WiRadar_C6/csi_core.h compiles and runs on a PC (tests/eval_dataset.cpp).
// Only what csi_core.h uses. Time is driven by the test through g_now_ms.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern uint32_t g_now_ms;
static inline uint32_t millis() { return g_now_ms; }
#define constrain(a, lo, hi) ((a) < (lo) ? (lo) : ((a) > (hi) ? (hi) : (a)))
using std::max;
using std::min;

typedef void *SemaphoreHandle_t;
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
static inline int xSemaphoreTake(SemaphoreHandle_t, int) { return 1; }
static inline void xSemaphoreGive(SemaphoreHandle_t) {}

struct SerialStub {
  void print(const char *) {}
  void write(const uint8_t *, size_t) {}
};
extern SerialStub Serial;
