// Wi-Fi watchdog: no link to the access point for 20 min -> the radio is restarted (off, sleep, wake,
// station, begin), again every 20 min while there is still no link. The socket itself does not
// reboot: relays, thermostat and schedules keep working offline. After the link is back the
// socket logs how long it was away and how many restarts it took.
#pragma once
#ifdef ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <stdio.h>

class DWifiWatch {
 public:
  static constexpr uint32_t kRestartMs = 20UL * 60 * 1000;

  // busy = the settings portal owns the radio now: do not touch it.
  void loop(uint32_t now, bool busy) {
    if (WiFi.status() == WL_CONNECTED) {
      if (lost_ && restarts_) snprintf(note_, sizeof note_, "N:wifi back after %lus, radio restarts %u",
                                       (unsigned long)((now - lostAt_) / 1000), restarts_);
      lost_ = false;
      restarts_ = 0;
      return;
    }
    if (!lost_) {
      lost_ = true;
      lostAt_ = lastTry_ = now;
      return;
    }
    if (busy || now - lastTry_ < kRestartMs) return;
    lastTry_ = now;
    restarts_++;
    restart();
  }

  // The note after a link that came back with radio restarts, once; nullptr = nothing to say.
  const char* note() {
    if (!note_[0]) return nullptr;
    static char out[sizeof note_];
    memcpy(out, note_, sizeof out);
    note_[0] = 0;
    return out;
  }

 private:
  // The network saved in the chip is read first and given to begin() again: nothing is written to
  // the flash (persistent off), and WiFi.disconnect() is not used, it clears the current network.
  static void restart() {
#ifdef ESP8266
    station_config c{};
    wifi_station_get_config_default(&c);
    char ssid[sizeof c.ssid + 1] = {}, pass[sizeof c.password + 1] = {};
    memcpy(ssid, c.ssid, sizeof c.ssid);
    memcpy(pass, c.password, sizeof c.password);
    WiFi.persistent(false);
    WiFi.mode(WIFI_OFF);
    WiFi.forceSleepBegin();
    delay(100);
    WiFi.forceSleepWake();
    delay(100);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    if (ssid[0]) WiFi.begin(ssid, pass);
    else WiFi.begin();
    WiFi.persistent(true);
#else
    WiFi.mode(WIFI_OFF);
    delay(200);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin();  // ESP32 keeps the network in NVS
#endif
  }

  bool lost_ = false;
  uint32_t lostAt_ = 0, lastTry_ = 0;
  uint16_t restarts_ = 0;
  char note_[64] = "";
};
