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
#include "InstanceStorage.h"
#include "SmartThingsManager.h"
#include "LaMetricManager.h"
#include "RequestsServer.h"
#include "OvertimeTracker.h"
#include "LaMetricAirQualityProvider.h"
#include "HumidityPlantAlerter.h"
#include "CO2Alerter.h"
#include "Printer3DProvider.h"

WiFiMulti WiFiMulti;
SA::InstanceStorage g_instances;

void setup()
{
  SA::Utils::InitializeSerial();
  WiFiMulti = SA::Utils::InitializeWiFi();
  SA::Utils::InitializeClock();

  auto& keyboard = g_instances.Add<SA::SABleKeyboard>("SmartArduino");
  auto& smartThingsServer = g_instances.Add<SA::SmartThings::Internal::RequestsServer>();
  g_instances.Add<SA::OvertimeTracker>(smartThingsServer);

  g_instances.Add<SA::SmartThingsManager>();
  g_instances.Add<SA::LaMetricManager>();

  g_instances.AddDeferred<SA::TVModeDetector>();
  g_instances.AddDeferred<SA::LaMetricRoomTemperatureProvider>();
  g_instances.AddDeferred<SA::LaMetricBluetoothController>();
  g_instances.AddDeferred<SA::LaMetricBrightnessController>();
  g_instances.AddDeferred<SA::Logger>(keyboard);
  g_instances.AddDeferred<SA::SteamBootstrapper>(keyboard);
  g_instances.AddDeferred<SA::KeyboardTracker>(keyboard);
  g_instances.AddDeferred<SA::LaMetricAirQualityProvider>();
  g_instances.AddDeferred<SA::HumidityPlantAlerter>();
  g_instances.AddDeferred<SA::CO2Alerter>();
  g_instances.AddDeferred<SA::Printer3DProvider>();
}

void loop()
{
  auto& updateManager = SA::UpdateManager::Get();
  updateManager.Update();

  const unsigned long nextUpdateTimestamp = updateManager.GetNextUpdateTimestamp();
  const int32_t delayDuration = static_cast<int32_t>(nextUpdateTimestamp - millis());
  if (delayDuration <= 0)
  {
    Serial.println("No sleeping");
    return;
  }

  Serial.printf("Sleeping for %fs...\n", delayDuration / 1000.0f);
  const int32_t remaining = static_cast<int32_t>(nextUpdateTimestamp - millis());
  if (remaining > 0)
  {
    delay(remaining);
  }
}
