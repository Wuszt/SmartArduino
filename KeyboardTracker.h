#include "UpdateManager.h"
#include <memory>
#include <optional>

class NetworkClientSecure;

namespace SA
{
  class SABleKeyboard;
  class KeyboardTracker : public IUpdatable
  {
    public:
      KeyboardTracker(SABleKeyboard& keyboard);
      virtual void Update() override;
      virtual float GetInterval() const override
      {
        return 10.0f;
      }

      virtual const char* GetName() const override
      {
        return "KeyboardTracker";
      }

    private:
      SABleKeyboard& m_keyboard;
      std::optional<bool> m_isAuthenticated;
  };
}