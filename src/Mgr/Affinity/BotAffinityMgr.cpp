/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#include "BotAffinityMgr.h"

#include <algorithm>

#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Log.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotsDatabase.h"
#include "Random.h"

uint64 BotAffinityMgr::MakeKey(uint32 playerGuid, uint32 botGuid)
{
    return (static_cast<uint64>(playerGuid) << 32) | static_cast<uint64>(botGuid);
}

uint8 BotAffinityMgr::GetTier(int32 affinity)
{
    if (affinity < 0)
        return 0;
    if (affinity < 100)
        return 1;
    if (affinity < 300)
        return 2;
    if (affinity < 700)
        return 3;
    return 4;
}

char const* BotAffinityMgr::GetTierName(uint8 tier)
{
    switch (tier)
    {
        case 0:
            return "嫌弃";
        case 1:
            return "陌生";
        case 2:
            return "友善";
        case 3:
            return "信赖";
        case 4:
            return "挚友";
        default:
            return "陌生";
    }
}

uint8 BotAffinityMgr::GetPersonality(uint32 botGuid) { return static_cast<uint8>(botGuid % 5); }

char const* BotAffinityMgr::GetPersonalityName(uint8 personality)
{
    switch (personality)
    {
        case 0:
            return "话痨";
        case 1:
            return "高冷";
        case 2:
            return "傲娇";
        case 3:
            return "暖心";
        case 4:
            return "财迷";
        default:
            return "暖心";
    }
}

void BotAffinityMgr::LoadAll()
{
    LoadSlots();
    LoadTemplates();
    LoadGifts();
    LoadAffinityCache();
}

void BotAffinityMgr::LoadSlots()
{
    std::unordered_map<std::string, std::vector<std::string>> loaded;
    QueryResult result = PlayerbotsDatabase.Query("SELECT `slot_name`, `value` FROM `bot_chat_slot`");
    uint32 count = 0;
    if (result)
    {
        do
        {
            Field* fields = result->Fetch();
            loaded[fields[0].Get<std::string>()].push_back(fields[1].Get<std::string>());
            ++count;
        } while (result->NextRow());
    }

    std::lock_guard<std::mutex> lock(_mutex);
    _slots.swap(loaded);
    LOG_INFO("playerbots", "Loaded {} bot_chat_slot entries across {} slots.", count, _slots.size());
}

void BotAffinityMgr::LoadTemplates()
{
    std::unordered_map<std::string, std::vector<BotChatTemplate>> loaded;
    QueryResult result = PlayerbotsDatabase.Query(
        "SELECT `scene`, `affinity_tier`, `class_mask`, `faction`, `weight`, `text` FROM `bot_chat_template`");
    uint32 count = 0;
    if (result)
    {
        do
        {
            Field* fields = result->Fetch();
            BotChatTemplate tpl;
            std::string scene = fields[0].Get<std::string>();
            tpl.tier = fields[1].Get<uint8>();
            tpl.classMask = fields[2].Get<uint32>();
            tpl.faction = fields[3].Get<uint8>();
            tpl.weight = fields[4].Get<uint16>();
            tpl.text = fields[5].Get<std::string>();
            loaded[scene].push_back(std::move(tpl));
            ++count;
        } while (result->NextRow());
    }

    std::lock_guard<std::mutex> lock(_mutex);
    _templatesByScene.swap(loaded);
    LOG_INFO("playerbots", "Loaded {} bot_chat_template entries across {} scenes.", count, _templatesByScene.size());
}

void BotAffinityMgr::LoadGifts()
{
    std::vector<BotAffinityGift> loaded;
    QueryResult result = PlayerbotsDatabase.Query(
        "SELECT `id`, `min_affinity`, `item_entry`, `item_count`, `money_copper`, `chance`, `cooldown_sec` "
        "FROM `bot_affinity_gift` WHERE `enabled` = 1");
    if (result)
    {
        do
        {
            Field* fields = result->Fetch();
            BotAffinityGift gift;
            gift.id = fields[0].Get<uint32>();
            gift.minAffinity = fields[1].Get<int32>();
            gift.itemEntry = fields[2].Get<uint32>();
            gift.itemCount = fields[3].Get<uint32>();
            gift.moneyCopper = fields[4].Get<uint32>();
            gift.chance = fields[5].Get<float>();
            gift.cooldownSec = fields[6].Get<uint32>();
            loaded.push_back(gift);
        } while (result->NextRow());
    }

    std::lock_guard<std::mutex> lock(_mutex);
    _gifts.swap(loaded);
    LOG_INFO("playerbots", "Loaded {} bot_affinity_gift entries.", _gifts.size());
}

