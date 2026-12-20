#pragma once
#include "SmartThingsManager.h"

namespace SA
{
  class LaMetricBrightnessController
  {
  public:
    LaMetricBrightnessController();

  private:
    SmartThingsManager::ListenerHandle m_listener;
  };
}
