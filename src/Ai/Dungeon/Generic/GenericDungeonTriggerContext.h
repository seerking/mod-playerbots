/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GENERICDUNGEONTRIGGERCONTEXT_H
#define PLAYERBOTS_GENERICDUNGEONTRIGGERCONTEXT_H

#include "GenericDungeonTriggers.h"
#include "NamedObjectContext.h"

class GenericDungeonTriggerContext : public NamedObjectContext<Trigger>
{
public:
    GenericDungeonTriggerContext()
    {
        creators["generic avoid aoe"] = &GenericDungeonTriggerContext::generic_avoid_aoe;
        creators["generic priority add"] = &GenericDungeonTriggerContext::generic_priority_add;
        creators["generic healer emergency"] = &GenericDungeonTriggerContext::generic_healer_emergency;
        creators["generic healer dispel"] = &GenericDungeonTriggerContext::generic_healer_dispel;
        creators["generic tank face away"] = &GenericDungeonTriggerContext::generic_tank_face_away;
        creators["generic tank taunt swap"] = &GenericDungeonTriggerContext::generic_tank_taunt_swap;
        creators["generic interrupt"] = &GenericDungeonTriggerContext::generic_interrupt;
        creators["generic tank multi target rotate"] = &GenericDungeonTriggerContext::generic_tank_multi_target_rotate;
        creators["generic safe gap close"] = &GenericDungeonTriggerContext::generic_safe_gap_close;
        creators["generic tank buff maintain"] = &GenericDungeonTriggerContext::generic_tank_buff_maintain;
        creators["generic healer preheal"] = &GenericDungeonTriggerContext::generic_healer_preheal;
        creators["generic ranged survival"] = &GenericDungeonTriggerContext::generic_ranged_survival;
        creators["generic execute phase"] = &GenericDungeonTriggerContext::generic_execute_phase;
        creators["generic trash cc"] = &GenericDungeonTriggerContext::generic_trash_cc;
        creators["generic aoe threshold"] = &GenericDungeonTriggerContext::generic_aoe_threshold;
        creators["generic melee behind"] = &GenericDungeonTriggerContext::generic_melee_behind;
        creators["generic avoid frontal cleave"] = &GenericDungeonTriggerContext::generic_avoid_frontal_cleave;
        creators["generic ranged keep distance"] = &GenericDungeonTriggerContext::generic_ranged_keep_distance;
    }

private:
    static Trigger* generic_avoid_aoe(PlayerbotAI* botAI) { return new GenericAvoidAoeTrigger(botAI); }
    static Trigger* generic_priority_add(PlayerbotAI* botAI) { return new GenericPriorityAddTrigger(botAI); }
    static Trigger* generic_healer_emergency(PlayerbotAI* botAI) { return new GenericHealerEmergencyTrigger(botAI); }
    static Trigger* generic_healer_dispel(PlayerbotAI* botAI) { return new GenericHealerDispelTrigger(botAI); }
    static Trigger* generic_tank_face_away(PlayerbotAI* botAI) { return new GenericTankFaceAwayTrigger(botAI); }
    static Trigger* generic_tank_taunt_swap(PlayerbotAI* botAI) { return new GenericTankTauntSwapTrigger(botAI); }
    static Trigger* generic_interrupt(PlayerbotAI* botAI) { return new GenericInterruptTrigger(botAI); }
    static Trigger* generic_tank_multi_target_rotate(PlayerbotAI* botAI) { return new GenericTankMultiTargetRotateTrigger(botAI); }
    static Trigger* generic_safe_gap_close(PlayerbotAI* botAI) { return new GenericSafeGapCloseTrigger(botAI); }
    static Trigger* generic_tank_buff_maintain(PlayerbotAI* botAI) { return new GenericTankBuffMaintainTrigger(botAI); }
    static Trigger* generic_healer_preheal(PlayerbotAI* botAI) { return new GenericHealerPrehealTrigger(botAI); }
    static Trigger* generic_ranged_survival(PlayerbotAI* botAI) { return new GenericRangedSurvivalTrigger(botAI); }
    static Trigger* generic_execute_phase(PlayerbotAI* botAI) { return new GenericExecutePhaseTrigger(botAI); }
    static Trigger* generic_trash_cc(PlayerbotAI* botAI) { return new GenericTrashCcTrigger(botAI); }
    static Trigger* generic_aoe_threshold(PlayerbotAI* botAI) { return new GenericAoeThresholdTrigger(botAI); }
    static Trigger* generic_melee_behind(PlayerbotAI* botAI) { return new GenericMeleeBehindTrigger(botAI); }
    static Trigger* generic_avoid_frontal_cleave(PlayerbotAI* botAI) { return new GenericAvoidFrontalCleaveTrigger(botAI); }
    static Trigger* generic_ranged_keep_distance(PlayerbotAI* botAI) { return new GenericRangedKeepDistanceTrigger(botAI); }
};

#endif
