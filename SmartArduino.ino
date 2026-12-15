#include <WiFiMulti.h>
#include <NetworkClientSecure.h>
#include "TVModeDetector.h"
#include "Utils.h"
#include "Config.h"
#include "Logger.h"
#include "SteamBootstrapper.h"
#include "SABleKeyboard.h"
#include "KeyboardTracker.h"
#include "LaMetricRoomTemperatureProvider.h"
#include "LaMetricBluetoothController.h"
#include "LaMetricBrightnessController.h"
#include "UpdateManager.h"
#include "SmartThingsManager.h"
#include "LaMetricManager.h"
#include "RequestsServer.h"
#include "OvertimeTracker.h"
#include "LaMetricAirQualityProvider.h"
#include "HumidityPlantAlerter.h"
#include "CO2Alerter.h"
#include "Printer3DProvider.h"

WiFiMulti WiFiMulti;

SA::TVModeDetector g_tvModeDetector;
SA::LaMetricRoomTemperatureProvider g_laMetricRoomTemperatureProvider;
SA::LaMetricBluetoothController g_laMetricBluetoothController;
SA::LaMetricBrightnessController g_laMetricBrightnessController;

SA::SABleKeyboard g_keyboard{"SmartArduino", "SmartArduino", 100};
SA::Logger g_logger{g_keyboard};
SA::SteamBootstrapper g_steamBootStrapper{g_keyboard};
SA::KeyboardTracker g_keyboardTracker{g_keyboard};

SA::RequestsServer g_server;
SA::OvertimeTracker g_overtimeTracker(g_server);

SA::LaMetricAirQualityProvider g_airQualityProvider;

SA::HumidityPlantAlerter g_humidityPlantAlerter;
SA::CO2Alerter g_co2Alerter;

SA::Printer3DProvider g_printer3DProvider;

void setup() 
{
  SA::Utils::InitializeSerial();
  WiFiMulti = SA::Utils::InitializeWiFi();
  SA::Utils::InitializeClock();

  g_keyboard.begin();
  g_server.Init();
}

void loop() 
{
  auto& smartThings = SA::SmartThingsManager::Get();
  smartThings.ProcessEvents();
  SA::UpdateManager::Get().Update();
  smartThings.ProcessEvents();
  smartThings.PostUpdate();
  SA::LaMetricManager::Get().PostUpdate();
  //Serial.printf("Remaining memory=%u, Largest memory block=%u\n", ESP.getFreeHeap(), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  const unsigned long nextUpdateTimestamp = SA::UpdateManager::Get().GetNextUpdateTimestamp();
  const unsigned long now = millis();
  if (nextUpdateTimestamp > now)
  {
    const unsigned long delayDuration = nextUpdateTimestamp - now;
    Serial.printf("Sleeping for %fs...\n", delayDuration / 1000.0f);
    while (millis() < nextUpdateTimestamp)
    {
      smartThings.ProcessEvents();
      smartThings.PostUpdate();
      const unsigned long current = millis();
      if (current >= nextUpdateTimestamp)
      {
        break;
      }

      const unsigned long remaining = nextUpdateTimestamp - current;
      delay(remaining < 1000 ? remaining : 1000);
    }
  }
  else
  {
    Serial.println("No sleeping");
  }
}
