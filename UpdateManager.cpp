#include <limits>
#include <algorithm>
#include <string>
#include "UpdateManager.h"
#include <Arduino.h>

namespace SA
{
  IUpdatable::IUpdatable(Bucket bucket)
  {
    UpdateManager::Get().Register(*this, bucket);
  }

  IUpdatable::~IUpdatable()
  {
    UpdateManager::Get().Unregister(*this);
  }

  void UpdateManager::Update()
  {
    std::vector< std::string > updatedNames;
    Bucket currentBucket;

    for (Bucket& bucket : m_buckets)
    {
      currentBucket = bucket;
      for (const Entry& entry : currentBucket)
      {
        if (millis() < entry.m_nextUpdateTimestamp)
        {
          break;
        }

        if (std::ranges::find(bucket, entry.m_updatable, &Entry::m_updatable) == bucket.end())
        {
          continue;
        }

        updatedNames.push_back(entry.m_updatable->GetName());
        entry.m_updatable->Update();
        const unsigned long finishedAt = millis();

        // The callback may have changed the bucket or unregistered itself.
        const auto liveEntry = std::ranges::find(bucket, entry.m_updatable, &Entry::m_updatable);
        if (liveEntry != bucket.end())
        {
          liveEntry->m_updateFinishedAt = finishedAt;
        }
      }
    }

    for (Bucket& bucket : m_buckets)
    {
      for (Entry& entry : bucket)
      {
        if (entry.m_updateFinishedAt)
        {
          entry.m_nextUpdateTimestamp = *entry.m_updateFinishedAt + entry.m_updatable->GetInterval();
          entry.m_updateFinishedAt.reset();
        }
      }

      std::ranges::sort(bucket, {}, &Entry::m_nextUpdateTimestamp);
    }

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

  void UpdateManager::Register( IUpdatable& updatable, IUpdatable::Bucket bucket )
  {
    Bucket& entries = m_buckets[static_cast<uint8_t>(bucket)];
    const unsigned long timestamp = millis() + random(10 * 1000, 120 * 1000);
    const auto position = std::ranges::upper_bound(entries, timestamp, {}, &Entry::m_nextUpdateTimestamp);
    entries.insert(position, Entry{&updatable, timestamp});
  }

  void UpdateManager::Unregister( IUpdatable& updatable )
  {
      for ( Bucket& bucket : m_buckets )
      {
          for ( int entryIndex = 0; entryIndex < bucket.size(); ++entryIndex )
          {
              const Entry& entry = bucket[ entryIndex ];
              if ( entry.m_updatable == &updatable )
              {
                  bucket.erase( bucket.begin() + entryIndex );
                  return;
              }
          }
      }
  }

  unsigned long UpdateManager::GetNextUpdateTimestamp() const
  {
    unsigned long timestamp = std::numeric_limits<unsigned long>::max();

    for ( const Bucket& bucket : m_buckets )
    {
        if ( !bucket.empty() )
        {
            timestamp = std::min( timestamp, bucket[ 0 ].m_nextUpdateTimestamp );
        }
    }

    return timestamp;
  }
}