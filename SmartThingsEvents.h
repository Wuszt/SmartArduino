#pragma once
#include <WString.h>
#include <Locks.h>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace SA
{
  class SmartThingsListenerHandle
  {
  public:
    SmartThingsListenerHandle() = default;
    static SmartThingsListenerHandle Create();
    bool operator==(const SmartThingsListenerHandle&) const = default;

    bool IsValid() const
    {
      return m_value != 0;
    }

  private:
    explicit SmartThingsListenerHandle(unsigned long value)
      : m_value(value)
    {
    }

    unsigned long m_value = 0;
  };
}

namespace SA::SmartThings::Internal
{
  constexpr size_t c_maxListeners = 64;
  constexpr size_t c_maxPendingEvents = 128;
  constexpr size_t c_maxEventBytes = 4096;
  constexpr size_t c_maxValueBytes = 256;

  struct EventTarget
  {
    String m_deviceID;
    String m_component;
    String m_key;
    bool operator==(const EventTarget&) const = default;
  };

  struct DeviceEvent
  {
    EventTarget m_target;
    String m_value;
  };

  EventTarget MakeEventTarget(const char* deviceID, const char* key, const char* component);
  String SubscriptionBody(const std::vector<String>& devices, bool creating);
  bool IsTrustedRegistrationUrl(const String& url);

  enum class SseAction
  {
    Success,
    Retry,
    Recreate,
    Suspend
  };

  SseAction ClassifySseResponse(int httpCode, bool existingSubscription);

  class EventRouter
  {
  public:
    using Handle = SmartThingsListenerHandle;
    using Callback = std::function<void(const char*)>;

    explicit EventRouter(std::function<void()> onListenersChanged = {})
      : m_onListenersChanged(std::move(onListenersChanged))
    {
    }

    Handle Register(EventTarget target, Callback callback);
    bool Unregister(Handle handle);
    bool HasListeners() const;
    void Push(DeviceEvent event);
    void Dispatch(size_t maxEvents = 16);
    std::vector<String> GetDeviceIDs() const;

  private:
    struct Listener
    {
      uint64_t m_afterSequence = 0;
      Callback m_callback;
      EventTarget m_target;
      Handle m_handle;
    };

    struct Pending
    {
      uint64_t m_sequence = 0;
      DeviceEvent m_event;
    };

    uint64_t m_sequence = 0;
    std::function<void()> m_onListenersChanged;
    std::deque<Pending> m_pending;
    std::vector<Listener> m_listeners;
    mutable SA::Mutex m_mutex;
    bool m_isDispatching = false;
  };

  class SseDecoder
  {
  public:
    using Callback = std::function<void(const std::string&, const std::string&)>;

    explicit SseDecoder(Callback callback)
      : m_callback(std::move(callback))
    {
    }

    bool Feed(char byte);

  private:
    bool FeedText(char byte);
    bool FinishLine();
    Callback m_callback;
    std::string m_line;
    std::string m_event;
    std::string m_data;
    std::string m_prefix;
    uint8_t m_skipLf : 1 = 0;
    uint8_t m_started : 1 = 0;
  };

  class SseBodyDecoder
  {
  public:
    SseBodyDecoder(bool chunked, SseDecoder::Callback callback)
      : m_sse(std::move(callback))
      , m_chunked(chunked)
    {
    }

    bool Feed(char byte);

    bool IsDone() const
    {
      return m_state == State::Done;
    }

  private:
    enum class State : uint8_t
    {
      Size,
      SizeLf,
      Data,
      DataCr,
      DataLf,
      Done
    };

    SseDecoder m_sse;
    std::string m_sizeLine;
    size_t m_remaining = 0;
    State m_state = State::Size;
    bool m_chunked = false;
  };
}