void BotAffinityMgr::LoadAffinityCache()
{
    std::unordered_map<uint64, BotAffinityEntry> loaded;
    QueryResult result = PlayerbotsDatabase.Query(
        "SELECT `player_guid`, `bot_guid`, `affinity`, `memory_flags`, `last_event`, `last_gift_time` "
        "FROM `bot_affinity`");
    if (result)
    {
        do
        {
            Field* fields = result->Fetch();
            uint32 playerGuid = fields[0].Get<uint32>();
            uint32 botGuid = fields[1].Get<uint32>();
            BotAffinityEntry entry;
            entry.affinity = fields[2].Get<int32>();
            entry.memoryFlags = fields[3].Get<uint32>();
            entry.lastEvent = fields[4].Get<std::string>();
            entry.lastGiftTime = fields[5].Get<uint64>();
            loaded[MakeKey(playerGuid, botGuid)] = std::move(entry);
        } while (result->NextRow());
    }

    std::lock_guard<std::mutex> lock(_mutex);
    _affinityMap.swap(loaded);
    LOG_INFO("playerbots", "Loaded {} bot_affinity records into memory cache.", _affinityMap.size());
}

BotAffinityEntry BotAffinityMgr::GetEntry(uint32 playerGuid, uint32 botGuid) const
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _affinityMap.find(MakeKey(playerGuid, botGuid));
    if (it != _affinityMap.end())
        return it->second;
    return BotAffinityEntry{};
}

int32 BotAffinityMgr::GetAffinity(uint32 playerGuid, uint32 botGuid) const
{
    return GetEntry(playerGuid, botGuid).affinity;
}

void BotAffinityMgr::AddAffinity(uint32 playerGuid, uint32 botGuid, int32 delta, std::string const& eventTag,
                                 uint32 memoryBit, bool forceFlush)
{
    if (!sPlayerbotAIConfig.AffinityEnable || playerGuid == 0 || botGuid == 0 || playerGuid == botGuid)
        return;

    uint64 now = static_cast<uint64>(GameTime::GetGameTime().count());
    BotAffinityEntry updated;
    bool shouldFlush = forceFlush;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        uint64 key = MakeKey(playerGuid, botGuid);
        if (eventTag == "kill" && delta > 0)
        {
            uint32 day = static_cast<uint32>(now / 86400);
            auto& cap = _dailyKillCap[key];
            if (cap.first != day)
            {
                cap.first = day;
                cap.second = 0;
            }
            if (cap.second >= 50)
                return;
            cap.second += delta;
        }
        BotAffinityEntry& entry = _affinityMap[key];
        entry.affinity = std::clamp(entry.affinity + delta, -500, 5000);
        entry.memoryFlags |= memoryBit;
        entry.lastEvent = eventTag.substr(0, 32);
        updated = entry;
        if (!forceFlush)
        {
            int32& pending = _pendingDelta[key];
            pending += std::abs(delta);
            if (pending >= 5)
            {
                pending = 0;
                shouldFlush = true;
            }
        }
        else
        {
            _pendingDelta.erase(key);
        }
    }

    if (!shouldFlush)
        return;

    std::string escapedEvent;
    escapedEvent.reserve(updated.lastEvent.size());
    for (unsigned char c : updated.lastEvent)
    {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
            escapedEvent.push_back(static_cast<char>(c));
    }
    PlayerbotsDatabase.Execute(
        "INSERT INTO `bot_affinity` (`player_guid`, `bot_guid`, `affinity`, `memory_flags`, `last_event`, "
        "`last_gift_time`, `updated_at`) VALUES ({}, {}, {}, {}, '{}', {}, {}) "
        "ON DUPLICATE KEY UPDATE `affinity` = VALUES(`affinity`), `memory_flags` = VALUES(`memory_flags`), "
        "`last_event` = VALUES(`last_event`), `updated_at` = VALUES(`updated_at`)",
        playerGuid, botGuid, updated.affinity, updated.memoryFlags, escapedEvent, updated.lastGiftTime, now);
}

void BotAffinityMgr::ExpandSlots(std::string& text, std::map<std::string, std::string> const& runtimeVars) const
{
    // Caller must hold _mutex.
    size_t pos = 0;
    uint32 guard = 0;
    while (guard < 16 && (pos = text.find('{', pos)) != std::string::npos)
    {
        size_t end = text.find('}', pos + 1);
        if (end == std::string::npos)
            break;

        std::string key = text.substr(pos + 1, end - pos - 1);
        std::string replacement;
        auto varIt = runtimeVars.find(key);
        if (varIt != runtimeVars.end())
        {
            replacement = varIt->second;
        }
        else
        {
            auto slotIt = _slots.find(key);
            if (slotIt != _slots.end() && !slotIt->second.empty())
                replacement = slotIt->second[urand(0, static_cast<uint32>(slotIt->second.size() - 1))];
        }

        if (!replacement.empty())
        {
            text.replace(pos, end - pos + 1, replacement);
            pos += replacement.size();
        }
        else
        {
            pos = end + 1;
        }
        ++guard;
    }
}

