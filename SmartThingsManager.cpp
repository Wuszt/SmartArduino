#include "SmartThingsManager.h"
#include "SmartThingsStream.h"
#include "Config.h"
#include <Preferences.h>
#include <HTTPClient.h>
#include "base64.h"
#include "Asserts.h"

namespace SA
{
  String GetOrCreateToken(NetworkClientSecure& client)
  {
    static SA::Mutex tokenMutex;
    SCOPE_LOCK(tokenMutex);

    const char* tokenKey = "token";
    const char* refreshTokenKey = "refreshToken";
    const char* expirationTimeKey = "expirationTime";

    Preferences prefs;
    prefs.begin("SmartArduino");
    ON_SCOPE_EXIT( prefs.end(); );
    const String expirationTimeStr = prefs.getString(expirationTimeKey, "0");
    time_t expirationTime = std::stoll(expirationTimeStr.c_str());
    const time_t currentTime = time(nullptr);
    const time_t timeBeforeRefresh = 60 * 10;

    if (currentTime + timeBeforeRefresh > expirationTime)
    {
      Serial.printf("[%hs] Token has expired, generating new one...\n", __FUNCTION__);
      const char* url = "https://api.smartthings.com/oauth/token";

      HTTPClient https;
      if (!https.begin(client, url)) 
      {
          Serial.printf("[%hs] Unable to connect to refresh token\n", __FUNCTION__);
          return "";
      }
      ON_SCOPE_EXIT( https.end(); );

      String authBase64;
      {
        char buffer[256];
        snprintf(buffer, sizeof(buffer), "%s:%s", SA::Config::c_clientID, SA::Config::c_clientSecret);
        authBase64 = base64::encode(buffer);
      }

      https.addHeader("Authorization", "Basic " + authBase64);
      https.addHeader("Content-Type", "application/x-www-form-urlencoded");

      char body[256];
      snprintf(body, sizeof(body), "grant_type=refresh_token&client_id=%s&refresh_token=%s", SA::Config::c_clientID, prefs.getString(refreshTokenKey, SA::Config::c_initialRefreshToken).c_str());
      const int httpCode = https.POST(body);
      if (httpCode != HTTP_CODE_OK)
      {
        Serial.printf("[%hs] POST failed, error: %d | %s | %s\n", __FUNCTION__, httpCode, https.errorToString(httpCode).c_str(), https.getString().c_str());
        return "";
      }

      const String result = https.getString();

      const StringDict dict(result.c_str(), "/root/");
      const auto newToken = dict.GetValue<const char*>("access_token");
      ASSERT(newToken);
      prefs.putString(tokenKey, *newToken);

      const auto newRefreshToken = dict.GetValue<const char*>("refresh_token");
      ASSERT(newRefreshToken);
      prefs.putString(refreshTokenKey, *newRefreshToken);

      {
        const auto lifetime = dict.GetValue<int>("expires_in");
        ASSERT(lifetime);
        char buffer[256];
        snprintf(buffer, sizeof(buffer), "%" PRId64, currentTime + *lifetime);
        prefs.putString(expirationTimeKey, buffer);
      }
    }
    else
    {
      const time_t remainingSeconds = expirationTime - (currentTime + timeBeforeRefresh);
      const time_t hours = remainingSeconds / 3600;
      const time_t minutes = remainingSeconds / 60 - hours * 60;
      const time_t seconds = remainingSeconds - hours * 3600 - minutes * 60;
      //Serial.printf("Token is valid for the next %" PRId64 "h %" PRId64 "m %" PRId64 "s \n", hours, minutes, seconds);
    }

    return prefs.getString(tokenKey, "");
  }

  SmartThingsManager::ListenerHandle::ListenerHandle(ListenerHandle&& other)
    : m_id(std::exchange(other.m_id, {}))
  {
  }

  SmartThingsManager::ListenerHandle& SmartThingsManager::ListenerHandle::operator=(ListenerHandle&& other)
  {
    if (this != &other)
    {
      ListenerHandle previous(std::move(*this));
      m_id = std::exchange(other.m_id, {});
    }

    return *this;
  }

  SmartThingsManager::ListenerHandle::~ListenerHandle()
  {
    if (IsValid())
    {
      SmartThingsManager::Get().UnregisterValueChanged(*this);
    }
  }

  SmartThingsManager::SmartThingsManager()
    : m_preUpdate(IUpdatable::Bucket::PreUpdate, [this]()
      {
        DispatchEvents();
      }, 1.0f, true)
    , m_postUpdate(IUpdatable::Bucket::PostUpdate, [this]()
      {
        FinishUpdate();
      })
  {
    ASSERT(!s_instance);
    m_preUpdate.SetUpdatesEnabled(false);
    s_instance = this;
  }

  SmartThingsManager::~SmartThingsManager()
  {
    s_instance = nullptr;
  }

