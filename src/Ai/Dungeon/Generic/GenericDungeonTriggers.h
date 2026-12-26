/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GENERICDUNGEONTRIGGERS_H
#define PLAYERBOTS_GENERICDUNGEONTRIGGERS_H

#include "Trigger.h"

class GenericAvoidAoeTrigger : public Trigger
{
public:
    GenericAvoidAoeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic avoid aoe") {}
    bool IsActive() override;
};

class GenericPriorityAddTrigger : public Trigger
{
public:
    GenericPriorityAddTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic priority add") {}
    bool IsActive() override;
};

class GenericHealerEmergencyTrigger : public Trigger
{
public:
    GenericHealerEmergencyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic healer emergency") {}
    bool IsActive() override;
};

class GenericHealerDispelTrigger : public Trigger
{
public:
    GenericHealerDispelTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic healer dispel") {}
    bool IsActive() override;
};

class GenericTankFaceAwayTrigger : public Trigger
{
public:
    GenericTankFaceAwayTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic tank face away") {}
    bool IsActive() override;
};

class GenericTankTauntSwapTrigger : public Trigger
{
public:
    GenericTankTauntSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic tank taunt swap") {}
    bool IsActive() override;
};

class GenericInterruptTrigger : public Trigger
{
public:
    GenericInterruptTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic interrupt") {}
    bool IsActive() override;
};

class GenericTankMultiTargetRotateTrigger : public Trigger
{
public:
    GenericTankMultiTargetRotateTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic tank multi target rotate") {}
    bool IsActive() override;
};

class GenericSafeGapCloseTrigger : public Trigger
{
public:
    GenericSafeGapCloseTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic safe gap close") {}
    bool IsActive() override;
};

class GenericTankBuffMaintainTrigger : public Trigger
{
public:
    GenericTankBuffMaintainTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic tank buff maintain") {}
    bool IsActive() override;
};

class GenericHealerPrehealTrigger : public Trigger
{
public:
    GenericHealerPrehealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic healer preheal") {}
    bool IsActive() override;
};

class GenericRangedSurvivalTrigger : public Trigger
{
public:
    GenericRangedSurvivalTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic ranged survival") {}
    bool IsActive() override;
};

class GenericExecutePhaseTrigger : public Trigger
{
public:
    GenericExecutePhaseTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic execute phase") {}
    bool IsActive() override;
};

class GenericTrashCcTrigger : public Trigger
{
public:
    GenericTrashCcTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic trash cc") {}
    bool IsActive() override;
};

class GenericAoeThresholdTrigger : public Trigger
{
public:
    GenericAoeThresholdTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic aoe threshold") {}
    bool IsActive() override;
};

class GenericMeleeBehindTrigger : public Trigger
{
public:
    GenericMeleeBehindTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic melee behind") {}
    bool IsActive() override;
};

class GenericAvoidFrontalCleaveTrigger : public Trigger
{
public:
    GenericAvoidFrontalCleaveTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic avoid frontal cleave") {}
    bool IsActive() override;
};

class GenericRangedKeepDistanceTrigger : public Trigger
{
public:
    GenericRangedKeepDistanceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "generic ranged keep distance") {}
    bool IsActive() override;
};

#endif