std::string BotAffinityMgr::RenderLine(std::string const& scene, uint8 tier, uint8 botClass, uint8 faction,
                                       std::map<std::string, std::string> const& runtimeVars) const
{
    if (!sPlayerbotAIConfig.HumanizeChatEnable)
        return "";

    std::lock_guard<std::mutex> lock(_mutex);
    auto sceneIt = _templatesByScene.find(scene);
    if (sceneIt == _templatesByScene.end() || sceneIt->second.empty())
        return "";

    uint32 classMaskBit = botClass > 0 ? (1u << (botClass - 1)) : 0u;
    std::vector<BotChatTemplate const*> candidates;
    for (BotChatTemplate const& tpl : sceneIt->second)
    {
        if (tpl.tier != tier && tpl.tier != 5)
            continue;
        if (tpl.classMask != 0 && (tpl.classMask & classMaskBit) == 0)
            continue;
        if (tpl.faction != 0 && tpl.faction != faction)
            continue;
        candidates.push_back(&tpl);
    }

    if (candidates.empty())
    {
        for (BotChatTemplate const& tpl : sceneIt->second)
            candidates.push_back(&tpl);
    }

    if (candidates.empty())
        return "";

    BotChatTemplate const* chosen = candidates[urand(0, static_cast<uint32>(candidates.size() - 1))];
    std::string out = chosen->text;
    ExpandSlots(out, runtimeVars);
    return out;
}

bool BotAffinityMgr::CanBotSpeak(uint32 botGuid, uint32 nowSec) const
{
    if (!sPlayerbotAIConfig.HumanizeChatEnable)
        return false;

    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _lastSpeakTime.find(botGuid);
    if (it == _lastSpeakTime.end())
        return true;
    return nowSec >= it->second + sPlayerbotAIConfig.HumanizeChatCooldownSec;
}

void BotAffinityMgr::MarkBotSpoke(uint32 botGuid, uint32 nowSec)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _lastSpeakTime[botGuid] = nowSec;
}

bool BotAffinityMgr::TryPickGift(uint32 playerGuid, uint32 botGuid, uint32 nowSec, BotAffinityGift& outGift)
{
    if (!sPlayerbotAIConfig.AffinityEnable || !sPlayerbotAIConfig.AffinityGiftEnable)
        return false;

    std::lock_guard<std::mutex> lock(_mutex);
    if (_gifts.empty())
        return false;

    auto it = _affinityMap.find(MakeKey(playerGuid, botGuid));
    if (it == _affinityMap.end())
        return false;

    BotAffinityEntry& entry = it->second;
    for (BotAffinityGift const& gift : _gifts)
    {
        if (entry.affinity < gift.minAffinity)
            continue;
        if (nowSec < entry.lastGiftTime + gift.cooldownSec)
            continue;
        if (frand(0.0f, 100.0f) <= gift.chance)
        {
            entry.lastGiftTime = nowSec;
            outGift = gift;
            PlayerbotsDatabase.Execute(
                "UPDATE `bot_affinity` SET `last_gift_time` = {}, `updated_at` = {} "
                "WHERE `player_guid` = {} AND `bot_guid` = {}",
                nowSec, nowSec, playerGuid, botGuid);
            return true;
        }
    }

    return false;
}

bool BotAffinityMgr::EnqueueLlmRequest(BotLlmChatRequest const& req)
{
    if (!sPlayerbotAIConfig.LlmChatEnable)
        return false;

    std::lock_guard<std::mutex> lock(_mutex);
    if (_llmQueue.size() >= sPlayerbotAIConfig.LlmChatMaxQueueSize)
        return false;

    _llmQueue.push_back(req);
    return true;
}

std::vector<BotLlmChatRequest> BotAffinityMgr::DrainLlmRequests(uint32 maxCount)
{
    std::vector<BotLlmChatRequest> out;
    std::lock_guard<std::mutex> lock(_mutex);
    if (_llmQueue.empty())
        return out;

    size_t count = std::min(static_cast<size_t>(maxCount), _llmQueue.size());
    out.insert(out.end(), _llmQueue.begin(), _llmQueue.begin() + count);
    _llmQueue.erase(_llmQueue.begin(), _llmQueue.begin() + count);
    return out;
}
