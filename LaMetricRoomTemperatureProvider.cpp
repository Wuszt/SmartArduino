#include "LaMetricRoomTemperatureProvider.h"
#include "Config.h"

namespace SA
{
  LaMetricRoomTemperatureProvider::LaMetricRoomTemperatureProvider()
    : m_requestHandle(LaMetricManager::Get().AddFrame({"---", 0}))
  {
    const auto onTemperatureChanged = [this](float temperature)
    {
      m_temperature = temperature;
      UpdateFrame();
    };

    const auto onHeaterChanged = [this](const char* state)
    {
      m_isHeating = Utils::StrCmpIgnoreCase(state, "heating");
      UpdateFrame();
    };

    auto& manager = SmartThingsManager::Get();
    m_temperatureListener = manager.RegisterValueChanged<float>(Config::c_roomThermometerDevice, "temperatureMeasurement/temperature/value", onTemperatureChanged, true);
    ASSERT(m_temperatureListener.IsValid());
    m_heaterListener = manager.RegisterValueChanged<const char*>(Config::c_roomHeaterDevice, "thermostatOperatingState/thermostatOperatingState/value", onHeaterChanged, true);
    ASSERT(m_heaterListener.IsValid());
  }

  void LaMetricRoomTemperatureProvider::UpdateFrame()
  {
    if (!m_temperature)
    {
      return;
    }

    char valueBuffer[8];
    snprintf(valueBuffer, sizeof(valueBuffer), "%.1f°C", *m_temperature);

    LaMetricManager::Frame frame;
    frame.m_text = valueBuffer;
    if (m_isHeating.has_value())
    {
      frame.m_icon = *m_isHeating ? 19650 : 6157;
    }

    LaMetricManager::Get().UpdateFrame(m_requestHandle, std::move(frame));
  }
}
