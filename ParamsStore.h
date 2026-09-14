#pragma once
#include <stdint.h>

// Persisted parameters structure (single authoritative definition)
struct PersistedParams {
  float kp;
  float ki;
  float kd;
  float off;
  int lastOut;
};

// Boot-state persistence: last mode + speed, kept in sync with the remote.
// Both are stored under lightweight keys in the same "botcfg" namespace.
// Returns true if both values were found (mode 0..MODE_COUNT-1, speed 0..65535).
bool loadBootState(uint8_t &mode, uint16_t &speed);
bool saveBootState(uint8_t mode, uint16_t speed);

// Persistence API used by AutoControl and ModeManager
// Returns true if params were found and loaded into out.
bool paramsLoad(PersistedParams &out);

// Synchronous save (blocking) — use for explicit user actions that must persist immediately.
bool paramsSaveSync(const PersistedParams &p);

// Asynchronous save (non-blocking) — enqueues a save request processed by a background task.
// Returns true if the request was accepted into the queue.
bool paramsSaveAsync(const PersistedParams &p);

// Backwards-compatible alias: paramsSave -> synchronous save
inline bool paramsSave(const PersistedParams &p) { return paramsSaveSync(p); }
