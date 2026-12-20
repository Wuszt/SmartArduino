#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <WString.h>
#include <NetworkClientSecure.h>
#include "StringDict.h"
#include "SmartThingsEvents.h"
#include "UpdateManager.h"
#include "Asserts.h"

namespace SA
{
  namespace SmartThings::Internal
  {
    class SmartThingsStream;
  }

  class SmartThingsManager
  {
    public:
      SmartThingsManager();
      ~SmartThingsManager();

      static SmartThingsManager& Get()
      {
        ASSERT(s_instance);
        return *s_instance;
      }

      class ListenerHandle
      {
      public:
        ListenerHandle() = default;
        ListenerHandle(const ListenerHandle&) = delete;
        ListenerHandle& operator=(const ListenerHandle&) = delete;
        ListenerHandle(ListenerHandle&& other);
        ListenerHandle& operator=(ListenerHandle&& other);
        ~ListenerHandle();

        bool IsValid() const
        {
          return m_id.IsValid();
        }

      private:
        friend class SmartThingsManager;
        explicit ListenerHandle(SmartThings::Internal::ListenerID id)
          : m_id(id)
        {
        }

        SmartThings::Internal::ListenerID m_id;
      };

      template<class T>
      [[nodiscard]] ListenerHandle RegisterValueChanged(const char* deviceID, const char* key, std::function<void(T)> callback, bool notifyInitialValue, const char* component = "main")
      {
        static_assert(std::is_same_v<T, bool> || std::is_same_v<T, int> || std::is_same_v<T, float> || std::is_same_v<T, const char*>, "Unsupported callback value type");
        ASSERT(callback);

        auto onValue = [callback](const char* value)
        {
          const auto parsed = Utils::ParseValue<T>(value);
          ASSERT(parsed);
          callback(*parsed);
        };

        auto target = SmartThings::Internal::MakeEventTarget(deviceID, key, component);
        auto handle = RegisterValueChangedRaw(std::move(target), std::move(onValue));
        if (!handle.IsValid() || !notifyInitialValue)
        {
          return handle;
        }

        const StringDict status = GetDeviceStatus(deviceID, false, component);
        if (const auto value = status.GetValue<T>(key))
        {
          callback(*value);
        }
        else
        {
          Serial.printf("[%hs] Failed to read initial %s for %s/%s\n", __FUNCTION__, key, deviceID, component);
        }

        return handle;
      }

      bool UnregisterValueChanged(ListenerHandle& handle);

      void RefreshDevice(const char* deviceID);
      StringDict GetDeviceStatus(const char* deviceID, bool forceDataRefresh, const char* component = "main");

      template<class T>
      std::optional<T> GetDeviceValue(const char* deviceID, const char* key, bool forceDataRefresh)
      {
        return GetDeviceStatus(deviceID, forceDataRefresh).GetValue<T>(key);
      }

      bool IsSwitchEnabled(const char* deviceID, bool forceDataRefresh);

      void SendCommand(const char* deviceID, const char* component, const char* capability, const char* command);
      void SetSwitchValue(const char* deviceID, bool value);

    private:
      struct Cache
      {
        String m_authToken;
        NetworkClientSecure m_client;
      };

      void DispatchEvents();
      void FinishUpdate();
      Cache& GetCache();
      NetworkClientSecure& GetClient();
      const char* GetToken();
      ListenerHandle RegisterValueChangedRaw(SmartThings::Internal::EventTarget target, SmartThings::Internal::EventRouter::Callback callback);

      inline static SmartThingsManager* s_instance = nullptr;
      std::optional<Cache> m_cache;
      std::unique_ptr<SmartThings::Internal::SmartThingsStream> m_stream;
      CallbackUpdatable m_preUpdate;
      CallbackUpdatable m_postUpdate;
  };
}
