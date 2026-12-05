// Settings for the car's own Wi-Fi network.
// This is the EXAMPLE. Copy it to wifi_settings.h (same folder) and put your own password there.
// wifi_settings.h is private: git ignores it, so your password is never published.
#pragma once

#define WIFI_SSID "miniAuto"
#define WIFI_PASSWORD "CHANGE-ME"  // 8 to 63 characters of your own; while it says CHANGE-ME the Wi-Fi stays off
#define WIFI_CHANNEL 6

// Highest values the phone page may ask the car for (percent of full power).
// Children are around the car: keep these low. Self-driving itself uses 35.
#define MAX_SPEED 40
#define MAX_TURN 40

// How many phones may join the car's Wi-Fi at once (1 to 4). Only one can drive at a time,
// and the red STOP works from any of them.
#define MAX_PHONES 4
