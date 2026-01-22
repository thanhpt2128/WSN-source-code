#include "ThingsBoardGateway.h"
#include <ArduinoJson.h>

// Gateway API Topics
const char GATEWAY_TELEMETRY_TOPIC[] = "v1/gateway/telemetry";
const char GATEWAY_ATTRIBUTES_TOPIC[] = "v1/gateway/attributes";
const char GATEWAY_CONNECT_TOPIC[] = "v1/gateway/connect";
const char GATEWAY_DISCONNECT_TOPIC[] = "v1/gateway/disconnect";
const char GATEWAY_RPC_TOPIC[] = "v1/gateway/rpc";

// LoRa Node Names
const char LORA_NODE_1[] = "LoRaNode1";
const char LORA_NODE_2[] = "LoRaNode2";
const char DEVICE_TYPE[] = "LoRaSensor";

// Attribute names
const char TEMP_THRESHOLD_ATTR[] = "temperatureThreshold";
const char HUM_THRESHOLD_ATTR[] = "humidityThreshold";
const char SOIL_THRESHOLD_ATTR[] = "soilMoistureThreshold";
const char SEND_INTERVAL_ATTR[] = "sendInterval";

// Flag for threshold update forwarding
volatile bool thresholdUpdatePending = false;

void gatewayConnectNode(ThingsBoard& tb, const char* nodeName) {
  StaticJsonDocument<128> doc;
  doc["device"] = nodeName;
  doc["type"] = DEVICE_TYPE;
  
  char buffer[128];
  size_t len = serializeJson(doc, buffer);
  
  auto& client = tb.getClient();
  if (client.publish(GATEWAY_CONNECT_TOPIC, (uint8_t*)buffer, len)) {
    Serial.print("Gateway: Connected node ");
    Serial.println(nodeName);
  }
}

void gatewaySendTelemetry(ThingsBoard& tb) {
  StaticJsonDocument<512> doc;
  
  // Lock mutex to safely read node data
  if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
    // Node 1 telemetry
    if (node1Data.connected) {
      JsonArray node1Array = doc.createNestedArray(LORA_NODE_1);
      JsonObject node1Obj = node1Array.createNestedObject();
      node1Obj["id"] = 1;
      node1Obj["temperature"] = node1Data.temperature;
      node1Obj["humidity"] = node1Data.humidity;
      node1Obj["soilMoisture"] = node1Data.soilMoisture;
      node1Obj["batteryVoltage"] = node1Data.batteryVoltage;
      node1Obj["rssi"] = node1Data.rssi;
      node1Obj["snr"] = node1Data.snr;
    }
    
    // Node 2 telemetry
    if (node2Data.connected) {
      JsonArray node2Array = doc.createNestedArray(LORA_NODE_2);
      JsonObject node2Obj = node2Array.createNestedObject();
      node2Obj["id"] = 2;
      node2Obj["temperature"] = node2Data.temperature;
      node2Obj["humidity"] = node2Data.humidity;
      node2Obj["soilMoisture"] = node2Data.soilMoisture;
      node2Obj["batteryVoltage"] = node2Data.batteryVoltage;
      node2Obj["rssi"] = node2Data.rssi;
      node2Obj["snr"] = node2Data.snr;
    }
    
    xSemaphoreGive(dataMutex);
  }
  
  char buffer[512];
  size_t len = serializeJson(doc, buffer);
  
  auto& client = tb.getClient();
  if (client.publish(GATEWAY_TELEMETRY_TOPIC, (uint8_t*)buffer, len)) {
    Serial.println("Gateway: Telemetry sent");
  }
}

void gatewaySendAttributes(ThingsBoard& tb) {
  StaticJsonDocument<256> doc;
  
  // CHỈ gửi attributes cho nodes ĐÃ CONNECTED (đã có telemetry)
  // Để ThingsBoard Alarm có thể so sánh telemetry với threshold của node
  bool anyNodeSent = false;
  
  if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
    if (node1Data.connected) {
      JsonObject node1Attr = doc.createNestedObject(LORA_NODE_1);
      node1Attr["temperatureThreshold"] = temperatureThreshold;
      node1Attr["humidityThreshold"] = humidityThreshold;
      node1Attr["soilMoistureThreshold"] = soilMoistureThreshold;
      node1Attr["sendInterval"] = nodeSendInterval;
      anyNodeSent = true;
    }
    
    if (node2Data.connected) {
      JsonObject node2Attr = doc.createNestedObject(LORA_NODE_2);
      node2Attr["temperatureThreshold"] = temperatureThreshold;
      node2Attr["humidityThreshold"] = humidityThreshold;
      node2Attr["soilMoistureThreshold"] = soilMoistureThreshold;
      node2Attr["sendInterval"] = nodeSendInterval;
      anyNodeSent = true;
    }
    
    xSemaphoreGive(dataMutex);
  }
  
  if (anyNodeSent) {
    char buffer[256];
    size_t len = serializeJson(doc, buffer);
    
    auto& client = tb.getClient();
    if (client.publish(GATEWAY_ATTRIBUTES_TOPIC, (uint8_t*)buffer, len)) {
      Serial.println("Gateway: Threshold attributes forwarded to active nodes");
    }
  }
}

void processSharedAttributes(const JsonObjectConst &data) {
  bool thresholdChanged = false;
  
  for (auto it = data.begin(); it != data.end(); ++it) {
    if (strcmp(it->key().c_str(), TEMP_THRESHOLD_ATTR) == 0) {
      float newThreshold = it->value().as<float>();
      temperatureThreshold = newThreshold;
      Serial.print("Temperature threshold updated to: ");
      Serial.println(temperatureThreshold);
      thresholdChanged = true;
    } 
    else if (strcmp(it->key().c_str(), HUM_THRESHOLD_ATTR) == 0) {
      float newThreshold = it->value().as<float>();
      humidityThreshold = newThreshold;
      Serial.print("Humidity threshold updated to: ");
      Serial.println(humidityThreshold);
      thresholdChanged = true;
    }
    else if (strcmp(it->key().c_str(), SOIL_THRESHOLD_ATTR) == 0) {
      float newThreshold = it->value().as<float>();
      soilMoistureThreshold = newThreshold;
      Serial.print("Soil moisture threshold updated to: ");
      Serial.println(soilMoistureThreshold);
      thresholdChanged = true;
    }
    else if (strcmp(it->key().c_str(), SEND_INTERVAL_ATTR) == 0) {
      uint32_t newInterval = it->value().as<uint32_t>();
      nodeSendInterval = newInterval;
      Serial.print("Node send interval updated to: ");
      Serial.print(nodeSendInterval);
      Serial.println(" s");
      thresholdChanged = true;
    }
  }
  
  if (thresholdChanged) {
    // Set flag để ThingsBoard task forward attributes cho nodes
    // CHỈ forward cho nodes ĐÃ GỬI TELEMETRY (để alarm hoạt động)
    thresholdUpdatePending = true;
    Serial.println("Thresholds updated - will forward to active nodes and via LoRa ACK");
  }
}

void requestTimedOut() {
  Serial.println("Attribute request timed out");
}
