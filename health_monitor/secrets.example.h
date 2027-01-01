// Copy this file to secrets.h and fill in your own values.
// secrets.h is in .gitignore, so it will not be uploaded to GitHub.
#ifndef SECRETS_H
#define SECRETS_H

#define WIFI_SSID     "your-wifi-name"       // 2.4 GHz network
#define WIFI_PASSWORD "your-wifi-password"

// From the "VitaCare Monitor" device in Blynk
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "VitaCare Monitor"
#define BLYNK_AUTH_TOKEN    "monitor-device-token"

// Token of the "VitaCare Robot" device, used to forward button presses
#define ROBOT_AUTH_TOKEN    "robot-device-token"

// If the API says "Invalid token", use your region's server. It is shown at
// the bottom right of Blynk.Console, for example "blr1.blynk.cloud".
#define BLYNK_API_HOST      "blynk.cloud"

#endif
