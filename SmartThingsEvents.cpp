#include "SmartThingsEvents.h"
#include "Asserts.h"
#include "Utils.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace SA
{
  SmartThingsListenerHandle SmartThingsListenerHandle::Create()
  {
    static std::atomic<unsigned long> nextHandle{0};
    unsigned long value;
    do
    {
      value = nextHandle.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    while (value == 0);

    return SmartThingsListenerHandle(value);
  }
}

namespace SA::SmartThings::Internal
{
  EventTarget MakeEventTarget(const char* deviceID, const char* key, const char* component)
  {
    ASSERT(deviceID && *deviceID);
    ASSERT(key && *key);
    ASSERT(component && *component);

    const std::string_view path(key);
    const size_t first = path.find('/');
    const size_t second = first == std::string_view::npos ? first : path.find('/', first + 1);
    ASSERT(first != 0 && first != std::string_view::npos);
    ASSERT(second != first + 1 && second != std::string_view::npos);
    ASSERT(path.substr(second) == "/value");

    return EventTarget{deviceID, component, key};
  }

  String SubscriptionBody(const std::vector<String>& devices, bool creating)
  {
    ASSERT(!devices.empty());
    ASSERT(devices.size() <= c_maxListeners);
    char bodyBuffer[4096];
    snprintf(bodyBuffer, sizeof(bodyBuffer), "%s", creating ? "{\"name\":\"SmartArduino\",\"subscriptionFilters\":[" : "{\"subscriptionFilters\":[");
    size_t offset = strlen(bodyBuffer);
    for (size_t index = 0; index < devices.size(); index += 10)
    {
      snprintf(bodyBuffer + offset, sizeof(bodyBuffer) - offset, "%s{\"type\":\"DEVICEIDS\",\"value\":[", index == 0 ? "" : ",");
      offset += strlen(bodyBuffer + offset);
      for (size_t deviceIndex = index; deviceIndex < std::min(devices.size(), index + 10); ++deviceIndex)
      {
        ASSERT(devices[deviceIndex].indexOf('"') < 0 && devices[deviceIndex].indexOf('\\') < 0);
        snprintf(bodyBuffer + offset, sizeof(bodyBuffer) - offset, "%s\"%s\"", deviceIndex == index ? "" : ",", devices[deviceIndex].c_str());
        offset += strlen(bodyBuffer + offset);
      }

      snprintf(bodyBuffer + offset, sizeof(bodyBuffer) - offset, "],\"eventType\":[\"DEVICE_EVENT\"]}");
      offset += strlen(bodyBuffer + offset);
    }

    snprintf(bodyBuffer + offset, sizeof(bodyBuffer) - offset, "]}");
    return bodyBuffer;
  }

  bool IsTrustedRegistrationUrl(const String& url)
  {
    return url.startsWith("https://api.smartthings.com/filters/") && url.indexOf('\r') < 0 && url.indexOf('\n') < 0 && url.indexOf('\\') < 0;
  }

  SseAction ClassifySseResponse(int httpCode, bool existingSubscription)
  {
    if (httpCode >= 200 && httpCode < 300)
    {
      return SseAction::Success;
    }

    if (existingSubscription && (httpCode == 403 || httpCode == 404 || httpCode == 410))
    {
      return SseAction::Recreate;
    }

    if (httpCode <= 0 || httpCode == 408 || httpCode == 429 || httpCode >= 500)
    {
      return SseAction::Retry;
    }

    return SseAction::Suspend;
  }

  EventRouter::Handle EventRouter::Register(EventTarget target, Callback callback)
  {
    ASSERT(callback);
    Handle handle;
    {
      SCOPE_LOCK(m_mutex);
      if (m_listeners.size() >= c_maxListeners)
      {
        return {};
      }

      handle = Handle::Create();
      m_listeners.push_back({m_sequence, std::move(callback), std::move(target), handle});
    }

    if (m_onListenersChanged)
    {
      m_onListenersChanged();
    }

    return handle;
  }

  bool EventRouter::Unregister(Handle handle)
  {
    Callback removed;
    {
      SCOPE_LOCK(m_mutex);
      auto it = std::find_if(m_listeners.begin(), m_listeners.end(), [handle](const Listener& listener)
      {
        return listener.m_handle == handle;
      });

      if (it == m_listeners.end())
      {
        return false;
      }

      removed = std::move(it->m_callback);
      m_listeners.erase(it);
    }

    if (m_onListenersChanged)
    {
      m_onListenersChanged();
    }

    return true;
  }

  bool EventRouter::HasListeners() const
  {
    SCOPE_LOCK(m_mutex);
    return !m_listeners.empty();
  }

  void EventRouter::Push(DeviceEvent event)
  {
    if (event.m_value.length() > c_maxValueBytes)
    {
      return;
    }

    SCOPE_LOCK(m_mutex);
    const bool hasListener = std::any_of(m_listeners.begin(), m_listeners.end(), [&event](const Listener& listener)
    {
      return listener.m_target == event.m_target;
    });

    if (!hasListener)
    {
      return;
    }

    ASSERT(m_pending.size() < c_maxPendingEvents);
    m_pending.push_back({++m_sequence, std::move(event)});
  }

  void EventRouter::Dispatch(size_t maxEvents)
  {
    if (m_isDispatching)
    {
      return;
    }

    m_isDispatching = true;
    ON_SCOPE_EXIT( m_isDispatching = false; );
    for (size_t index = 0; index < maxEvents; ++index)
    {
      Pending pending;
      std::array<Handle, c_maxListeners> handles;
      size_t handleCount = 0;
      {
        SCOPE_LOCK(m_mutex);
        if (m_pending.empty())
        {
          break;
        }

        pending = std::move(m_pending.front());
        m_pending.pop_front();
        for (const Listener& listener : m_listeners)
        {
          if (listener.m_afterSequence < pending.m_sequence && listener.m_target == pending.m_event.m_target)
          {
            handles[handleCount++] = listener.m_handle;
          }
        }
      }

      for (size_t handleIndex = 0; handleIndex < handleCount; ++handleIndex)
      {
        const Handle handle = handles[handleIndex];
        const auto matchesHandle = [handle](const Listener& listener)
        {
          return listener.m_handle == handle;
        };

        // Preserve callable state and lifetime even if it unregisters itself.
        Callback callback;
        {
          SCOPE_LOCK(m_mutex);
          auto it = std::find_if(m_listeners.begin(), m_listeners.end(), matchesHandle);
          if (it != m_listeners.end())
          {
            callback = std::move(it->m_callback);
          }
        }

        if (callback)
        {
          callback(pending.m_event.m_value.c_str());
          {
            SCOPE_LOCK(m_mutex);
            auto it = std::find_if(m_listeners.begin(), m_listeners.end(), matchesHandle);
            if (it != m_listeners.end())
            {
              it->m_callback = std::move(callback);
            }
          }
        }
      }
    }
  }

  std::vector<String> EventRouter::GetDeviceIDs() const
  {
    SCOPE_LOCK(m_mutex);
    std::vector<String> devices;
    for (const Listener& listener : m_listeners)
    {
      devices.push_back(listener.m_target.m_deviceID);
    }

    std::sort(devices.begin(), devices.end());
    devices.erase(std::unique(devices.begin(), devices.end()), devices.end());
    return devices;
  }

  bool SseDecoder::Feed(char byte)
  {
    if (m_started)
    {
      return FeedText(byte);
    }

    m_prefix += byte;
    constexpr unsigned char bom[] = {0xef, 0xbb, 0xbf};
    if (static_cast<unsigned char>(byte) == bom[m_prefix.size() - 1])
    {
      if (m_prefix.size() == 3)
      {
        m_prefix.clear();
        m_started = true;
      }

      return true;
    }

    m_started = true;
    for (char c : m_prefix)
    {
      if (!FeedText(c))
      {
        return false;
      }
    }

    m_prefix.clear();
    return true;
  }

  bool SseDecoder::FeedText(char byte)
  {
    if (m_skipLf)
    {
      m_skipLf = false;
      if (byte == '\n')
      {
        return true;
      }
    }

    if (byte == '\r' || byte == '\n')
    {
      m_skipLf = byte == '\r';
      return FinishLine();
    }

    if (m_line.size() >= c_maxEventBytes)
    {
      return false;
    }

    m_line += byte;
    return true;
  }

  bool SseDecoder::FinishLine()
  {
    const std::string_view line(m_line);
    ON_SCOPE_EXIT( m_line.clear(); );
    if (line.empty())
    {
      if (!m_data.empty())
      {
        m_data.pop_back();
        m_callback(m_event.empty() ? "message" : m_event, m_data);
      }

      m_event.clear();
      m_data.clear();
      return true;
    }

    if (line.front() == ':')
    {
      return true;
    }

    const size_t colon = line.find(':');
    const auto field = line.substr(0, colon);
    std::string_view value = line.substr(colon == std::string_view::npos ? line.size() : colon + 1);
    if (!value.empty() && value.front() == ' ')
    {
      value.remove_prefix(1);
    }

    if (field == "event")
    {
      if (value.size() > 64)
      {
        return false;
      }

      m_event.assign(value.data(), value.size());
    }
    else if (field == "data")
    {
      if (m_data.size() + value.size() + 1 > c_maxEventBytes)
      {
        return false;
      }

      m_data.append(value.data(), value.size());
      m_data += '\n';
    }

    return true;
  }

  bool SseBodyDecoder::Feed(char byte)
  {
    if (!m_chunked)
    {
      return m_sse.Feed(byte);
    }

    switch (m_state)
    {
      case State::Size:
        if (byte == '\r')
        {
          m_state = State::SizeLf;
        }
        else
        {
          if (m_sizeLine.size() >= 64 || byte == '\n')
          {
            return false;
          }

          m_sizeLine += byte;
        }

        return true;
      case State::SizeLf:
      {
        if (byte != '\n' || m_sizeLine.empty())
        {
          return false;
        }

        const auto size = std::string_view(m_sizeLine).substr(0, m_sizeLine.find(';'));
        if (size.empty() || size.size() > 8)
        {
          return false;
        }

        m_remaining = 0;
        for (char c : size)
        {
          unsigned digit;
          if (c >= '0' && c <= '9')
          {
            digit = c - '0';
          }
          else if (c >= 'a' && c <= 'f')
          {
            digit = c - 'a' + 10;
          }
          else if (c >= 'A' && c <= 'F')
          {
            digit = c - 'A' + 10;
          }
          else
          {
            return false;
          }

          m_remaining = (m_remaining << 4) + digit;
        }

        m_sizeLine.clear();
        m_state = m_remaining ? State::Data : State::Done;
        return true;
      }

      case State::Data:
        if (!m_sse.Feed(byte))
        {
          return false;
        }

        if (--m_remaining == 0)
        {
          m_state = State::DataCr;
        }

        return true;
      case State::DataCr:
        if (byte != '\r')
        {
          return false;
        }

        m_state = State::DataLf;
        return true;
      case State::DataLf:
        if (byte != '\n')
        {
          return false;
        }

        m_state = State::Size;
        return true;
      case State::Done:
        return true;
    }

    ASSERT(false);
    return false;
  }
}