  SmartThingsManager::ListenerHandle SmartThingsManager::RegisterValueChangedRaw(SmartThings::Internal::EventTarget target, SmartThings::Internal::EventRouter::Callback callback)
  {
    if (!m_stream)
    {
      m_stream = std::make_unique<SmartThings::Internal::SmartThingsStream>(GetOrCreateToken);
    }

    ListenerHandle handle(m_stream->GetRouter().Register(std::move(target), std::move(callback)));
    if (handle.IsValid())
    {
      m_preUpdate.SetUpdatesEnabled(true);
    }

    return handle;
  }

  bool SmartThingsManager::UnregisterValueChanged(ListenerHandle& handle)
  {
    if (!m_stream || !handle.IsValid() || !m_stream->GetRouter().Unregister(std::exchange(handle.m_id, {})))
    {
      return false;
    }

    m_preUpdate.SetUpdatesEnabled(m_stream->GetRouter().HasListeners());
    return true;
  }

  void SmartThingsManager::DispatchEvents()
  {
    if (m_stream)
    {
      m_stream->ProcessEvents();
    }
  }

  void SmartThingsManager::FinishUpdate()
  {
    DispatchEvents();
    m_cache.reset();
  }

  SmartThingsManager::Cache& SmartThingsManager::GetCache()
  {
    if (!m_cache.has_value())
    {
      m_cache = Cache();
      m_cache->m_client.setCACert(SA::Config::c_smartThingsRootCA);
      m_cache->m_authToken = GetOrCreateToken(m_cache->m_client);
    }

    return *m_cache;
  }

  void SmartThingsManager::SendCommand(const char* deviceID, const char* component, const char* capability, const char* command)
  {
    HTTPClient https;

    {
      char urlBuffer[256];
      snprintf(urlBuffer, sizeof(urlBuffer), "%s/devices/%s/commands", Config::c_smartThingsURL, deviceID);
      if (!https.begin(GetClient(), urlBuffer))
      {
        Serial.printf("[%hs] Unable to connect to commands\n", __FUNCTION__);
        return;
      }
    }

    ON_SCOPE_EXIT( https.end(); );

    {
      char headerBuffer[256];
      snprintf(headerBuffer, sizeof(headerBuffer), "Bearer %s", GetToken());
      https.addHeader("Authorization", headerBuffer);
    }

    https.addHeader("Content-Type", "application/json");
    const char* body = R"rl(
    {
      "commands": [
        {
          "component": "%s",
          "capability": "%s",
          "command": "%s"
        }
      ]
    }
    )rl";
  
    char bodyBuffer[512];
    snprintf(bodyBuffer, sizeof(bodyBuffer), body, component, capability, command);
    const int httpCode = https.POST(bodyBuffer);

    if (httpCode != HTTP_CODE_OK)
    {
      Serial.printf("[%hs] POST failed, error: %d | %s | %s\n", __FUNCTION__, httpCode, https.errorToString(httpCode).c_str(), https.getString().c_str());
    }
  }

  StringDict SmartThingsManager::GetDeviceStatus(const char* deviceID, bool forceDataRefresh, const char* component)
  {
    HTTPClient https;

    if (forceDataRefresh)
    {
      RefreshDevice(deviceID); 
      delay(100);
    }

    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s/devices/%s/status", Config::c_smartThingsURL, deviceID);
    if (!https.begin(GetClient(), buffer))
    {
      Serial.printf("[%hs] Unable to connect to status\n", __FUNCTION__);
      return {};
    }

    {
      char headerBuffer[256];
      snprintf(headerBuffer, sizeof(headerBuffer), "Bearer %s", GetToken());
      https.addHeader("Authorization", headerBuffer);
    }
    https.addHeader("Content-Type", "application/json");

    ON_SCOPE_EXIT( https.end(); );

    const int httpCode = https.GET();

    if (httpCode != HTTP_CODE_OK)
    {
      Serial.printf("[%hs] GET failed, error: %d | %s | %s\n", __FUNCTION__, httpCode, https.errorToString(httpCode).c_str(), https.getString().c_str());
      return {};
    }

    String payload = https.getString();
    char prefix[256];
    snprintf(prefix, sizeof(prefix), "/root/components/%s/", component);
    return StringDict(payload.c_str(), prefix);
  }

  void SmartThingsManager::RefreshDevice(const char* deviceID)
  {
    SendCommand(deviceID, "main", "refresh", "refresh");
  }

  void SmartThingsManager::SetSwitchValue(const char* deviceID, bool value)
  {
    SendCommand(deviceID, "main", "switch", value ? "on" : "off");
  }

  bool SmartThingsManager::IsSwitchEnabled(const char* deviceID, bool forceDataRefresh)
  {
    if (auto switchValue = GetDeviceValue<bool>(deviceID, "switch/switch/value", forceDataRefresh))
    {
      return *switchValue;
    }

    return false;
  }

  NetworkClientSecure& SmartThingsManager::GetClient()
  {
    return GetCache().m_client;
  }
  
  const char* SmartThingsManager::GetToken()
  {
    return GetCache().m_authToken.c_str();
  }
}