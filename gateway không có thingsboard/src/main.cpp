#include <RadioLib.h>
#include <Ticker.h>

// --- CẤU HÌNH CHÂN (ESP32 - KHÔNG DÙNG DIO1) ---
// Cú pháp: Module(CS, DIO0, RST, DIO1)
// Nếu không dùng DIO1, ta chỉ cần truyền 3 tham số hoặc để tham số thứ 4 là RADIOLIB_NC
SX1278 radio = new Module(5, 26, 14); 

// --- CẤU TRÚC GÓI TIN (Khớp 100% với STM32) ---
struct __attribute__((packed)) DataPacket {
    uint8_t  ID;        // Byte 0
    uint8_t  cmd;       // Byte 1 (0x01: Data, 0x02: Join)
    int16_t  temp;      // Byte 2-3
    uint16_t hum_air;   // Byte 4-5
    uint16_t hum_soil;  // Byte 6-7
    uint16_t battery;   // Byte 8-9
};


// Định nghĩa lệnh (Protocol)
#define CMD_DATA      0x01
#define CMD_JOIN      0x02
#define CMD_EMERGENCY 0xFF

#define ID_NEWDIVICE  0x00
#define ID_GATEWAY    0xFF

#define FRAME_DURATION_TEST 42

//Ngưỡng
uint8_t TEMP_THRESHOLD_HIGH = 39;     // 39 C     
uint8_t TEMP_THRESHOLD_LOW  = 0;      // 0  C
uint8_t HUMIDITY_AIR_HIGH   = 90;     // 90 %
uint8_t HUMIDITY_AIR_LOW    = 10;     // 10 %
uint8_t HUMIDITY_SOIL_HIGH  = 80;     // 80 %
uint8_t HUMIDITY_SOIL_LOW   = 20;     // 20 %
uint16_t Time_Interval_Test = 42;     // 42 giây

// --- BIẾN ĐIỀU KHIỂN TDMA ---
volatile uint16_t global_seconds = 0; // Đồng hồ hệ thống (0 - 1199)
uint8_t next_assigned_id = 0;         // ID tiếp theo sẽ cấp cho Node mới
Ticker tdmaTimer;                     // Bộ đếm thời gian 1 giây

// Cờ ngắt
volatile bool receivedFlag = false;

// Hàm xử lý ngắt thời gian (Mỗi 1 giây tăng 1 lần)
void onTimerTick() {
  global_seconds++;
  if (global_seconds >= FRAME_DURATION_TEST) {
    global_seconds = 0;
    Serial.println(F("\n>>> BAT DAU CHU KY TDMA MOI (0s) <<<"));
  }
}

// Hàm xử lý ngắt
#if defined(ESP8266) || defined(ESP32)
  ICACHE_RAM_ATTR
#endif
void setFlag(void) {
  receivedFlag = true;
}

void setup() {
  Serial.begin(115200);
  
  // --- KHỞI TẠO LORA ---
  Serial.print(F("[SX1278] Initializing ... "));
  
  // Khởi tạo: 433.0MHz, BW 125, SF 7, CR 4/5, SyncWord 0x12
  int state = radio.begin(433.0, 125.0, 7, 5, 0x12, 10, 8);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("success!"));
  } else {
    Serial.print(F("failed, code "));
    Serial.println(state);
    while (true);
  }

  // Cài đặt ngắt khi nhận gói tin (Sử dụng DIO0)
  radio.setPacketReceivedAction(setFlag);

  // 2. KHỞI TẠO BO DEM THOI GIAN (TDMA MASTER CLOCK)
  tdmaTimer.attach(1.0, onTimerTick);

  // Bắt đầu nghe
  Serial.println(F("GATEWAY SAN SANG!"));
  radio.startReceive();
}

