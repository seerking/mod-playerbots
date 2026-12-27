/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_BOTAFFINITYMGR_H
#define _PLAYERBOT_BOTAFFINITYMGR_H

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "Common.h"
#include "Define.h"

struct BotAffinityEntry
{
    int32 affinity = 0;
    uint32 memoryFlags = 0;
    std::string lastEvent;
    uint64 lastGiftTime = 0;
};

struct BotAffinityGift
{
    uint32 id = 0;
    int32 minAffinity = 300;
    uint32 itemEntry = 0;
    uint32 itemCount = 1;
    uint32 moneyCopper = 0;
    float chance = 5.0f;
    uint32 cooldownSec = 86400;
};

struct BotChatTemplate
{
    uint8 tier = 1;
    uint32 classMask = 0;
    uint8 faction = 0;
    uint16 weight = 100;
    std::string text;
};

struct BotLlmChatRequest
{
    uint32 playerGuid = 0;
    uint32 botGuid = 0;
    uint8 affinityTier = 1;
    uint8 personality = 0;
    std::string scene;
    std::string playerMessage;
    std::string botName;
};

class BotAffinityMgr
{
public:
    static BotAffinityMgr& instance()
    {
        static BotAffinityMgr instance;
        return instance;
    }

    // Called once on world startup; loads slots, templates, gifts, and cached affinity rows into memory.
    void LoadAll();

    // Thread-safe in-memory lookup (zero DB queries on map threads).
    BotAffinityEntry GetEntry(uint32 playerGuid, uint32 botGuid) const;
    int32 GetAffinity(uint32 playerGuid, uint32 botGuid) const;

    static uint8 GetTier(int32 affinity);
    static char const* GetTierName(uint8 tier);
    static uint8 GetPersonality(uint32 botGuid);
    static char const* GetPersonalityName(uint8 personality);

    // Updates in-memory cache and queues an async upsert to acore_playerbots.bot_affinity.
    // When forceFlush is false, minor deltas are throttled to flush every 5 points to reduce DB writes.
    void AddAffinity(uint32 playerGuid, uint32 botGuid, int32 delta, std::string const& eventTag, uint32 memoryBit = 0,
                     bool forceFlush = true);

    // Selects a humanized template for (scene, tier) and expands {slot} placeholders.
    std::string RenderLine(std::string const& scene, uint8 tier, uint8 botClass, uint8 faction,
                           std::map<std::string, std::string> const& runtimeVars) const;

    // Simple per-bot anti-spam cooldown in seconds.
    bool CanBotSpeak(uint32 botGuid, uint32 nowSec) const;
    void MarkBotSpoke(uint32 botGuid, uint32 nowSec);

    // Picks an eligible gift when cooldown and chance pass. Updates lastGiftTime asynchronously if chosen.
    bool TryPickGift(uint32 playerGuid, uint32 botGuid, uint32 nowSec, BotAffinityGift& outGift);

    // Phase 5 optional async LLM queue (non-blocking on map threads).
    bool EnqueueLlmRequest(BotLlmChatRequest const& req);
    std::vector<BotLlmChatRequest> DrainLlmRequests(uint32 maxCount);

private:
    BotAffinityMgr() = default;
    ~BotAffinityMgr() = default;

    BotAffinityMgr(BotAffinityMgr const&) = delete;
    BotAffinityMgr& operator=(BotAffinityMgr const&) = delete;

    static uint64 MakeKey(uint32 playerGuid, uint32 botGuid);
    void ExpandSlots(std::string& text, std::map<std::string, std::string> const& runtimeVars) const;

    void LoadSlots();
    void LoadTemplates();
    void LoadGifts();
    void LoadAffinityCache();

    mutable std::mutex _mutex;
    std::unordered_map<uint64, BotAffinityEntry> _affinityMap;
    std::unordered_map<uint64, int32> _pendingDelta;
    std::unordered_map<uint64, std::pair<uint32, int32>> _dailyKillCap;
    std::unordered_map<std::string, std::vector<std::string>> _slots;
    std::unordered_map<std::string, std::vector<BotChatTemplate>> _templatesByScene;
    std::vector<BotAffinityGift> _gifts;
    std::unordered_map<uint32, uint32> _lastSpeakTime;
    std::vector<BotLlmChatRequest> _llmQueue;
};

#define sBotAffinityMgr BotAffinityMgr::instance()

#endif
