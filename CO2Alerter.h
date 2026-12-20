#include "UpdateManager.h"
#include <memory>

namespace SA
{
  class LaMetricFrameRequestHandle;
  class CO2Alerter : public IUpdatable
  {
  public:
    CO2Alerter();
    ~CO2Alerter();

    virtual const char* GetName() const override
    {
      return "CO2Alerter";
    }

  private:
    virtual void Update() override;
    virtual float GetInterval() const override
    {
      return 60.0f;
    }

    std::unique_ptr<LaMetricFrameRequestHandle> m_frameHandle;
  };
}