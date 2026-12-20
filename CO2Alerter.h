#pragma once
#include "LaMetricManager.h"
#include "SmartThingsManager.h"

namespace SA
{
  class CO2Alerter
  {
  public:
    CO2Alerter();

  private:
    void UpdateFrame(int co2);

    std::optional<LaMetricFrameRequestHandle> m_frameHandle;
    SmartThingsManager::ListenerHandle m_listener;
  };
}
