#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include "UpdateManager.h"
#include "Asserts.h"
#include "Utils.h"
#include <Arduino.h>

namespace SA
{
  static bool IsEarlier(unsigned long lhs, unsigned long rhs)
  {
    return static_cast<int32_t>(lhs - rhs) < 0;
  }

  IUpdatable::IUpdatable(Bucket bucket, bool wakeScheduler)
  {
    UpdateManager::Get().Register(*this, bucket, wakeScheduler);
  }

  IUpdatable::~IUpdatable()
  {
    UpdateManager::Get().Unregister(*this);
  }

  void IUpdatable::SetUpdatesEnabled(bool enabled)
  {
    UpdateManager::Get().SetUpdatesEnabled(*this, enabled);
  }

  CallbackUpdatable::CallbackUpdatable(Bucket bucket, std::function<void()> callback, float interval, bool wakeScheduler)
    : IUpdatable(bucket, wakeScheduler)
    , m_callback(std::move(callback))
    , m_interval(interval)
  {
    ASSERT(m_callback);
  }

  void UpdateManager::Update()
  {
    ASSERT(!m_updating);
    m_updating = true;
    ON_SCOPE_EXIT( m_updating = false; );
    std::vector<std::string> updatedNames;
    for (Bucket& bucket : m_buckets)
    {
      for (Entry& entry : bucket)
      {
        if (!entry.IsActive())
        {
            continue;
        }

        if (IsEarlier(millis(), entry.m_nextUpdateTimestamp))
        {
          break;
        }

        if (const char* name = entry.m_updatable->GetName())
        {
          updatedNames.emplace_back(name);
        }

        entry.m_updatable->Update();
        if (entry.IsActive())
        {
          const unsigned long finishedAt = millis();
          const float seconds = entry.m_updatable->GetInterval();
          entry.m_nextUpdateTimestamp = finishedAt + static_cast<unsigned long>(seconds * 1000.0f);
        }
      }
    }

    for (const PendingRegistration& registration : m_pendingRegistrations)
    {
      if (registration.m_entry.m_updatable)
      {
        GetBucket(registration.m_bucket).push_back(registration.m_entry);
      }
    }

    m_pendingRegistrations.clear();
    for (Bucket& bucket : m_buckets)
    {
      RemoveUnregistered(bucket);
      for (Entry& entry : bucket)
      {
        entry.m_enablePending = false;
      }

      std::ranges::sort(bucket, IsScheduledBefore);
    }

    const bool logPass = !updatedNames.empty() || !m_loggedIdle;
    m_loggedIdle = updatedNames.empty();
    if (logPass)
    {
      Serial.print("Updated updatables: ");
      if (updatedNames.empty())
      {
        Serial.println("none");
      }
      else
      {
        for (size_t index = 0; index < updatedNames.size(); ++index)
        {
          if (index > 0)
          {
            Serial.print(", ");
          }

          Serial.print(updatedNames[index].c_str());
        }

        Serial.println();
      }
    }
  }

  bool UpdateManager::IsScheduledBefore(const Entry& lhs, const Entry& rhs)
  {
    return lhs.m_enabled && (!rhs.m_enabled || IsEarlier(lhs.m_nextUpdateTimestamp, rhs.m_nextUpdateTimestamp));
  }

  std::pair<UpdateManager::Bucket&, UpdateManager::Entry&> UpdateManager::FindEntry(const IUpdatable& updatable)
  {
    for (Bucket& bucket : m_buckets)
    {
      const auto entry = std::ranges::find(bucket, &updatable, &Entry::m_updatable);
      if (entry != bucket.end())
      {
        return {bucket, *entry};
      }
    }

    for (PendingRegistration& registration : m_pendingRegistrations)
    {
      if (registration.m_entry.m_updatable == &updatable)
      {
        return {GetBucket(registration.m_bucket), registration.m_entry};
      }
    }

    ASSERT(false);
  }

  void UpdateManager::Register(IUpdatable& updatable, IUpdatable::Bucket bucket, bool wakeScheduler)
  {
    const Entry entry{&updatable, millis(), wakeScheduler};
    if (m_updating)
    {
      m_pendingRegistrations.push_back({bucket, entry});
      return;
    }

    Bucket& entries = GetBucket(bucket);
    const auto position = std::ranges::upper_bound(entries, entry, IsScheduledBefore);
    entries.insert(position, entry);
  }

  void UpdateManager::Unregister(IUpdatable& updatable)
  {
    auto [bucket, entry] = FindEntry(updatable);
    if (m_updating)
    {
      entry.m_updatable = nullptr;
    }
    else
    {
      bucket.erase(bucket.begin() + (&entry - bucket.data()));
    }
  }

  void UpdateManager::RemoveUnregistered(Bucket& bucket)
  {
    const auto removed = std::ranges::remove(bucket, nullptr, &Entry::m_updatable);
    bucket.erase(removed.begin(), removed.end());
  }

  void UpdateManager::SetUpdatesEnabled(IUpdatable& updatable, bool enabled)
  {
    auto [bucket, entry] = FindEntry(updatable);
    if (entry.m_enabled == enabled)
    {
      return;
    }

    entry.m_enabled = enabled;
    entry.m_enablePending = enabled && m_updating;
    if (enabled)
    {
      entry.m_nextUpdateTimestamp = millis();
    }

    if (!m_updating)
    {
      std::ranges::sort(bucket, IsScheduledBefore);
    }
  }

  unsigned long UpdateManager::GetNextUpdateTimestamp() const
  {
    std::optional<unsigned long> timestamp;
    for (const Bucket& bucket : m_buckets)
    {
      for (const Entry& entry : bucket)
      {
        if (!entry.IsActive() || !entry.m_wakeScheduler)
        {
          continue;
        }

        if (!timestamp || IsEarlier(entry.m_nextUpdateTimestamp, *timestamp))
        {
          timestamp = entry.m_nextUpdateTimestamp;
        }

        break;
      }
    }

    ASSERT(timestamp);
    return *timestamp;
  }
}
