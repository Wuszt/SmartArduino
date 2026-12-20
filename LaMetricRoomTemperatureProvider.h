#pragma once
#include "LaMetricManager.h"
#include "SmartThingsManager.h"

namespace SA
{
  class LaMetricRoomTemperatureProvider
  {
  public:
    LaMetricRoomTemperatureProvider();

  private:
    void UpdateFrame();

    LaMetricFrameRequestHandle m_requestHandle;
    std::optional<float> m_temperature;
    std::optional<bool> m_isHeating;
    SmartThingsManager::ListenerHandle m_temperatureListener;
    SmartThingsManager::ListenerHandle m_heaterListener;
  };
}
