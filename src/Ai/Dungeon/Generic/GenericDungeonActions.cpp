/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericDungeonActions.h"
#include "GroupCoordination.h"
#include "Playerbots.h"

bool GenericDodgeAoeAction::Execute(Event event)
{
    return botAI->DoSpecificAction("move out of collision", event, true);
}

bool GenericSwitchPriorityAddAction::Execute(Event event)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    ObjectGuid skull = group->GetTargetIcon(7);
    if (skull.IsEmpty())
        return false;

    Unit* add = ObjectAccessor::GetUnit(*bot, skull);
    if (!add || !add->IsAlive())
        return false;

    bot->SetSelection(add->GetGUID());
    return true;
}

bool GenericEmergencyHealAction::Execute(Event event)
{
    return botAI->DoSpecificAction("heal", event, true);
}

bool GenericDispelPriorityAction::Execute(Event event)
{
    return botAI->DoSpecificAction("dispel", event, true);
}

bool GenericTurnBossAwayAction::Execute(Event event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    // Step slightly behind the target relative to its current facing if possible.
    return botAI->DoSpecificAction("reach melee", event, true);
}

bool GenericTauntSwapAction::Execute(Event event)
{
    return botAI->DoSpecificAction("taunt", event, true);
}

bool GenericInterruptCastAction::Execute(Event event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && !GenericGroupCoord::TryReserveInterrupt(target->GetGUID().GetRawValue(), bot->GetGUID().GetRawValue()))
        return false;
    return botAI->DoSpecificAction("interrupt", event, true);
}

bool GenericRotateThreatTargetAction::Execute(Event event)
{
    return botAI->DoSpecificAction("attack least hp target", event, true);
}

bool GenericChargeIfSafeAction::Execute(Event event)
{
    return botAI->DoSpecificAction("charge", event, true);
}

bool GenericMaintainTankBuffAction::Execute(Event event)
{
    return botAI->DoSpecificAction("heal", event, true);
}

bool GenericPrehealTankAction::Execute(Event event)
{
    return botAI->DoSpecificAction("heal", event, true);
}

bool GenericRangedDefensiveAction::Execute(Event event)
{
    return botAI->DoSpecificAction("flee", event, true);
}

bool GenericExecuteBurstAction::Execute(Event event)
{
    return botAI->DoSpecificAction("attack least hp target", event, true);
}

bool GenericCcNonBossAction::Execute(Event event)
{
    return botAI->DoSpecificAction("interrupt", event, true);
}

bool GenericAoeEngageAction::Execute(Event event)
{
    return botAI->DoSpecificAction("aoe", event, true);
}

bool GenericMoveBehindAction::Execute(Event event)
{
    return botAI->DoSpecificAction("set behind", event, true);
}

bool GenericDodgeFrontalAction::Execute(Event event)
{
    return botAI->DoSpecificAction("set behind", event, true);
}

bool GenericRangedRepositionAction::Execute(Event event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive() && bot->GetDistance(target) < 10.0f)
        return botAI->DoSpecificAction("move out of enemy contact", event, true);

    return botAI->DoSpecificAction("move from group", event, true);
}
