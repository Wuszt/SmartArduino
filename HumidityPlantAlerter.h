#pragma once
#include "LaMetricManager.h"
#include "SmartThingsManager.h"

namespace SA
{
  class HumidityPlantAlerter
  {
  public:
    HumidityPlantAlerter();

  private:
    void UpdateFrame(float humidity);

    std::optional<LaMetricFrameRequestHandle> m_frameHandle;
    SmartThingsManager::ListenerHandle m_listener;
  };
}
