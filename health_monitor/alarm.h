// Decides when a bad reading should become an alert.
#ifndef ALARM_H
#define ALARM_H

// A reading must stay bad for holdMs before an alert is due. After one is
// sent, the same alert waits cooldownMs before it can be sent again.
class Alarm {
 public:
  Alarm(unsigned long holdMs, unsigned long cooldownMs)
      : hold(holdMs), cooldown(cooldownMs) {}

  bool due(bool bad, unsigned long now) {
    if (!bad) {
      timing = false;
      return false;
    }
    if (!timing) {
      timing = true;
      badSince = now;
    }
    if (now - badSince < hold) return false;
    return !sentBefore || now - lastSent >= cooldown;
  }

  // Call only after the alert really went out, so a lost connection
  // delays the alert and does not cancel it.
  void markSent(unsigned long now) {
    sentBefore = true;
    lastSent = now;
  }

 private:
  unsigned long hold;
  unsigned long cooldown;
  unsigned long badSince = 0;
  unsigned long lastSent = 0;
  bool timing = false;
  bool sentBefore = false;
};

#endif
