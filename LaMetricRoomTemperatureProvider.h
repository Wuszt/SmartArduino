#pragma once
#include "UpdateManager.h"
#include <memory>

class NetworkClientSecure;
namespace SA
{
  struct LaMetricFrameRequestHandle;
  class LaMetricRoomTemperatureProvider : public IUpdatable
  {
  public:
      LaMetricRoomTemperatureProvider();
      
      virtual const char* GetName() const override
      {
        return "LaMetricRoomTemperatureProvider";
      }

  private:
    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 5.0f * 60.0f;
    }

    std::unique_ptr<LaMetricFrameRequestHandle> m_requestHandle;
  };
}