#include <WiFi.h>
#include <ESPmDNS.h>
#include <WiFiUdp.h>
extern "C" {
  #include "freertos/FreeRTOS.h"
  #include "freertos/timers.h"
}
#include <AsyncMqttClient.h>
#include <ArduinoJson.h>
#include "soc/soc.h"           // Disable brownour problems
#include "soc/rtc_cntl_reg.h"  // Disable brownour problems

#include <DHT.h> 


const char* ssid = "AMARBA_1";
const char* password = "Travelguide0";


// MQTT Broker IP address
#define MQTT_HOST IPAddress(192, 168, 1, 14)
#define MQTT_PORT 1883
const char* MQTT_USER = "Hidroponia";
const char* MQTT_PASSWORD = "mqtt"; 

AsyncMqttClient mqttClient;
TimerHandle_t mqttReconnectTimer;
TimerHandle_t wifiReconnectTimer;

long lastReconnectAttempt = 0;

// Deep-sleep parameters
#define uS_TO_S_FACTOR 1000000ULL  /* Conversion factor for micro seconds to seconds */
#define TIME_TO_SLEEP  300        /* Time ESP32 will go to sleep (in seconds) */


//JSON to store values to send over MQTT
DynamicJsonDocument WebData(200);
String DataJSONWeb ="";
StaticJsonDocument<200> JSONReceived;


// ---------------------- SPECIFIC DEFINITIONS FOR SENSORS IN THIS PROJECT -----------------------------------

// Declaring Pins
int dht_dpin_data = 23;                //pin for DHT module
int dht_dpin_power = 22;                //pin for DHT module

// Sensor Data Variables
float TemperatureValue;   
float HumidityValue;
int WaterLevel1;
int WaterLevel2;

//Temperature and humidity sensor
#define DHTTYPE DHT22             // DHT 22  (AM2302)
DHT dht(dht_dpin_data, DHTTYPE);

// ------------ SENSORS & ACTUATORS MANAGEMENT ----------------------






//------------- END OF SENSORS & ACTUATORS MANAGEMENT ----------------------





// ------------- FUNCTIONS ----------------


void connectToMqtt() {
  mqttClient.connect();
}



void WifiSetup ()
{
  //Serial.println("Booting");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password); //begin WiFi connection
  //Serial.println("");

  // Wait for connection
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    //Serial.print(".");
  }
  //Serial.println("");
  //Serial.print("Connected to ");
  //Serial.println(ssid);
  //Serial.print("IP address: ");
  //Serial.println(WiFi.localIP());

}

void WiFiEvent(WiFiEvent_t event) {
  //Serial.printf("[WiFi-event] event: %d\n", event);
  switch(event) {
    case SYSTEM_EVENT_STA_GOT_IP:
      //Serial.println("");
      //Serial.print("Connected to ");
      //Serial.println(ssid);
      //Serial.print("IP address: ");
      //Serial.println(WiFi.localIP());
      connectToMqtt();
      break;
    case SYSTEM_EVENT_STA_DISCONNECTED:
      //Serial.println("WiFi lost connection");
      xTimerStop(mqttReconnectTimer, 0); // ensure we don't reconnect to MQTT while reconnecting to Wi-Fi
      xTimerStart(wifiReconnectTimer, 0);
      break;
  }
}


void SerialSetup()
{

  //Serial.begin(115200);


  
}





void CreateWebJson()
{
      
  WebData["Temperatura"] = TemperatureValue;
  WebData["Humedad"] = HumidityValue;
  WebData["Nivel1"] = WaterLevel1;
  WebData["Nivel2"] = WaterLevel2;

  DataJSONWeb="";
  serializeJson(WebData, DataJSONWeb);  
  
}


void SendMQTTMessage ()
{
    char tempJsonString[1500];
    char tempString[8];
          
    CreateWebJson();
    DataJSONWeb.toCharArray(tempJsonString, 1500);

    //Serial.println(tempJsonString);
    mqttClient.publish("Hidroponia/broadcast", 2, true, tempJsonString);
}


void ParseJSONMessage (char* JSONMQTTMessage)
{

   JSONReceived="";
   DeserializationError errorDes = deserializeJson(JSONReceived, JSONMQTTMessage);
    if (errorDes) {
        //Serial.print(F("deserializeJson() failed with code "));
        //Serial.println(errorDes.f_str());
        return;
    }
    else
    {
        //Parse MQTT values into variables.

    } 

}




void onMqttConnect(bool sessionPresent) {

}

void onMqttDisconnect(AsyncMqttClientDisconnectReason reason) {

  if (WiFi.isConnected()) {
    xTimerStart(mqttReconnectTimer, 0);
  }
}

void onMqttSubscribe(uint16_t packetId, uint8_t qos) {

}

void onMqttUnsubscribe(uint16_t packetId) {
}

void onMqttMessage(char* topic, char* payload, AsyncMqttClientMessageProperties properties, size_t len, size_t index, size_t total) {

  ParseJSONMessage (payload);


}

void onMqttPublish(uint16_t packetId) {
//0

}


void MQTTSetup()
{
    mqttClient.onConnect(onMqttConnect);
    mqttClient.onDisconnect(onMqttDisconnect);
    mqttClient.onSubscribe(onMqttSubscribe);
    mqttClient.onUnsubscribe(onMqttUnsubscribe);
    mqttClient.onMessage(onMqttMessage);
    mqttClient.onPublish(onMqttPublish);
    mqttClient.setServer(MQTT_HOST, MQTT_PORT);
    mqttClient.setCredentials(MQTT_USER, MQTT_PASSWORD); 
  
}


void SensorsSetup()
{

  digitalWrite(5,LOW); //Disable builtin LED.

  pinMode(dht_dpin_power, OUTPUT);
  digitalWrite(dht_dpin_power,HIGH); //Turn on temperatura/himidity sensor. Provides power to sensor.
  dht.begin();

}


void SensorsReading ()
{

    TemperatureValue= dht.readTemperature();
    HumidityValue = dht.readHumidity();

    while (isnan(TemperatureValue) || isnan(HumidityValue) ) {
      TemperatureValue= dht.readTemperature();
      HumidityValue = dht.readHumidity();
      delay(100);
      //Serial.print(".");
    }

    //Serial.print("  Temperatura: ");
    //Serial.println(TemperatureValue);
    //Serial.print("  Humedad: ");
    //Serial.println(HumidityValue);
    
    
    digitalWrite(dht_dpin_power,LOW); //Turn off tempeterature/humidity sensor



}


void setup() {

  

  esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * uS_TO_S_FACTOR); //  Set up ESP32 to wake up every XXX seconds
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); //disable brownout detector

  //Set timers for MQTT connection timeouts
  mqttReconnectTimer = xTimerCreate("mqttTimer", pdMS_TO_TICKS(2000), pdFALSE, (void*)0, reinterpret_cast<TimerCallbackFunction_t>(connectToMqtt));
  wifiReconnectTimer = xTimerCreate("wifiTimer", pdMS_TO_TICKS(2000), pdFALSE, (void*)0, reinterpret_cast<TimerCallbackFunction_t>(WifiSetup));
  WiFi.onEvent(WiFiEvent);


  SerialSetup();
  
  //Serial.println("despierto ...");

  SensorsSetup();
  MQTTSetup();                 //Configure MQTT broker  
  SensorsReading();            //Read temperature sensors
  WifiSetup();                 //Start a Wi-Fi access point, and try to connect 
  SendMQTTMessage();           //Send MQTT message on sensors reading

  delay (100);

  //Serial.println("a dormir ...");

  esp_deep_sleep_start();


}


void loop() {
//we never get here
}