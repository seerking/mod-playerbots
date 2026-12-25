/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericDungeonTriggers.h"
#include "Playerbots.h"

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
    return lowest && lowest->IsAlive() && lowest->GetHealthPct() < 35.0f;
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

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    // Trigger when a non-tank ally has aggro on the current target.
    Unit* victim = target->GetVictim();
    return victim && victim != bot && victim->ToPlayer() && !botAI->IsTank(victim->ToPlayer());
}

bool GenericInterruptTrigger::IsActive()
{
    if (!bot->IsInCombat())
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    return target->IsNonMeleeSpellCast(false);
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

    // ADD protection: avoid charging if target is surrounded by unpulled mobs.
    return target->IsNonMeleeSpellCast(false);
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
