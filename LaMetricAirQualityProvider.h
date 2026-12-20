#include "UpdateManager.h"
#include <memory>

namespace SA
{
  class LaMetricFrameRequestHandle;
  class LaMetricAirQualityProvider : public IUpdatable
  {
  public:
    LaMetricAirQualityProvider();
    ~LaMetricAirQualityProvider();

    virtual const char* GetName() const override
    {
      return "LaMetricAirQualityProvider";
    }

  private:
    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 10.0f * 60.0f;
    }

    std::unique_ptr<LaMetricFrameRequestHandle> m_frameHandle;
  };
}