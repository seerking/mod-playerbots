/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GROUPCOORDINATION_H
#define PLAYERBOTS_GROUPCOORDINATION_H

#include "Common.h"
#include "GameTime.h"
#include <unordered_map>

/**
 * Lightweight group-level reservation & watchdog helper for dungeon-generic AI.
 * Solves two Tianlan pain points without touching core scheduler code:
 *   1. Duplicate interrupts (two melee burning kicks on the same cast)
 *   2. Overhealing (two healers casting big heals on the same low-HP ally)
 * Every entry self-expires via TTL watchdog so stunned/feared/DC'd bots never deadlock.
 */
namespace GenericGroupCoord
{
    struct Reservation
    {
        uint64 ownerGuid = 0;
        uint32 expireMs = 0;
    };

    inline bool TryReserve(std::unordered_map<uint64, Reservation>& table, uint64 targetKey, uint64 botKey, uint32 ttlMs)
    {
        uint32 const nowMs = getMSTime();
        auto it = table.find(targetKey);
        if (it != table.end())
        {
            // Watchdog: expired lock automatically clears so no stale state survives CC/phase changes.
            if (it->second.ownerGuid == botKey || nowMs >= it->second.expireMs)
            {
                it->second = { botKey, nowMs + ttlMs };
                return true;
            }
            return false;
        }
        table[targetKey] = { botKey, nowMs + ttlMs };
        return true;
    }

    inline bool IsReservedByOther(std::unordered_map<uint64, Reservation> const& table, uint64 targetKey, uint64 botKey)
    {
        auto it = table.find(targetKey);
        if (it == table.end())
            return false;
        uint32 const nowMs = getMSTime();
        if (nowMs >= it->second.expireMs)
            return false;
        return it->second.ownerGuid != botKey;
    }

    inline std::unordered_map<uint64, Reservation>& InterruptLocks()
    {
        static std::unordered_map<uint64, Reservation> locks;
        return locks;
    }

    inline std::unordered_map<uint64, Reservation>& HealLocks()
    {
        static std::unordered_map<uint64, Reservation> locks;
        return locks;
    }

    // Reserve an enemy cast for interrupt (default 1.5s TTL watchdog).
    inline bool TryReserveInterrupt(uint64 targetGuid, uint64 botGuid, uint32 ttlMs = 1500)
    {
        return TryReserve(InterruptLocks(), targetGuid, botGuid, ttlMs);
    }

    inline bool IsInterruptReservedByOther(uint64 targetGuid, uint64 botGuid)
    {
        return IsReservedByOther(InterruptLocks(), targetGuid, botGuid);
    }

    // Reserve an ally heal (default 2.0s TTL watchdog).
    inline bool TryReserveHeal(uint64 allyGuid, uint64 botGuid, uint32 ttlMs = 2000)
    {
        return TryReserve(HealLocks(), allyGuid, botGuid, ttlMs);
    }

    inline bool IsHealReservedByOther(uint64 allyGuid, uint64 botGuid)
    {
        return IsReservedByOther(HealLocks(), allyGuid, botGuid);
    }
}

#endif