void loop() {
  // Nếu cờ ngắt được bật -> Có dữ liệu đến
  if(receivedFlag) {
    receivedFlag = false; // Xóa cờ

    DataPacket rxData;
    int state = radio.readData((uint8_t*)&rxData, sizeof(DataPacket));

    if (state == RADIOLIB_ERR_NONE && rxData.ID != ID_GATEWAY) {
      
      // Chuẩn bị byte thời gian hiện tại để gửi trong ACK
      uint8_t timeH = (uint8_t)(global_seconds >> 8);
      uint8_t timeL = (uint8_t)(global_seconds & 0xFF);
      uint8_t Time_Interval_High = (uint8_t)(Time_Interval_Test >> 8);
      uint8_t Time_Interval_Low  = (uint8_t)(Time_Interval_Test & 0xFF);

      // --- 1. XỬ LÝ LỆNH JOIN (0x02) ---
      if (rxData.cmd == CMD_JOIN) {
        next_assigned_id++;
        uint8_t newID = next_assigned_id; // Cấp ID mới
        Serial.printf("[JOIN] Node 0x%02X xin gia nhap tai t=%us. Cap ID: 0x%02X\n"
          , rxData.ID, global_seconds, newID);
        
        // Delay để STM32 kịp chuyển sang nhận
        delay(200); 

        // ACK JOIN: [ID_GW, Fake_ID, New_ID, TimeH, TimeL
        //            , TEMP_THRESHOLD_HIGH, TEMP_THRESHOLD_LOW, HUMIDITY_AIR_HIGH, HUMIDITY_AIR_LOW
        //            , HUMIDITY_SOIL_HIGH, HUMIDITY_SOIL_LOW] (11 bytes)
        // Khớp với hàm my_lora_new_device ở STM32
        uint8_t ackJoin[] = {ID_GATEWAY, rxData.ID, newID, timeH, timeL, 
                              TEMP_THRESHOLD_HIGH, TEMP_THRESHOLD_LOW,
                              HUMIDITY_AIR_HIGH, HUMIDITY_AIR_LOW,
                              HUMIDITY_SOIL_HIGH, HUMIDITY_SOIL_LOW, Time_Interval_High, Time_Interval_Low}; 
        radio.transmit(ackJoin, 13);
        
        Serial.println(F("-> Da gui ACK JOIN & Sync Time."));
      }

      // --- 2. XỬ LÝ LỆNH DATA (0x01) ---
      else if (rxData.cmd == CMD_DATA || rxData.cmd == CMD_EMERGENCY) {
        Serial.printf("[JOIN] Node 0x%02X gui data tai t=%us\n"
          , rxData.ID, global_seconds);
        if(rxData.cmd == CMD_EMERGENCY) {
          Serial.println(F("!!! TIN HIEU VUOT NGUONG !!!"));
        }
        else {
          Serial.println(F("[DATA] Nhan du lieu cam bien:"));
        }
        Serial.printf("ID Node:   0x%02X\n", rxData.ID);
        Serial.printf("Nhiet do:  %.2f C\n", rxData.temp / 10.0);
        Serial.printf("Do am KK:  %.2f %%\n", rxData.hum_air / 10.0);
        Serial.printf("Do am Dat: %.2f %%\n", rxData.hum_soil / 10.0);
        Serial.printf("Pin:       %u mV\n", rxData.battery);
        Serial.printf("RSSI:      %.2f dBm\n", radio.getRSSI());
        Serial.println(F("-------------------"));

        // ACK JOIN: [ID_GW, Fake_ID, TimeH, TimeL
        //            , TEMP_THRESHOLD_HIGH, TEMP_THRESHOLD_LOW, HUMIDITY_AIR_HIGH, HUMIDITY_AIR_LOW
        //            , HUMIDITY_SOIL_HIGH, HUMIDITY_SOIL_LOW] (10 bytes)
        uint8_t ack[] = {ID_GATEWAY, rxData.ID, timeH, timeL ,
                         TEMP_THRESHOLD_HIGH, TEMP_THRESHOLD_LOW,
                         HUMIDITY_AIR_HIGH, HUMIDITY_AIR_LOW,
                         HUMIDITY_SOIL_HIGH, HUMIDITY_SOIL_LOW, Time_Interval_High, Time_Interval_Low};
        radio.transmit(ack, 12);        
        Serial.println(F("-> Da gui ACK."));
      }
    } 
    else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
      Serial.println(F("[ERROR] Loi CRC (Nhieu tin hieu)"));
    }

    // LUÔN LUÔN BẬT LẠI CHẾ ĐỘ NGHE SAU KHI XỬ LÝ XONG
    radio.startReceive();
  }
}