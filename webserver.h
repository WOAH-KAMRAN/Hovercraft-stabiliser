#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include "control.h"

#define WIFI_SSID     "Hovercraft"
#define WIFI_PASS     "hover123"
#define LOG_BUFFER_SIZE 64

bool webserverInit(const Settings& settings);
void webserverLoop();
void webserverBroadcastTelemetry(const Telemetry& tel);
void webserverUpdateSettings(const Settings& settings);
void webserverLog(const char* fmt, ...);
