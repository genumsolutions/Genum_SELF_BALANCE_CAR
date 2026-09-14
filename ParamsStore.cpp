#include "ParamsStore.h"
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <stdlib.h>
#include <string.h>
#include <Arduino.h>

static const char *PREF_NS = "botcfg";
static const char *KEY_INIT = "init";
static const char *KEY_KP   = "kp";
static const char *KEY_KI   = "ki";
static const char *KEY_KD   = "kd";
static const char *KEY_OFF  = "off";
static const char *KEY_OUT  = "out";
static const char *KEY_MODE = "mode";
static const char *KEY_SPD  = "spd";

// Queue and task for async persistence
static QueueHandle_t g_persistQueue = nullptr;
static TaskHandle_t g_persistTaskHandle = nullptr;
static const size_t PERSIST_QUEUE_LEN = 8;
static const char *PERSIST_TASK_NAME = "persist_task";
// Stack depth passed directly to FreeRTOS API. 4096 is a safe default on ESP32.
static const uint32_t PERSIST_TASK_STACK = 4096;
// Raised priority slightly to avoid starvation
static const UBaseType_t PERSIST_TASK_PRIO = 3;

// Perform the actual Preferences write. Keep this synchronous and short.
static bool doPreferencesSave(const PersistedParams &p) {
  Preferences prefs;
  if (!prefs.begin(PREF_NS, false)) return false;
  prefs.putFloat(KEY_KP, p.kp);
  prefs.putFloat(KEY_KI, p.ki);
  prefs.putFloat(KEY_KD, p.kd);
  prefs.putFloat(KEY_OFF, p.off);
  prefs.putInt(KEY_OUT, p.lastOut);
  prefs.putBool(KEY_INIT, true);
  prefs.end();
  Serial.printf("[PARAMS] Saved Kp=%.2f Ki=%.2f Kd=%.2f Off=%.2f Out=%d\n",
                p.kp, p.ki, p.kd, p.off, p.lastOut);
  return true;
}

// Background task that consumes queued persist requests.
// The queue holds PersistedParams values directly (no heap allocation).
static void persistTask(void* arg) {
  (void)arg;
  if (!g_persistQueue) {
    vTaskDelete(nullptr);
    return;
  }

  for (;;) {
    PersistedParams item;
    if (xQueueReceive(g_persistQueue, &item, portMAX_DELAY) == pdTRUE) {
      // Save synchronously; keep operation short
      doPreferencesSave(item);
    }
  }
}

// Ensure the queue and background task exist. Safe to call multiple times.
static void ensurePersistTask() {
  if (g_persistQueue && g_persistTaskHandle) return;

  if (!g_persistQueue) {
    // Queue holds PersistedParams by value to avoid malloc/free
    g_persistQueue = xQueueCreate(PERSIST_QUEUE_LEN, sizeof(PersistedParams));
    if (!g_persistQueue) {
      Serial.println("[PARAMS] Failed to create persist queue");
      return;
    }
  }

  if (!g_persistTaskHandle) {
    BaseType_t res = xTaskCreatePinnedToCore(
      persistTask,
      PERSIST_TASK_NAME,
      static_cast<uint32_t>(PERSIST_TASK_STACK),
      nullptr,
      PERSIST_TASK_PRIO,
      &g_persistTaskHandle,
      tskNO_AFFINITY
    );
    if (res != pdPASS) {
      Serial.println("[PARAMS] Failed to create persist task");
      if (g_persistQueue) { vQueueDelete(g_persistQueue); g_persistQueue = nullptr; }
      g_persistTaskHandle = nullptr;
    }
  }
}

bool paramsLoad(PersistedParams &out) {
  Preferences prefs;
  if (!prefs.begin(PREF_NS, true)) return false;
  bool initialized = prefs.getBool(KEY_INIT, false);
  if (!initialized) { prefs.end(); return false; }
  out.kp = prefs.getFloat(KEY_KP, 0.0f);
  out.ki = prefs.getFloat(KEY_KI, 0.0f);
  out.kd = prefs.getFloat(KEY_KD, 0.0f);
  out.off = prefs.getFloat(KEY_OFF, 0.0f);
  out.lastOut = prefs.getInt(KEY_OUT, -1);
  prefs.end();
  Serial.printf("[PARAMS] Loaded Kp=%.2f Ki=%.2f Kd=%.2f Off=%.2f Out=%d\n",
                out.kp, out.ki, out.kd, out.off, out.lastOut);
  return true;
}

bool loadBootState(uint8_t &mode, uint16_t &speed) {
  Preferences prefs;
  if (!prefs.begin(PREF_NS, true)) return false;
  mode = prefs.getUChar(KEY_MODE, 0xFF);
  speed = prefs.getUShort(KEY_SPD, 0xFFFF);
  prefs.end();
  if (mode == 0xFF || speed == 0xFFFF) return false;
  Serial.printf("[BOOT] Loaded mode=%u speed=%u\n", (unsigned)mode, (unsigned)speed);
  return true;
}

bool saveBootState(uint8_t mode, uint16_t speed) {
  Preferences prefs;
  if (!prefs.begin(PREF_NS, false)) return false;
  prefs.putUChar(KEY_MODE, mode);
  prefs.putUShort(KEY_SPD, speed);
  prefs.end();
  return true;
}

bool paramsSaveSync(const PersistedParams &p) {
  return doPreferencesSave(p);
}bool paramsSaveAsync(const PersistedParams &p) {
  ensurePersistTask();
  if (!g_persistQueue) return false;

  // Try to enqueue without blocking. If queue is full, drop the oldest entry and enqueue.
  BaseType_t res = xQueueSend(g_persistQueue, &p, 0);
  if (res == pdTRUE) return true;

  // Queue full: remove one item to make room
  PersistedParams dropped;
  if (xQueueReceive(g_persistQueue, &dropped, 0) == pdTRUE) {
    Serial.printf("[PARAMS] Persist queue full, dropped oldest entry Kp=%.2f Ki=%.2f Kd=%.2f Off=%.2f Out=%d\n",
                  dropped.kp, dropped.ki, dropped.kd, dropped.off, dropped.lastOut);
  }

  // Try again to enqueue
  res = xQueueSend(g_persistQueue, &p, 0);
  if (res == pdTRUE) return true;

  // If still failing, return false
  return false;
}
