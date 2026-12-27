/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericDungeonStrategy.h"

void GenericDungeonStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // 1. Avoid ground hazards / harmful auras
    triggers.push_back(new TriggerNode("generic avoid aoe",
        { NextAction("generic dodge aoe", ACTION_MOVE + 6) }));

    // 2. Priority add switching (Skull/Cross or fragile caster/healer adds)
    triggers.push_back(new TriggerNode("generic priority add",
        { NextAction("generic switch priority add", ACTION_RAID + 2) }));

    // 3. Healer emergency save & dispel
    triggers.push_back(new TriggerNode("generic healer emergency",
        { NextAction("generic emergency heal", ACTION_EMERGENCY + 2) }));
    triggers.push_back(new TriggerNode("generic healer dispel",
        { NextAction("generic dispel priority", ACTION_HIGH + 5) }));

    // 4. Tank positioning (face away from group) & taunt swap
    triggers.push_back(new TriggerNode("generic tank face away",
        { NextAction("generic turn boss away", ACTION_MOVE + 3) }));
    triggers.push_back(new TriggerNode("generic tank taunt swap",
        { NextAction("generic taunt swap", ACTION_EMERGENCY + 1) }));

    // 5. Tianlan-inspired generic enhancements
    triggers.push_back(new TriggerNode("generic interrupt",
        { NextAction("generic interrupt cast", ACTION_INTERRUPT + 2) }));
    triggers.push_back(new TriggerNode("generic tank multi target rotate",
        { NextAction("generic rotate threat target", ACTION_HIGH + 2) }));
    triggers.push_back(new TriggerNode("generic safe gap close",
        { NextAction("generic charge if safe", ACTION_MOVE + 2) }));

    // 6. Tianlan-inspired healer & ranged survival enhancements
    triggers.push_back(new TriggerNode("generic tank buff maintain",
        { NextAction("generic maintain tank buff", ACTION_HIGH + 4) }));
    triggers.push_back(new TriggerNode("generic healer preheal",
        { NextAction("generic preheal tank", ACTION_HIGH + 3) }));
    triggers.push_back(new TriggerNode("generic ranged survival",
        { NextAction("generic ranged defensive", ACTION_EMERGENCY + 1) }));

    // 7. Tianlan-inspired DPS/CC/AoE rules (warlock_0 / rogue_1 / dk_0)
    triggers.push_back(new TriggerNode("generic execute phase",
        { NextAction("generic execute burst", ACTION_HIGH + 1) }));
    triggers.push_back(new TriggerNode("generic trash cc",
        { NextAction("generic cc non boss", ACTION_INTERRUPT + 1) }));
    triggers.push_back(new TriggerNode("generic aoe threshold",
        { NextAction("generic aoe engage", ACTION_HIGH + 1) }));

    // 8. Generic positioning rules (rear flank, frontal cleave dodge, ranged spacing/spread)
    triggers.push_back(new TriggerNode("generic melee behind",
        { NextAction("generic move behind", ACTION_MOVE + 4) }));
    triggers.push_back(new TriggerNode("generic avoid frontal cleave",
        { NextAction("generic dodge frontal", ACTION_MOVE + 5) }));
    triggers.push_back(new TriggerNode("generic ranged keep distance",
        { NextAction("generic ranged reposition", ACTION_MOVE + 3) }));
}
