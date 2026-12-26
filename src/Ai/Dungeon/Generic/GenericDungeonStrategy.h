/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GENERICDUNGEONSTRATEGY_H
#define PLAYERBOTS_GENERICDUNGEONSTRATEGY_H

#include "Strategy.h"

/**
 * Generic 5-man dungeon strategy prototype (benchmarking Tianlan-style AI).
 * Focuses on 4 reusable pillars without touching core scheduler code:
 *   1. Avoid ground hazards / harmful auras
 *   2. Priority add switching (healers/casters/totems/marked targets)
 *   3. Healer emergency & dispel coordination
 *   4. Tank face-away & taunt swap safety
 */
class GenericDungeonStrategy : public Strategy
{
public:
    GenericDungeonStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "dungeon-generic"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
};

#endif
