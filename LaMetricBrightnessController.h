#pragma once
#include "UpdateManager.h"

namespace SA
{
  class LaMetricBrightnessController : public IUpdatable
  {
  public:
    LaMetricBrightnessController()
      : IUpdatable(Bucket::Update)
    {
    }

    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 60.0f;
    }

    virtual const char* GetName() const override
    {
      return "LaMetricBrightnessController";
    }
  };
}
