#pragma once
#include <cstdint>
#include <cstddef>
#define pdTRUE 1
typedef void* QueueHandle_t; QueueHandle_t xQueueCreate(int,int); int xQueueSend(QueueHandle_t,const void*,int); int xQueueReceive(QueueHandle_t,void*,int);
struct BLEDescriptor{virtual ~BLEDescriptor(){}}; struct BLE2902:BLEDescriptor{};
struct BLECharacteristic; struct BLEServer;
struct BLECharacteristicCallbacks{virtual ~BLECharacteristicCallbacks(){} virtual void onWrite(BLECharacteristic*);};
struct BLEServerCallbacks{virtual ~BLEServerCallbacks(){} virtual void onConnect(BLEServer*); virtual void onDisconnect(BLEServer*);};
struct BLECharacteristic{static const uint32_t PROPERTY_READ=1,PROPERTY_WRITE=2,PROPERTY_NOTIFY=4,PROPERTY_WRITE_NR=8;size_t getLength();uint8_t*getData();void setValue(uint8_t*,size_t);void notify();void setCallbacks(BLECharacteristicCallbacks*);void addDescriptor(BLEDescriptor*);};
struct BLEService{BLECharacteristic*createCharacteristic(const char*,uint32_t);void start();};
struct BLEServer{void setCallbacks(BLEServerCallbacks*);BLEService*createService(const char*);};
struct BLEAdvertising{void addServiceUUID(const char*);void setScanResponse(bool);};
struct BLEDevice{static void init(const char*);static int setMTU(uint16_t);static BLEServer*createServer();static BLEAdvertising*getAdvertising();static void startAdvertising();};
