/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GENERICDUNGEONACTIONS_H
#define PLAYERBOTS_GENERICDUNGEONACTIONS_H

#include "Action.h"

class GenericDodgeAoeAction : public Action
{
public:
    GenericDodgeAoeAction(PlayerbotAI* botAI) : Action(botAI, "generic dodge aoe") {}
    bool Execute(Event event) override;
};

class GenericSwitchPriorityAddAction : public Action
{
public:
    GenericSwitchPriorityAddAction(PlayerbotAI* botAI) : Action(botAI, "generic switch priority add") {}
    bool Execute(Event event) override;
};

class GenericEmergencyHealAction : public Action
{
public:
    GenericEmergencyHealAction(PlayerbotAI* botAI) : Action(botAI, "generic emergency heal") {}
    bool Execute(Event event) override;
};

class GenericDispelPriorityAction : public Action
{
public:
    GenericDispelPriorityAction(PlayerbotAI* botAI) : Action(botAI, "generic dispel priority") {}
    bool Execute(Event event) override;
};

class GenericTurnBossAwayAction : public Action
{
public:
    GenericTurnBossAwayAction(PlayerbotAI* botAI) : Action(botAI, "generic turn boss away") {}
    bool Execute(Event event) override;
};

class GenericTauntSwapAction : public Action
{
public:
    GenericTauntSwapAction(PlayerbotAI* botAI) : Action(botAI, "generic taunt swap") {}
    bool Execute(Event event) override;
};

class GenericInterruptCastAction : public Action
{
public:
    GenericInterruptCastAction(PlayerbotAI* botAI) : Action(botAI, "generic interrupt cast") {}
    bool Execute(Event event) override;
};

class GenericRotateThreatTargetAction : public Action
{
public:
    GenericRotateThreatTargetAction(PlayerbotAI* botAI) : Action(botAI, "generic rotate threat target") {}
    bool Execute(Event event) override;
};

class GenericChargeIfSafeAction : public Action
{
public:
    GenericChargeIfSafeAction(PlayerbotAI* botAI) : Action(botAI, "generic charge if safe") {}
    bool Execute(Event event) override;
};

class GenericMaintainTankBuffAction : public Action
{
public:
    GenericMaintainTankBuffAction(PlayerbotAI* botAI) : Action(botAI, "generic maintain tank buff") {}
    bool Execute(Event event) override;
};

class GenericPrehealTankAction : public Action
{
public:
    GenericPrehealTankAction(PlayerbotAI* botAI) : Action(botAI, "generic preheal tank") {}
    bool Execute(Event event) override;
};

class GenericRangedDefensiveAction : public Action
{
public:
    GenericRangedDefensiveAction(PlayerbotAI* botAI) : Action(botAI, "generic ranged defensive") {}
    bool Execute(Event event) override;
};

class GenericExecuteBurstAction : public Action
{
public:
    GenericExecuteBurstAction(PlayerbotAI* botAI) : Action(botAI, "generic execute burst") {}
    bool Execute(Event event) override;
};

class GenericCcNonBossAction : public Action
{
public:
    GenericCcNonBossAction(PlayerbotAI* botAI) : Action(botAI, "generic cc non boss") {}
    bool Execute(Event event) override;
};

class GenericAoeEngageAction : public Action
{
public:
    GenericAoeEngageAction(PlayerbotAI* botAI) : Action(botAI, "generic aoe engage") {}
    bool Execute(Event event) override;
};

class GenericMoveBehindAction : public Action
{
public:
    GenericMoveBehindAction(PlayerbotAI* botAI) : Action(botAI, "generic move behind") {}
    bool Execute(Event event) override;
};

class GenericDodgeFrontalAction : public Action
{
public:
    GenericDodgeFrontalAction(PlayerbotAI* botAI) : Action(botAI, "generic dodge frontal") {}
    bool Execute(Event event) override;
};

class GenericRangedRepositionAction : public Action
{
public:
    GenericRangedRepositionAction(PlayerbotAI* botAI) : Action(botAI, "generic ranged reposition") {}
    bool Execute(Event event) override;
};

#endif
