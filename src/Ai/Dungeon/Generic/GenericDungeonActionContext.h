/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GENERICDUNGEONACTIONCONTEXT_H
#define PLAYERBOTS_GENERICDUNGEONACTIONCONTEXT_H

#include "GenericDungeonActions.h"
#include "NamedObjectContext.h"

class GenericDungeonActionContext : public NamedObjectContext<Action>
{
public:
    GenericDungeonActionContext()
    {
        creators["generic dodge aoe"] = &GenericDungeonActionContext::generic_dodge_aoe;
        creators["generic switch priority add"] = &GenericDungeonActionContext::generic_switch_priority_add;
        creators["generic emergency heal"] = &GenericDungeonActionContext::generic_emergency_heal;
        creators["generic dispel priority"] = &GenericDungeonActionContext::generic_dispel_priority;
        creators["generic turn boss away"] = &GenericDungeonActionContext::generic_turn_boss_away;
        creators["generic taunt swap"] = &GenericDungeonActionContext::generic_taunt_swap;
        creators["generic interrupt cast"] = &GenericDungeonActionContext::generic_interrupt_cast;
        creators["generic rotate threat target"] = &GenericDungeonActionContext::generic_rotate_threat_target;
        creators["generic charge if safe"] = &GenericDungeonActionContext::generic_charge_if_safe;
        creators["generic maintain tank buff"] = &GenericDungeonActionContext::generic_maintain_tank_buff;
        creators["generic preheal tank"] = &GenericDungeonActionContext::generic_preheal_tank;
        creators["generic ranged defensive"] = &GenericDungeonActionContext::generic_ranged_defensive;
        creators["generic execute burst"] = &GenericDungeonActionContext::generic_execute_burst;
        creators["generic cc non boss"] = &GenericDungeonActionContext::generic_cc_non_boss;
        creators["generic aoe engage"] = &GenericDungeonActionContext::generic_aoe_engage;
        creators["generic move behind"] = &GenericDungeonActionContext::generic_move_behind;
        creators["generic dodge frontal"] = &GenericDungeonActionContext::generic_dodge_frontal;
        creators["generic ranged reposition"] = &GenericDungeonActionContext::generic_ranged_reposition;
    }

private:
    static Action* generic_dodge_aoe(PlayerbotAI* botAI) { return new GenericDodgeAoeAction(botAI); }
    static Action* generic_switch_priority_add(PlayerbotAI* botAI) { return new GenericSwitchPriorityAddAction(botAI); }
    static Action* generic_emergency_heal(PlayerbotAI* botAI) { return new GenericEmergencyHealAction(botAI); }
    static Action* generic_dispel_priority(PlayerbotAI* botAI) { return new GenericDispelPriorityAction(botAI); }
    static Action* generic_turn_boss_away(PlayerbotAI* botAI) { return new GenericTurnBossAwayAction(botAI); }
    static Action* generic_taunt_swap(PlayerbotAI* botAI) { return new GenericTauntSwapAction(botAI); }
    static Action* generic_interrupt_cast(PlayerbotAI* botAI) { return new GenericInterruptCastAction(botAI); }
    static Action* generic_rotate_threat_target(PlayerbotAI* botAI) { return new GenericRotateThreatTargetAction(botAI); }
    static Action* generic_charge_if_safe(PlayerbotAI* botAI) { return new GenericChargeIfSafeAction(botAI); }
    static Action* generic_maintain_tank_buff(PlayerbotAI* botAI) { return new GenericMaintainTankBuffAction(botAI); }
    static Action* generic_preheal_tank(PlayerbotAI* botAI) { return new GenericPrehealTankAction(botAI); }
    static Action* generic_ranged_defensive(PlayerbotAI* botAI) { return new GenericRangedDefensiveAction(botAI); }
    static Action* generic_execute_burst(PlayerbotAI* botAI) { return new GenericExecuteBurstAction(botAI); }
    static Action* generic_cc_non_boss(PlayerbotAI* botAI) { return new GenericCcNonBossAction(botAI); }
    static Action* generic_aoe_engage(PlayerbotAI* botAI) { return new GenericAoeEngageAction(botAI); }
    static Action* generic_move_behind(PlayerbotAI* botAI) { return new GenericMoveBehindAction(botAI); }
    static Action* generic_dodge_frontal(PlayerbotAI* botAI) { return new GenericDodgeFrontalAction(botAI); }
    static Action* generic_ranged_reposition(PlayerbotAI* botAI) { return new GenericRangedRepositionAction(botAI); }
};

#endif
