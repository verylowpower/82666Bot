#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WiFiMulti.h>
#include <WakeOnLan.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <ESP8266Ping.h> 
#include "privateconfig.h"

// Wi-Fi và WOL
ESP8266WiFiMulti wifiMulti;
WiFiUDP UDP;
WakeOnLan WOL(UDP);

// Telegram Bot
WiFiClientSecure secured_client;
UniversalTelegramBot bot(botToken, secured_client);

unsigned long lastCheckTime = 0;
const unsigned long botPollingInterval = 2000;

bool broadcastAddrSet = false;

bool update_wifi_status() {
  if (wifiMulti.run() == WL_CONNECTED) {
    if (broadcastAddrSet) return true;

    IPAddress broadcastAddr = WOL.calculateBroadcastAddress(WiFi.localIP(), WiFi.subnetMask());
    Serial.print("[WIFI] Broadcast address set to ");
    broadcastAddr.printTo(Serial);
    Serial.println();
    broadcastAddrSet = true;
    Serial.println("[WIFI] Wi-Fi connected.");
    return true;
  }
  broadcastAddrSet = false;
  return false;
}

String getWANIP() {
  WiFiClient client; 
  HTTPClient http;

  http.begin(client, "http://api.ipify.org"); 
  int httpCode = http.GET();
  String payload = "";
  if (httpCode == HTTP_CODE_OK) {
    payload = http.getString();
  }
  http.end();
  return payload;
}

bool isAuthorized(String chat_id) {
  for (int i = 0; i < sizeof(botOwnerIds) / sizeof(botOwnerIds[0]); ++i) {
    if (chat_id == botOwnerIds[i]) return true;
  }
  return false;
}

void handleNewMessages(int numNewMessages) {
  for (int i = 0; i < numNewMessages; i++) {
    String chat_id = String(bot.messages[i].chat_id);
    String text = bot.messages[i].text;
    Serial.printf("[TELEGRAM] Received: %s from %s\n", text.c_str(), chat_id.c_str());

    if (text == "/ping") {
      bot.sendMessage(chat_id, "ESP uplink online.", "");
    } 
    else if (text == "/wanip") {
      String wan = getWANIP();
      bot.sendMessage(chat_id, "Current WAN IP: " + wan, "");
    } 
    else if (text == "/wake") {
      if (isAuthorized(chat_id)) {
        if (WOL.sendMagicPacket(macAddress)) {
          bot.sendMessage(chat_id, "Magic packet sent", "");
        } else {
          bot.sendMessage(chat_id, "Failed to send magic packet.", "");
        }
      } else {
        bot.sendMessage(chat_id, "Access denied.", "");
      }
    }
    else if (text == "/pc_status") {
      if (Ping.ping(PCTargetIP, 2)) {   
        bot.sendMessage(chat_id, "PC is ON ", "");
      } else {
        bot.sendMessage(chat_id, "PC is OFF ", "");
      }
    }
    else if (text == "/ps_status") {
      if (Ping.ping(PSTargetIP, 2)) {   
        bot.sendMessage(chat_id, "PS is ON ", "");
      } else {
        bot.sendMessage(chat_id, "PS is OFF ", "");
      }
    }
    else {
      bot.sendMessage(chat_id, "Unknown command.", "");
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("[STATUS] ESP8266 Booting...");

  wifiMulti.addAP(wifiSSID, wifiPassword);

  secured_client.setInsecure(); 

  Serial.print("[CONFIG] Target MAC: ");
  Serial.println(macAddress);
  Serial.print("[CONFIG] Telegram Bot initialized.\n");
}

void loop() {
  if (!update_wifi_status()) {
    Serial.println("[WIFI] Waiting for Wi-Fi...");
    delay(5000);
    return;
  }

  unsigned long now = millis();
  if (now - lastCheckTime > botPollingInterval) {
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    while (numNewMessages) {
      handleNewMessages(numNewMessages);
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    lastCheckTime = now;
  }
}
