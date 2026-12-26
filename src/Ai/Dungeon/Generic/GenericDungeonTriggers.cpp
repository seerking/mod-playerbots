/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericDungeonTriggers.h"
#include "GameTime.h"
#include "GroupCoordination.h"
#include "Playerbots.h"
#include <unordered_map>

bool GenericAvoidAoeTrigger::IsActive()
{
    if (!bot->IsInCombat())
        return false;

    // Defer to existing ground-hazard/AoE detection values when available.
    return AI_VALUE(bool, "has area debuff") || AI_VALUE(bool, "under attack");
}

bool GenericPriorityAddTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot) || botAI->IsHeal(bot))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    // Skull (icon 8) or Cross (icon 7) marked target takes priority.
    ObjectGuid skull = group->GetTargetIcon(7);
    if (!skull.IsEmpty() && bot->GetTarget() != skull)
        return true;

    return false;
}

bool GenericHealerEmergencyTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsHeal(bot))
        return false;

    Unit* lowest = AI_VALUE(Unit*, "party member to heal");
    if (!lowest || !lowest->IsAlive() || lowest->GetHealthPct() >= 35.0f)
        return false;

    return !GenericGroupCoord::IsHealReservedByOther(lowest->GetGUID().GetRawValue(), bot->GetGUID().GetRawValue());
}

bool GenericHealerDispelTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsHeal(bot))
        return false;

    return AI_VALUE(Unit*, "party member to dispel") != nullptr;
}

bool GenericTankFaceAwayTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsTank(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    return target->GetVictim() == bot && bot->HasUnitState(UNIT_STATE_IN_FLIGHT) == false;
}

bool GenericTankTauntSwapTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsTank(bot))
        return false;

    // 1. Check current target first.
    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive())
    {
        Unit* victim = target->GetVictim();
        if (victim && victim != bot && victim->ToPlayer() && !botAI->IsTank(victim->ToPlayer()))
            return true;
    }

    // 2. Throttled (1s) scan of nearby attackers within 30 yards (Tianlan paladin_1 findOTEnemy pattern).
    static std::unordered_map<uint64, std::pair<uint32, bool>> otScanCache;
    uint64 const botKey = bot->GetGUID().GetRawValue();
    uint32 const nowMs = getMSTime();
    auto it = otScanCache.find(botKey);
    if (it != otScanCache.end() && getMSTimeDiff(it->second.first, nowMs) < 1000)
        return it->second.second;

    bool foundOt = false;
    GuidVector attackers = AI_VALUE(GuidVector, "attackers");
    for (ObjectGuid const& guid : attackers)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (!enemy || !enemy->IsAlive() || bot->GetDistance(enemy) > 30.0f)
            continue;

        Unit* victim = enemy->GetVictim();
        if (victim && victim != bot && victim->IsAlive() && victim->ToPlayer() && !botAI->IsTank(victim->ToPlayer()))
        {
            foundOt = true;
            break;
        }
    }

    otScanCache[botKey] = { nowMs, foundOt };
    return foundOt;
}

bool GenericInterruptTrigger::IsActive()
{
    if (!bot->IsInCombat())
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || !target->IsNonMeleeSpellCast(false))
        return false;

    return !GenericGroupCoord::IsInterruptReservedByOther(target->GetGUID().GetRawValue(), bot->GetGUID().GetRawValue());
}

bool GenericTankMultiTargetRotateTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsTank(bot))
        return false;

    // Only rotate when multiple enemies are engaged nearby.
    return AI_VALUE(uint8, "attackers count") >= 2;
}

bool GenericSafeGapCloseTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsTank(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    float dist = bot->GetDistance(target);
    if (dist < 10.0f || dist > 20.0f)
        return false;

    if (!target->IsNonMeleeSpellCast(false))
        return false;

    // ADD protection (Tianlan warrior_2/druid_1): avoid charging if target has extra nearby enemies.
    GuidVector attackers = AI_VALUE(GuidVector, "attackers");
    uint8 nearbyCount = 0;
    for (ObjectGuid const& guid : attackers)
    {
        Unit* enemy = ObjectAccessor::GetUnit(*bot, guid);
        if (!enemy || !enemy->IsAlive() || enemy->GetGUID() == target->GetGUID())
            continue;
        if (target->GetDistance(enemy) <= 8.0f)
            ++nearbyCount;
    }

    return nearbyCount <= 1;
}

bool GenericTankBuffMaintainTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsHeal(bot))
        return false;

    Unit* lowest = AI_VALUE(Unit*, "party member to heal");
    return lowest && lowest->IsAlive() && lowest->GetHealthPct() >= 70.0f;
}

bool GenericHealerPrehealTrigger::IsActive()
{
    if (!bot->IsInCombat() || !botAI->IsHeal(bot))
        return false;

    Unit* lowest = AI_VALUE(Unit*, "party member to heal");
    return lowest && lowest->IsAlive() && lowest->GetHealthPct() >= 35.0f && lowest->GetHealthPct() < 70.0f;
}

bool GenericRangedSurvivalTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot) || botAI->IsHeal(bot))
        return false;

    if (!botAI->IsRanged(bot))
        return false;

    return bot->GetHealthPct() <= 70.0f || AI_VALUE(uint8, "attackers count") >= 3;
}

bool GenericExecutePhaseTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot) || botAI->IsHeal(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    // Tianlan warlock_0 execute threshold: target HP <= 25%.
    return target->GetHealthPct() <= 25.0f;
}

bool GenericTrashCcTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot) || botAI->IsHeal(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    // Tianlan rogue_1 unitFlag=1 pattern: only spend CC on non-boss trash casting spells.
    Creature* creature = target->ToCreature();
    if (!creature || creature->isWorldBoss() || creature->IsDungeonBoss())
        return false;

    return target->IsNonMeleeSpellCast(false);
}

bool GenericAoeThresholdTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsHeal(bot))
        return false;

    // Tianlan dk_0 / mage_2 / warlock_0 AoE threshold: >= 3 engaged enemies.
    return AI_VALUE(uint8, "attackers count") >= 3;
}

namespace
{
    inline bool CanTriggerMove(uint64 botKey, uint64 tag, uint32 cooldownMs = 2000)
    {
        static std::unordered_map<uint64, uint32> moveCooldowns;
        uint64 const key = (botKey << 4) ^ tag;
        uint32 const nowMs = getMSTime();
        auto it = moveCooldowns.find(key);
        if (it != moveCooldowns.end() && getMSTimeDiff(it->second, nowMs) < cooldownMs)
            return false;
        moveCooldowns[key] = nowMs;
        return true;
    }

    inline bool IsEliteOrBoss(Unit* target)
    {
        Creature* creature = target ? target->ToCreature() : nullptr;
        return creature && (creature->isElite() || creature->IsDungeonBoss() || creature->isWorldBoss());
    }
}

bool GenericMeleeBehindTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot) || botAI->IsHeal(bot) || botAI->IsRanged(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || target->GetVictim() == bot || !IsEliteOrBoss(target))
        return false;

    if (!target->isInFront(bot, M_PI))
        return false;

    return CanTriggerMove(bot->GetGUID().GetRawValue(), 1, 2000);
}

bool GenericAvoidFrontalCleaveTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || target->GetVictim() == bot || !IsEliteOrBoss(target))
        return false;

    // Non-tank within ±60 degrees (120° total cone) and < 12 yards of boss/elite front.
    if (bot->GetDistance(target) >= 12.0f || !target->isInFront(bot, static_cast<float>(M_PI * 2.0 / 3.0)))
        return false;

    return CanTriggerMove(bot->GetGUID().GetRawValue(), 2, 2000);
}

bool GenericRangedKeepDistanceTrigger::IsActive()
{
    if (!bot->IsInCombat() || botAI->IsTank(bot))
        return false;

    if (!botAI->IsRanged(bot) && !botAI->IsHeal(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive() && bot->GetDistance(target) < 10.0f)
        return CanTriggerMove(bot->GetGUID().GetRawValue(), 3, 2000);

    // Do not interrupt active casts/heals just for routine spread spacing.
    if (bot->IsNonMeleeSpellCast(false))
        return false;

    // Also check if clustered within 6 yards of another group member.
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
    {
        Player* member = itr->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInWorld())
            continue;
        if (bot->GetDistance(member) < 6.0f)
            return CanTriggerMove(bot->GetGUID().GetRawValue(), 4, 2500);
    }

    return false;
}
