#ifndef LORA_NODE_DATA_H
#define LORA_NODE_DATA_H

#include <Arduino.h>

// LoRa Node data structure
struct LoRaNodeData {
  float temperature;      // Nhiệt độ không khí (°C)
  float humidity;         // Độ ẩm không khí (%)
  float soilMoisture;     // Độ ẩm đất (%)
  float batteryVoltage;   // Điện áp pin (V)
  int16_t rssi;           // Chỉ số cường độ tín hiệu (dBm)
  float snr;              // Tỉ lệ tín hiệu/nhiễu (dB)
  uint32_t lastUpdate;
  bool connected;
};

// Shared data between tasks (protected by mutex)
extern LoRaNodeData node1Data;
extern LoRaNodeData node2Data;
extern SemaphoreHandle_t dataMutex;

// Shared threshold values (updated from ThingsBoard)
extern volatile float temperatureThreshold;
extern volatile float humidityThreshold;
extern volatile float soilMoistureThreshold;
extern volatile uint16_t nodeSendInterval;

#endif // LORA_NODE_DATA_H
