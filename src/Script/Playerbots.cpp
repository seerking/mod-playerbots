/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Playerbots.h"
#include "BattleGroundTactics.h"
#include "BotAffinityMgr.h"
#include "BattlefieldScript.h"
#include "Channel.h"
#include "ChannelMgr.h"
#include "CheckMountStateAction.h"
#include "Config.h"
#include "BuiltInConfig.h"
#include "DBUpdater.h"
#include "DatabaseEnv.h"
#include "PlayerbotsDatabase.h"
#include <mysqld_error.h>
#include "AllMapScript.h"
#include "GatherNodeMgr.h"
#include "GlobalScript.h"
#include "GuildTaskMgr.h"
#include "LootAction.h"
#include "PlayerScript.h"
#include "Spell.h"
#include "Timer.h"
#include "UnitScript.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotCommandScript.h"
#include "ObjectMgr.h"
#include "PlayerbotFactory.h"
#include "SpellMgr.h"
#include "PlayerbotGuildMgr.h"
#include "PlayerbotSpellRepository.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "RandomPlayerbotMgr.h"
#include "ScriptMgr.h"
#include "ServerScript.h"
#include "SessionScript.h"
#include "WorldScript.h"
#include "WorldSessionMgr.h"
#include "cmath"
#include <algorithm>

#include <cctype>

// TopicChat: pending replies to real players speaking in channels.
struct TopicPendingReply { std::string playerName; uint8 teamId; uint8 kind; uint32 delayMs; };
static std::vector<TopicPendingReply> g_topicPendingReplies;

// Lines mixing in English words (e.g. English mob names) read as machine
// text; skip them. Short tech abbreviations (AI, PS) and common gaming
// terms (WOW, APP, DPS, BOSS, PVP, PVE) are allowed.
static bool HasEnglishWord(std::string const& line)
{
    static char const* const kAllowed[] = {"WOW", "APP", "DPS", "BOSS", "PVP", "PVE"};
    size_t i = 0;
    while (i < line.size())
    {
        unsigned char c = static_cast<unsigned char>(line[i]);
        if (c >= 0x80 || !std::isalpha(c))
        {
            ++i;
            continue;
        }
        size_t j = i;
        std::string word;
        while (j < line.size())
        {
            unsigned char d = static_cast<unsigned char>(line[j]);
            if (d >= 0x80 || !std::isalpha(d))
                break;
            word += static_cast<char>(std::toupper(d));
            ++j;
        }
        if (word.size() >= 3)
        {
            bool allowed = false;
            for (char const* a : kAllowed)
                if (word == a)
                    allowed = true;
            if (!allowed)
                return true;
        }
        i = j;
    }
    return false;
}

class PlayerbotsDatabaseScript : public DatabaseScript
{
public:
    PlayerbotsDatabaseScript() : DatabaseScript("PlayerbotsDatabaseScript") {}

    bool OnModuleDatabasesLoading() override
    {
        std::string const dbString = sConfigMgr->GetOption<std::string>("PlayerbotsDatabaseInfo", "");
        if (dbString.empty())
        {
            LOG_ERROR("server.playerbots", "Playerbots database is not specified in configuration file");
            return false;
        }

        uint8 const workerThreads = sConfigMgr->GetOption<uint8>("PlayerbotsDatabase.WorkerThreads", 1);
        uint8 const synchThreads = sConfigMgr->GetOption<uint8>("PlayerbotsDatabase.SynchThreads", 2);
        PlayerbotsDatabase.SetConnectionInfo(dbString, workerThreads, synchThreads);

        bool const updatesEnabled = sConfigMgr->GetOption<bool>("Playerbots.Updates.EnableDatabases", true);
        if (updatesEnabled && !DBUpdaterUtil::CheckExecutable())
            return false;

        uint32 error = PlayerbotsDatabase.Open();
        if (error == ER_BAD_DB_ERROR && updatesEnabled)
        {
            // Database missing: create it through the mysql CLI and connect again
            if (!ModuleDBUpdater::Create(PlayerbotsDatabase))
                return false;

            error = PlayerbotsDatabase.Open();
        }

        if (error)
        {
            LOG_ERROR("server.playerbots", "Cannot connect to the playerbots database, error {}", error);
            return false;
        }

        if (updatesEnabled)
        {
            DBUpdaterInfo const info = {
                "Playerbots",
                BuiltInConfig::GetSourceDirectory() + "/modules/mod-playerbots",
                BuiltInConfig::GetSourceDirectory() + "/modules/mod-playerbots/data/sql/playerbots/base/",
                "db_playerbot"
            };

            if (!ModuleDBUpdater::Populate(PlayerbotsDatabase, info))
            {
                LOG_ERROR("server.playerbots", "Could not populate the playerbots database, see log for details.");
                return false;
            }

            if (!ModuleDBUpdater::Update(PlayerbotsDatabase, info))
            {
                LOG_ERROR("server.playerbots", "Could not update the playerbots database, see log for details.");
                return false;
            }
        }

        if (!PlayerbotsDatabase.PrepareStatements())
        {
            LOG_ERROR("server.playerbots", "Could not prepare statements of the playerbots database, see log for details.");
            return false;
        }

        return true;
    }

    void OnModuleDatabasesKeepAlive() override { PlayerbotsDatabase.KeepAlive(); }

    void OnModuleDatabasesClosing() override { PlayerbotsDatabase.Close(); }

    void OnDatabaseWarnAboutSyncQueries(bool apply) override { PlayerbotsDatabase.WarnAboutSyncQueries(apply); }

    void OnDatabaseGetDBRevision(std::map<std::string, std::string>& revisions) override
    {
        std::string revision;
        if (QueryResult resultPlayerbot =
                PlayerbotsDatabase.Query("SELECT date FROM version_db_playerbots ORDER BY date DESC LIMIT 1"))
        {
            Field* fields = resultPlayerbot->Fetch();
            revision = fields[0].Get<std::string>();
        }

        if (revision.empty())
            revision = "Unknown Playerbots Database Revision";

        revisions["Playerbots"] = revision;
    }
};


// ---- Auto-attack for real players (2026-12-27) ----
// 1) Casting a damaging spell/ability at a hostile target starts melee
//    auto-attack on it (like /startattack), once per cast.
// 2) Being damaged by a hostile unit starts melee auto-attack on the
//    attacker, unless already melee-attacking someone.
// Real players only (bots have headless sessions). Hunters never trigger
// (would cancel auto-shot); casters only within melee range; melee classes
// within 15 yards. No trigger while stealthed, mounted, dead or controlled.
// Retaliation has a 10s per-target cooldown so manually stopping attack is
// not immediately overridden by the next incoming hit.
namespace
{
bool IsMeleeClass(Player* player)
{
    switch (player->getClass())
    {
        case CLASS_WARRIOR:
        case CLASS_PALADIN:
        case CLASS_ROGUE:
        case CLASS_DEATH_KNIGHT:
        case CLASS_SHAMAN:
        case CLASS_DRUID:
            return true;
        default:
            return false;
    }
}

bool CanAutoAttack(Player* player, Unit* target)
{
    if (!IsRealPlayer(player) || !target || target == player)
        return false;
    if (!player->IsAlive() || !target->IsAlive())
        return false;
    if (player->IsMounted() || player->HasStealthAura() || player->IsPolymorphed())
        return false;
    if (player->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING | UNIT_STATE_CHARMED))
        return false;
    if (!player->IsValidAttackTarget(target))
        return false;
    if (player->getClass() == CLASS_HUNTER)
        return false;
    if (player->IsWithinMeleeRange(target))
        return true;
    // Melee classes may open auto-attack from a short distance; the server
    // does not make the character chase, swings land once in range.
    return IsMeleeClass(player) && player->IsWithinDist(target, 15.0f);
}

bool SpellDealsDamage(SpellInfo const* spellInfo)
{
    if (!spellInfo || spellInfo->IsPositive())
        return false;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        SpellEffectInfo const& eff = spellInfo->Effects[i];
        switch (eff.Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
            case SPELL_EFFECT_HEALTH_LEECH:
                return true;
            case SPELL_EFFECT_APPLY_AURA:
                if (eff.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE ||
                    eff.ApplyAuraName == SPELL_AURA_PERIODIC_LEECH ||
                    eff.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE_PERCENT)
                    return true;
                break;
            default:
                break;
        }
    }
    return false;
}

std::unordered_map<ObjectGuid, std::pair<ObjectGuid, uint32>>& LastAutoAttack()
{
    static std::unordered_map<ObjectGuid, std::pair<ObjectGuid, uint32>> last;
    return last;
}
} // namespace

class PlayerbotsAutoAttackUnitScript : public UnitScript
{
public:
    PlayerbotsAutoAttackUnitScript() : UnitScript("PlayerbotsAutoAttackUnitScript", true, { UNITHOOK_ON_DAMAGE }) { }

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
    {
        if (!damage || !attacker || !victim)
            return;
        Player* player = victim->ToPlayer();
        if (!CanAutoAttack(player, attacker))
            return;
        // Already melee-attacking someone: do not steal the target.
        if (player->GetVictim() && player->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
            return;
        // Cooldown per target so a manual stop is respected for a while.
        uint32 now = getMSTime();
        auto& last = LastAutoAttack();
        auto itr = last.find(player->GetGUID());
        if (itr != last.end() && itr->second.first == attacker->GetGUID() && now - itr->second.second < 10000)
            return;
        if (player->Attack(attacker, true))
            last[player->GetGUID()] = { attacker->GetGUID(), now };
    }
};

namespace
{
// Death knight bots created in Ebon Hold only spend level-55 points there
// and keep the rest unspent forever after leaving (#3043).
void FixDeathKnightTalents(Player* player)
{
    if (!player || player->getClass() != CLASS_DEATH_KNIGHT || player->GetMapId() == 609)
        return;
    if (!GET_PLAYERBOT_AI(player) || player->GetFreeTalentPoints() < 3)
        return;
    bool const isRandomBot = sRandomPlayerbotMgr.IsRandomBot(player);
    if (isRandomBot ? !sPlayerbotAIConfig.AutoPickTalents
                    : !sPlayerbotAIConfig.AutoPickTalentsForPlayerControlledBots)
        return;
    PlayerbotFactory factory(player, player->GetLevel());
    factory.InitTalentsTree(true, true, isRandomBot);
}

// Account-shared mounts and companion pets for real players: learn every
// mount/companion spell any character on the account already knows.
// Riding skill / level requirements still apply when summoning.
void LearnAccountSharedMountsPets(Player* player)
{
    if (!player || player->GetSession()->IsHeadless())
        return;
    QueryResult result = CharacterDatabase.Query(
        "SELECT DISTINCT cs.spell FROM character_spell cs "
        "JOIN characters c ON cs.guid = c.guid "
        "WHERE c.account = {} AND cs.guid <> {} AND cs.active = 1",
        player->GetSession()->GetAccountId(), player->GetGUID().GetCounter());
    if (!result)
        return;
    uint32 learned = 0;
    do
    {
        uint32 const spellId = (*result)[0].Get<uint32>();
        if (player->HasSpell(spellId))
            continue;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info)
            continue;
        bool shareable = info->HasAura(SPELL_AURA_MOUNTED);
        if (!shareable)
        {
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS && !shareable; ++i)
            {
                if (info->Effects[i].Effect != SPELL_EFFECT_SUMMON)
                    continue;
                if (CreatureTemplate const* tmpl =
                        sObjectMgr->GetCreatureTemplate(info->Effects[i].MiscValue))
                    shareable = tmpl->type == CREATURE_TYPE_CRITTER;
            }
        }
        if (shareable)
        {
            player->learnSpell(spellId);
            ++learned;
        }
    } while (result->NextRow());
    if (learned)
        ChatHandler(player->GetSession()).PSendSysMessage(
            "Account-shared mounts/pets: learned {} spell(s) from your other characters.", learned);
}
} // namespace

class PlayerbotsPlayerScript : public PlayerScript
{
public:
    PlayerbotsPlayerScript() : PlayerScript("PlayerbotsPlayerScript", {
        PLAYERHOOK_ON_LOGIN,
        PLAYERHOOK_ON_BEFORE_LOGOUT,
        PLAYERHOOK_ON_AFTER_UPDATE,
        PLAYERHOOK_ON_CREATURE_KILL_CREDIT,
        PLAYERHOOK_ON_BEFORE_PETITION_SIGN,
        PLAYERHOOK_ON_BEFORE_CRITERIA_PROGRESS,
        PLAYERHOOK_ON_BEFORE_ACHI_COMPLETE,
        PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT,
        PLAYERHOOK_CAN_PLAYER_USE_GROUP_CHAT,
        PLAYERHOOK_CAN_PLAYER_USE_GUILD_CHAT,
        PLAYERHOOK_CAN_PLAYER_USE_CHANNEL_CHAT,
        PLAYERHOOK_ON_GIVE_EXP,
        PLAYERHOOK_ON_BEFORE_TELEPORT,
        PLAYERHOOK_ON_MAP_CHANGED,
        PLAYERHOOK_ON_SPELL_CAST
    }) {}

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        if (!spell || !SpellDealsDamage(spell->GetSpellInfo()))
            return;
        Unit* target = spell->m_targets.GetUnitTarget();
        if (!CanAutoAttack(player, target))
            return;
        if (player->GetVictim() == target && player->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
            return;
        if (player->Attack(target, true))
            LastAutoAttack()[player->GetGUID()] = { target->GetGUID(), getMSTime() };
    }

    void OnPlayerLogin(Player* player) override
    {
        if (!player->GetSession()->IsHeadless())
        {
            PlayerbotsMgr::instance().AddPlayerbotData(player, false);
            sRandomPlayerbotMgr.OnPlayerLogin(player);

            // Before modifying the following messages, please make sure it does not violate the GNU GPLv2
            // license especially if you are distributing a repack or hosting a public server
            // e.g. you can replace the URL with your own repository,
            // but it should be publicly accessible and include all modifications you've made
            if (sPlayerbotAIConfig.Enabled)
            {
                ChatHandler(player->GetSession()).SendSysMessage(
                    "|cff00ff00This server runs with |cff00ccffmod-playerbots|r "
                    "|cffcccccchttps://github.com/mod-playerbots/mod-playerbots|r");
            }

            if (sPlayerbotAIConfig.Enabled || sPlayerbotAIConfig.RandomBotAutologin)
            {
                std::string maxAllowedBotCount = std::to_string(sRandomPlayerbotMgr.GetMaxAllowedBotCount());

                ChatHandler(player->GetSession()).SendSysMessage(
                    "|cff00ff00Playerbots:|r The server is configured with " + maxAllowedBotCount + " bots.");
            }

            LearnAccountSharedMountsPets(player);
        }
        else
            FixDeathKnightTalents(player);
    }

    void OnPlayerBeforeLogout(Player* player) override
    {
        if (PlayerbotMgr* playerbotMgr = GET_PLAYERBOT_MGR(player))
        {
            PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(player);

            if (botAI == nullptr || IsSelfBot(player))
                playerbotMgr->LogoutAllBots();
        }

        sRandomPlayerbotMgr.OnPlayerLogout(player);
    }

    void OnPlayerCreatureKillCredit(Player* player, Creature* killed) override
    {
        GuildTaskMgr::instance().CheckKillTask(player, killed);
        StoreLootAction::HandOffKeyClaim(killed);

        if (!sPlayerbotAIConfig.AffinityEnable || !player || !killed)
            return;
        if (PlayerbotsMgr::instance().GetPlayerbotAI(player) != nullptr)
            return;

        Group* group = player->GetGroup();
        if (!group)
            return;

        bool isBoss = killed->isWorldBoss() || killed->IsDungeonBoss() ||
                      (killed->GetCreatureTemplate() &&
                       killed->GetCreatureTemplate()->rank >= CREATURE_ELITE_RAREELITE);
        int32 delta = isBoss ? 15 : 1;
        uint32 memoryBit = isBoss ? 1u : 0u;
        std::string eventTag = isBoss ? "boss_kill" : "kill";
        uint32 playerGuid = player->GetGUID().GetCounter();
        uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());

        uint32 speakers = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref != nullptr; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == player || !member->IsAlive())
                continue;

            PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(member);
            if (!botAI)
                continue;

            uint32 botGuid = member->GetGUID().GetCounter();
            sBotAffinityMgr.AddAffinity(playerGuid, botGuid, delta, eventTag, memoryBit, isBoss);

            uint8 tier = BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(playerGuid, botGuid));
            uint8 faction = member->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
            std::map<std::string, std::string> vars = {
                {"player", player->GetName()},
                {"bot", member->GetName()},
                {"target", killed->GetName()},
            };

            if (isBoss && speakers < 2 && sBotAffinityMgr.CanBotSpeak(botGuid, nowSec) &&
                (speakers == 0 || urand(0, 100) < 50))
            {
                std::string line = sBotAffinityMgr.RenderLine("boss_kill", tier, member->getClass(), faction, vars);
                if (!line.empty())
                {
                    botAI->TellMaster(line);
                    sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                    ++speakers;
                }
            }

            BotAffinityGift gift;
            if (isBoss && sBotAffinityMgr.TryPickGift(playerGuid, botGuid, nowSec, gift))
            {
                if (gift.moneyCopper > 0)
                    player->ModifyMoney(gift.moneyCopper);
                if (gift.itemEntry > 0 && gift.itemCount > 0)
                {
                    ItemPosCountVec dest;
                    if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, gift.itemEntry, gift.itemCount) ==
                        EQUIP_ERR_OK)
                    {
                        player->AddItem(gift.itemEntry, gift.itemCount);
                    }
                    else
                    {
                        player->ModifyMoney(50000);
                    }
                }
                std::string giftLine =
                    sBotAffinityMgr.RenderLine("gift_give", tier, member->getClass(), faction, vars);
                if (!giftLine.empty())
                    botAI->TellMaster(giftLine);
            }
        }
    }

    void OnPlayerLevelChanged(Player* player, uint8 /*oldLevel*/) override
    {
        if (!sPlayerbotAIConfig.AffinityEnable || !player)
            return;
        if (PlayerbotsMgr::instance().GetPlayerbotAI(player) != nullptr)
            return;

        Group* group = player->GetGroup();
        if (!group)
            return;

        uint32 playerGuid = player->GetGUID().GetCounter();
        uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
        uint32 speakers = 0;

        for (GroupReference* ref = group->GetFirstMember(); ref != nullptr; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == player)
                continue;
            PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(member);
            if (!botAI)
                continue;

            uint32 botGuid = member->GetGUID().GetCounter();
            sBotAffinityMgr.AddAffinity(playerGuid, botGuid, 5, "level_up", 2u, true);
            if (speakers < 2 && sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
            {
                uint8 tier = BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(playerGuid, botGuid));
                uint8 faction = member->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
                std::map<std::string, std::string> vars = {
                    {"player", player->GetName()},
                    {"bot", member->GetName()},
                };
                std::string line = sBotAffinityMgr.RenderLine("level_up", tier, member->getClass(), faction, vars);
                if (!line.empty())
                {
                    botAI->TellMaster(line);
                    sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                    ++speakers;
                }
            }
        }
    }

    void OnPlayerKilledByCreature(Creature* killer, Player* killed) override
    {
        if (!sPlayerbotAIConfig.AffinityEnable || !killed)
            return;

        Group* group = killed->GetGroup();
        if (!group)
            return;

        uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
        PlayerbotAI* killedBotAI = PlayerbotsMgr::instance().GetPlayerbotAI(killed);
        if (killedBotAI)
        {
            uint32 botGuid = killed->GetGUID().GetCounter();
            if (sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
            {
                uint8 faction = killed->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
                std::map<std::string, std::string> vars = {
                    {"bot", killed->GetName()},
                    {"target", killer ? killer->GetName() : "Boss"},
                };
                std::string line = sBotAffinityMgr.RenderLine("need_res", 2, killed->getClass(), faction, vars);
                if (!line.empty())
                {
                    killedBotAI->TellMaster(line);
                    sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                }
            }
            return;
        }

        // Real player died: 1-2 group bots react with wipe_sigh / wipe_argue / wipe_comfort
        static char const* const kWipeScenes[3] = {"wipe_sigh", "wipe_argue", "wipe_comfort"};
        uint32 playerGuid = killed->GetGUID().GetCounter();
        uint32 speakers = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref != nullptr; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == killed)
                continue;
            PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(member);
            if (!botAI)
                continue;

            uint32 botGuid = member->GetGUID().GetCounter();
            if (speakers < 2 && sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
            {
                uint8 tier = BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(playerGuid, botGuid));
                uint8 faction = member->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
                std::map<std::string, std::string> vars = {
                    {"player", killed->GetName()},
                    {"bot", member->GetName()},
                    {"target", killer ? killer->GetName() : "Boss"},
                };
                std::string scene = kWipeScenes[urand(0, 2)];
                std::string line = sBotAffinityMgr.RenderLine(scene, tier, member->getClass(), faction, vars);
                if (!line.empty())
                {
                    botAI->TellMaster(line);
                    sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                    ++speakers;
                }
            }
        }
    }

    void OnPlayerResurrect(Player* player, float /*restore_percent*/, bool& /*applySickness*/) override
    {
        if (!sPlayerbotAIConfig.AffinityEnable || !player)
            return;

        PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(player);
        if (!botAI)
            return;

        Group* group = player->GetGroup();
        if (!group)
            return;

        uint32 botGuid = player->GetGUID().GetCounter();
        uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
        for (GroupReference* ref = group->GetFirstMember(); ref != nullptr; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == player || PlayerbotsMgr::instance().GetPlayerbotAI(member) != nullptr)
                continue;

            uint32 playerGuid = member->GetGUID().GetCounter();
            sBotAffinityMgr.AddAffinity(playerGuid, botGuid, 10, "res_thanks", 4u, true);
            if (sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
            {
                uint8 tier = BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(playerGuid, botGuid));
                uint8 faction = player->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
                std::map<std::string, std::string> vars = {
                    {"player", member->GetName()},
                    {"bot", player->GetName()},
                };
                std::string line = sBotAffinityMgr.RenderLine("res_thanks", tier, player->getClass(), faction, vars);
                if (!line.empty())
                {
                    botAI->TellMaster(line);
                    sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                }
            }
            break;
        }
    }

    void OnPlayerBeforePetitionSign(Player* player, ObjectGuid /*petitionGuid*/, bool& alreadySignedByAccount) override
    {
        if (!alreadySignedByAccount)
            return;

        // bots share accounts, so the same-account rule must not stop them from signing each other
        if (PlayerbotsMgr::instance().GetPlayerbotAI(player) != nullptr)
            alreadySignedByAccount = false;
    }

    bool OnPlayerBeforeTeleport(Player* /*player*/, uint32 /*mapid*/, float /*x*/, float /*y*/, float /*z*/,
                                float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override
    {
        /* for now commmented out until proven its actually required
        * havent seen any proof CleanVisibilityReferences() is needed

        // If the player is not safe to touch, do nothing
        if (!player)
            return true;

        // If same map or not in world do nothing
        if (!player->IsInWorld() || player->GetMapId() == mapid)
            return true;

        // If this is a SelfBot, do nothing
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
        if (!botAI || IsSelfBot(player))
            return true;

        // Cross-map bot teleport: defer visibility reference cleanup.
        // CleanVisibilityReferences() erases this bot's GUID from other objects' visibility containers.
        // This is intentionally done via the event queue (instead of directly here) because erasing
        // from other players' visibility maps inside the teleport call stack can hit unsafe re-entrancy
        // or iterator invalidation while visibility updates are in progress
        ObjectGuid guid = player->GetGUID();
        player->m_Events.AddEventAtOffset(
            [guid, mapid]()
            {
                // do nothing, if the player is not safe to touch
                Player* p = ObjectAccessor::FindPlayer(guid);
                if (!p || !p->IsInWorld() || p->IsDuringRemoveFromWorld())
                    return;

                // do nothing if we are already on the target map
                if (p->GetMapId() == mapid)
                    return;

                p->GetObjectVisibilityContainer().CleanVisibilityReferences();
            },
            Milliseconds(0));

        */

        return true;
    }

    // Bots update map strategies in HandleTeleportAck, which selfbots never reach.
    void OnPlayerMapChanged(Player* player) override
    {
        FixDeathKnightTalents(player);

        if (!IsSelfBot(player))
            return;

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);

        if (sPlayerbotAIConfig.ApplyInstanceStrategies)
            botAI->ApplyInstanceStrategies(player->GetMapId(), true);

        if (sPlayerbotAIConfig.RestrictHealerDPS)
            botAI->EvaluateHealerDpsStrategy();
    }

    void OnPlayerAfterUpdate(Player* player, uint32 diff) override
    {
        PlayerbotAI* const botAI = PlayerbotsMgr::instance().GetPlayerbotAI(player);

        if (botAI != nullptr)
        {
            botAI->UpdateAI(diff);
            if (sPlayerbotAIConfig.HumanizeChatEnable && !player->IsInCombat() && player->IsAlive() &&
                player->GetGroup() && urand(0, 10000) < 2)
            {
                uint32 botGuid = player->GetGUID().GetCounter();
                uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
                if (sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
                {
                    if (Player* master = botAI->GetMaster())
                    {
                        static char const* const kIdleScenes[3] = {"afk_excuse", "input_lag", "repair_city"};
                        uint32 playerGuid = master->GetGUID().GetCounter();
                        uint8 tier = BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(playerGuid, botGuid));
                        uint8 faction = player->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
                        std::map<std::string, std::string> vars = {
                            {"player", master->GetName()},
                            {"bot", player->GetName()},
                        };
                        std::string line =
                            sBotAffinityMgr.RenderLine(kIdleScenes[urand(0, 2)], tier, player->getClass(), faction, vars);
                        if (!line.empty())
                        {
                            botAI->TellMaster(line);
                            sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                        }
                    }
                }
            }
        }

        if (PlayerbotMgr* playerbotMgr = GET_PLAYERBOT_MGR(player))
        {
            playerbotMgr->UpdateAI(diff);
        }
    }

    using PlayerScript::OnPlayerCanUseChat;  // keep the base overloads visible

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 lang, std::string& msg, Player* receiver) override
    {
        if (type == CHAT_MSG_CHANNEL && lang != LANG_ADDON && player && !GET_PLAYERBOT_AI(player) &&
            sConfigMgr->GetOption<bool>("Playerbots.TopicChat.Enable", true))
        {
            uint8 kind = 0;
            if (msg.find("组队") != std::string::npos || msg.find("副本") != std::string::npos) kind = 1;
            else if (msg.find("求带") != std::string::npos || msg.find("带我") != std::string::npos) kind = 2;
            else if (msg.find("治疗") != std::string::npos || msg.find("奶妈") != std::string::npos) kind = 3;
            if (kind && g_topicPendingReplies.size() < 4 && urand(0, 1) == 0)
                g_topicPendingReplies.push_back({player->GetName(), static_cast<uint8>(player->GetTeamId()), kind, urand(4000, 12000)});
        }
        if (type != CHAT_MSG_WHISPER || lang == LANG_ADDON)
        {
            return true;
        }

        PlayerbotAI* const botAI = PlayerbotsMgr::instance().GetPlayerbotAI(receiver);

        if (botAI == nullptr)
        {
            return true;
        }

        botAI->HandleCommand(type, msg, player);

        // hotfix; otherwise the server will crash when whispering logout
        // https://github.com/mod-playerbots/mod-playerbots/pull/1838
        // TODO: find the root cause and solve it. (does not happen in party chat)
        if (msg == "logout")
            return false;

        return true;
    }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 lang, std::string& msg, Group* group) override
    {
        // Addon traffic (DBM, Carbonite, ...) is no bot command; its text used to trigger item commands like trade.
        if (lang == LANG_ADDON)
            return true;

        for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
        {
            Player* const member = itr->GetSource();

            if (member == nullptr)
                continue;

            PlayerbotAI* const botAI = PlayerbotsMgr::instance().GetPlayerbotAI(member);

            if (botAI == nullptr)
                continue;

            botAI->HandleCommand(type, msg, player);
        }

        return true;
    }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 lang, std::string& msg, Guild* /*guild*/) override
    {
        if (type != CHAT_MSG_GUILD || lang == LANG_ADDON)
            return true;

        PlayerbotMgr* playerbotMgr = PlayerbotsMgr::instance().GetPlayerbotMgr(player);

        if (playerbotMgr == nullptr)
            return true;

        for (PlayerBotMap::const_iterator it = playerbotMgr->GetPlayerBotsBegin(); it != playerbotMgr->GetPlayerBotsEnd(); ++it)
        {
            Player* const bot = it->second;

            if (bot == nullptr)
                continue;

            if (bot->GetGuildId() != player->GetGuildId())
                continue;

            PlayerbotsMgr::instance().GetPlayerbotAI(bot)->HandleCommand(type, msg, player);
        }

        return true;
    }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 /*lang*/, std::string& msg, Channel* channel) override
    {
        PlayerbotMgr* const playerbotMgr = PlayerbotsMgr::instance().GetPlayerbotMgr(player);

        if (playerbotMgr != nullptr && channel->GetFlags() & 0x18)
            playerbotMgr->HandleCommand(type, msg);

        sRandomPlayerbotMgr.HandleCommand(type, msg, player);

        return true;
    }

    bool OnPlayerBeforeAchievementComplete(Player* player, AchievementEntry const* achievement) override
    {
        if ((sRandomPlayerbotMgr.IsRandomBot(player) || sRandomPlayerbotMgr.IsAddclassBot(player)) &&
            (achievement->flags & (ACHIEVEMENT_FLAG_REALM_FIRST_REACH | ACHIEVEMENT_FLAG_REALM_FIRST_KILL)))
        {
            return false;
        }

        return true;
    }

    void OnPlayerGiveXP(Player* player, uint32& amount, Unit* /*victim*/, uint8 /*xpSource*/) override
    {
        // early return
        if (sPlayerbotAIConfig.RandomBotXPRate == 1.0 || !player)
            return;

        // no XP multiplier, when player is no bot.
        if (!player->GetSession()->IsHeadless() || !sRandomPlayerbotMgr.IsRandomBot(player))
            return;

        // no XP multiplier, when bot is in a group with a real player.
        if (Group* group = player->GetGroup())
        {
            for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
            {
                Player* member = gref->GetSource();
                if (!member)
                    continue;

                if (!member->GetSession()->IsHeadless())
                    return;
            }
        }

        // otherwise apply bot XP multiplier.
        amount = static_cast<uint32>(std::round(static_cast<float>(amount) * sPlayerbotAIConfig.RandomBotXPRate));
    }
};

class PlayerbotsMiscScript : public MiscScript
{
public:
    PlayerbotsMiscScript() : MiscScript("PlayerbotsMiscScript", {MISCHOOK_ON_DESTRUCT_PLAYER}) {}

    void OnDestructPlayer(Player* player) override
    {
        PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(player);

        if (botAI != nullptr)
            delete botAI;

        if (PlayerbotMgr* playerbotMgr = GET_PLAYERBOT_MGR(player))
            delete playerbotMgr;
    }
};

class PlayerbotsServerScript : public ServerScript
{
public:
    PlayerbotsServerScript() : ServerScript("PlayerbotsServerScript", {
        SERVERHOOK_ON_PACKET_SENT,
        SERVERHOOK_CAN_PACKET_RECEIVE
    }) {}

    void OnPacketSent(WorldSession* session, WorldPacket const& packet) override
    {
        Player* player = session->GetPlayer();

        if (player == nullptr)
            return;

        PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(player);

        if (botAI != nullptr)
            botAI->HandleBotOutgoingPacket(packet);

        if (PlayerbotMgr* playerbotMgr = GET_PLAYERBOT_MGR(player))
            playerbotMgr->HandleMasterOutgoingPacket(packet);
    }

    bool CanPacketReceive(WorldSession* session, WorldPacket const& packet) override
    {
        if (Player* player = session->GetPlayer())
            if (PlayerbotMgr* playerbotMgr = GET_PLAYERBOT_MGR(player))
                playerbotMgr->HandleMasterIncomingPacket(packet);

        return true;
    }
};

class PlayerbotsSessionScript : public SessionScript
{
public:
    PlayerbotsSessionScript() : SessionScript("PlayerbotsSessionScript", {
        SESSIONHOOK_ON_UPDATE
    }) {}

    // Runs on the world thread for every real session: drains the packet queues of the bots it owns
    void OnSessionUpdate(WorldSession* session, uint32 /*diff*/) override
    {
        if (Player* player = session->GetPlayer())
            if (PlayerbotMgr* playerbotMgr = GET_PLAYERBOT_MGR(player))
                playerbotMgr->UpdateSessions();
    }
};

class PlayerbotsAllMapScript : public AllMapScript
{
public:
    PlayerbotsAllMapScript() : AllMapScript("PlayerbotsAllMapScript", {
        ALLMAPHOOK_CAN_SEND_OBJECT_UPDATES_TO_PLAYER
    }) {}

    // Bots have no client to render object updates; only self bots still need them
    bool CanSendObjectUpdatesToPlayer(Map* /*map*/, Player* player) override
    {
        PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(player);

        if (botAI == nullptr)
            return true;

        return IsSelfBot(player);
    }
};

class PlayerbotsGlobalScript : public GlobalScript
{
public:
    PlayerbotsGlobalScript() : GlobalScript("PlayerbotsGlobalScript", {
        GLOBALHOOK_CAN_CREATE_LFG_PROPOSAL
    }) {}

    // Never form a dungeon group made only of bots
    bool CanCreateLfgProposal(lfg::Lfg5Guids const& guids) override
    {
        for (ObjectGuid const& guid : guids.guids)
        {
            Player* player = ObjectAccessor::FindPlayer(guid);

            if (guid.IsGroup() || IsRealPlayer(player) || IsSelfBot(player))
                return true;
        }

        return false;
    }
};

class PlayerbotsWorldScript : public WorldScript
{
public:
    PlayerbotsWorldScript() : WorldScript("PlayerbotsWorldScript", {
        WORLDHOOK_ON_BEFORE_WORLD_INITIALIZED,
        WORLDHOOK_ON_UPDATE,
        WORLDHOOK_ON_SHUTDOWN
    }) {}

    void OnBeforeWorldInitialized() override
    {
        // Before modifying the following messages, please make sure it does not violate the GNU GPLv2
        // license especially if you are distributing a repack or hosting a public server
        // e.g. you can replace the URL with your own repository,
        // but it should be publicly accessible and include all modifications you've made
        LOG_INFO("server.loading", "╔══════════════════════════════════════════════════════════╗");
        LOG_INFO("server.loading", "║                                                          ║");
        LOG_INFO("server.loading", "║              AzerothCore Playerbots Module               ║");
        LOG_INFO("server.loading", "║                                                          ║");
        LOG_INFO("server.loading", "╟──────────────────────────────────────────────────────────╢");
        LOG_INFO("server.loading", "║     mod-playerbots is a community-driven open-source     ║");
        LOG_INFO("server.loading", "║  project based on AzerothCore, licensed under GNU GPLv2  ║");
        LOG_INFO("server.loading", "╟──────────────────────────────────────────────────────────╢");
        LOG_INFO("server.loading", "║     https://github.com/mod-playerbots/mod-playerbots     ║");
        LOG_INFO("server.loading", "╚══════════════════════════════════════════════════════════╝");

        uint32 oldMSTime = getMSTime();

        LOG_INFO("server.loading", " ");
        LOG_INFO("server.loading", "Load Playerbots Config...");

        sPlayerbotAIConfig.Initialize();

        LOG_INFO("server.loading", ">> Loaded playerbots config in {} ms", GetMSTimeDiffToNow(oldMSTime));
        LOG_INFO("server.loading", " ");

        PlayerbotSpellRepository::Instance().Initialize();
        CheckMountStateAction::LoadPreferredMounts();

        LOG_INFO("server.loading", "Loading gather node index...");
        GatherNodeMgr::instance().Load();

        LOG_INFO("server.loading", "Playerbots World Thread Processor initialized");
    }

    void OnUpdate(uint32 diff) override
    {
        PlayerbotHolder::UpdatePendingLogins();  // Headless sessions whose login holder is in flight
        sRandomPlayerbotMgr.UpdateSessions();  // Per-bot packet queues, world thread only
        PlayerbotWorldThreadProcessor::instance().Update(diff);
        sRandomPlayerbotMgr.UpdateAI(diff);  // World thread only
        UpdateAmbientChatter(diff);
        UpdateTopicChat(diff);
    }

private:
    // Ambient chatter: every HumanizeChat.WorldChannelCooldownSec..+45s pick one
    // random online bot to say a city_idle/greeting line in zhCN general or the
    // world channel, so channels are not silent between broadcast events.
    void UpdateAmbientChatter(uint32 diff)
    {
        if (!sPlayerbotAIConfig.HumanizeChatEnable || !sPlayerbotAIConfig.HumanizeChatWorldChannelEnable)
            return;
        if (_convActive)
            return;  // topic conversation owns the world channel

        _chatterTimer += diff;
        if (_chatterTimer < _chatterIntervalMs)
            return;
        _chatterTimer = 0;
        uint32 const baseSec = std::max<uint32>(30, sPlayerbotAIConfig.HumanizeChatWorldChannelCooldownSec);
        _chatterIntervalMs = urand(baseSec, baseSec + 45) * 1000;

        PlayerBotMap bots = sRandomPlayerbotMgr.GetAllBots();
        if (bots.empty())
        {
            LOG_INFO("playerbots", "AmbientChatter: no bots in map");
            return;
        }

        // Zones with a real (non-bot) player online, for general-channel chatter.
        std::vector<uint32> realZones;
        for (auto const& [guid, session] : sWorldSessionMgr->GetAllSessions())
        {
            Player* plr = session ? session->GetPlayer() : nullptr;
            if (plr && plr->IsInWorld() && !sRandomPlayerbotMgr.IsRandomBot(plr->GetGUID().GetCounter()) &&
                !GET_PLAYERBOT_AI(plr))
                realZones.push_back(plr->GetZoneId());
        }

        auto it = bots.begin();
        std::advance(it, urand(0, static_cast<uint32>(bots.size()) - 1));
        for (uint32 tries = 0; tries < 40; ++tries, ++it)
        {
            if (it == bots.end())
                it = bots.begin();
            Player* bot = it->second;
            if (!bot || !bot->IsInWorld() || !bot->IsAlive() || bot->IsInCombat() || bot->GetLevel() < 10)
                continue;
            PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
            if (!botAI)
                continue;
            uint32 botGuid = bot->GetGUID().GetCounter();
            uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
            if (!sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
                continue;

            static char const* const kScenes[2] = {"city_idle", "greeting"};
            uint8 faction = bot->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
            std::string zhZone = PlayerbotAI::GetZhZoneName(bot->GetZoneId());
            std::map<std::string, std::string> vars = {{"bot", bot->GetName()},
                                                       {"zone", zhZone.empty() ? std::string("这里") : zhZone},
                                                       {"player", bot->GetName()},
                                                       {"target", zhZone.empty() ? std::string("这里") : zhZone}};
            std::string line = sBotAffinityMgr.RenderLine(kScenes[urand(0, 1)], static_cast<uint8>(urand(1, 2)),
                                                          bot->getClass(), faction, vars);
            if (line.empty())
                continue;
            // Skip lines where the bot says its own name.
            if (line.find(bot->GetName()) != std::string::npos)
                continue;
            // Skip lines mixing in English words (English mob names etc.).
            if (HasEnglishWord(line))
                continue;

            ChannelMgr* cMgr = ChannelMgr::forTeam(bot->GetTeamId());
            if (!cMgr)
                continue;

            // Prefer the world channel; ensure membership before speaking
            // (Channel::Say silently drops non-members).
            bool useGeneral = !realZones.empty() && urand(0, 2) == 0 &&
                              std::find(realZones.begin(), realZones.end(), bot->GetZoneId()) != realZones.end();
            bool said = false;
            std::string chanName;
            if (!useGeneral)
            {
                Channel* world = cMgr->GetJoinChannel("World", ChatChannelId(0));
                if (world)
                {
                    world->JoinChannel(bot, "");
                    world->Say(bot->GetGUID(), line.c_str(), LANG_UNIVERSAL);
                    said = true;
                    chanName = world->GetName();
                }
            }
            if (!said && useGeneral)
            {
                said = botAI->SayToChannel(line, ChatChannelId::GENERAL);
                chanName = "general-zh";
            }
            if (!said && !useGeneral)
            {
                // World failed; fall back to general so the line is not lost.
                said = botAI->SayToChannel(line, ChatChannelId::GENERAL);
                chanName = "general-fallback";
            }
            LOG_INFO("playerbots", "AmbientChatter: bot={} zone={} chan={} said={} line={}", bot->GetName(),
                     bot->GetZoneId(), chanName, said ? 1 : 0, line);
            if (said)
            {
                sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
                return;
            }
        }
        LOG_INFO("playerbots", "AmbientChatter: no eligible bot this round (bots={})", bots.size());
    }


    // ---- TopicChat: multi-bot topic conversations in the world channel ----
    struct TopicLine { std::string role; std::string line; };
    struct Topic { uint32 id = 0; std::string title; uint32 depth = 0; std::vector<TopicLine> lines; };

    void LoadTopics()
    {
        _topics.clear();
        _digressLines.clear();
        _closerLines.clear();
        QueryResult tr = PlayerbotsDatabase.Query(
            "SELECT `id`, `title`, `depth` FROM `bot_topic` WHERE `enabled` = 1 AND `expire_date` >= CURDATE()");
        if (tr)
        {
            do
            {
                Field* f = tr->Fetch();
                Topic t; t.id = f[0].Get<uint32>(); t.title = f[1].Get<std::string>(); t.depth = f[2].Get<uint32>();
                _topics.push_back(std::move(t));
            } while (tr->NextRow());
        }
        QueryResult lr = PlayerbotsDatabase.Query(
            "SELECT `topic_id`, `role`, `line` FROM `bot_topic_line` ORDER BY `topic_id`, `seq`");
        if (lr)
        {
            do
            {
                Field* f = lr->Fetch();
                uint32 tid = f[0].Get<uint32>();
                std::string role = f[1].Get<std::string>();
                std::string line = f[2].Get<std::string>();
                if (tid == 0)
                {
                    if (role == "closer") _closerLines.push_back(line);
                    else _digressLines.push_back(line);
                    continue;
                }
                for (auto& t : _topics)
                    if (t.id == tid) { t.lines.push_back({role, line}); break; }
            } while (lr->NextRow());
        }
        uint32 deepCount = 0; for (auto const& t : _topics) if (t.depth > 0) ++deepCount;
        LOG_INFO("playerbots", "TopicChat: loaded {} topics ({} deep), {} digress lines", _topics.size(), deepCount, _digressLines.size());
    }

    Player* PickTopicBot(uint8 teamId, std::vector<uint32> const& exclude)
    {
        PlayerBotMap bots = sRandomPlayerbotMgr.GetAllBots();
        if (bots.empty()) return nullptr;
        auto it = bots.begin();
        std::advance(it, urand(0, static_cast<uint32>(bots.size()) - 1));
        for (uint32 tries = 0; tries < 80; ++tries, ++it)
        {
            if (it == bots.end()) it = bots.begin();
            Player* bot = it->second;
            if (!bot || !bot->IsInWorld() || !bot->IsAlive() || bot->IsInCombat() || bot->GetLevel() < 10)
                continue;
            if (static_cast<uint8>(bot->GetTeamId()) != teamId)
                continue;
            uint32 guid = bot->GetGUID().GetCounter();
            if (std::find(exclude.begin(), exclude.end(), guid) != exclude.end())
                continue;
            return bot;
        }
        return nullptr;
    }

    bool SayWorld(Player* bot, std::string const& line)
    {
        ChannelMgr* cMgr = ChannelMgr::forTeam(bot->GetTeamId());
        if (!cMgr) return false;
        Channel* world = cMgr->GetJoinChannel("World", ChatChannelId(0));
        if (!world) return false;
        world->JoinChannel(bot, "");
        world->Say(bot->GetGUID(), line.c_str(), LANG_UNIVERSAL);
        return true;
    }

    static std::string ReplaceAll(std::string s, std::string const& from, std::string const& to)
    {
        size_t pos = 0;
        while ((pos = s.find(from, pos)) != std::string::npos)
        {
            s.replace(pos, from.size(), to);
            pos += to.size();
        }
        return s;
    }

    void StartConversation()
    {
        if (_topics.empty()) return;
        uint32 idx = urand(0, static_cast<uint32>(_topics.size()) - 1);
        if (_topics.size() > 1 && idx == _lastTopicIdx)
            idx = (idx + 1) % _topics.size();
        _lastTopicIdx = idx;
        _convTeam = urand(0, 1) ? static_cast<uint8>(TEAM_ALLIANCE) : static_cast<uint8>(TEAM_HORDE);
        _convDeep = _topics[idx].depth > 0;
        _convBots.clear();
        for (int i = 0, want = _convDeep ? 4 : 3; i < want; ++i)
        {
            Player* bot = PickTopicBot(_convTeam, _convBots);
            if (bot) _convBots.push_back(bot->GetGUID().GetCounter());
        }
        if (_convBots.size() < 2) return;
        _convActive = true;
        _convSaid = 0;
        // No-repeat: cap length by unique lines available (opener + replies
        // + digress slots + closer), so a conversation never replays lines.
        uint32 replyCount = 0;
        for (auto const& tl : _topics[idx].lines)
            if (tl.role == "reply" || tl.role == "clash") ++replyCount;
        uint32 digressSlots = std::min<uint32>(static_cast<uint32>(_digressLines.size()), replyCount / 3 + 1);
        uint32 capacity = 1 + replyCount + digressSlots + 1;
        _convTotal = std::min(_convDeep ? urand(60, 100) : urand(32, 44), capacity);
        _convReplyIdx = 0;
        _convReplyOrder.clear();
        _convDigressIdx = 0;
        _convDigressOrder.clear();
        _convLastReply.clear();
        _convTimer = 0;
        _convIntervalMs = 1000;
        _convPrevSpeaker.clear();
        LOG_INFO("playerbots", "TopicChat: start topic='{}' deep={} bots={} total={}", _topics[idx].title, _convDeep ? 1 : 0, _convBots.size(), _convTotal);
    }

    void UpdateTopicChat(uint32 diff)
    {
        if (!sConfigMgr->GetOption<bool>("Playerbots.TopicChat.Enable", true))
            return;

        _topicReloadTimer += diff;
        if (_topics.empty() || _topicReloadTimer >= 600000)
        {
            _topicReloadTimer = 0;
            LoadTopics();
        }

        // Replies to real players.
        for (auto& pr : g_topicPendingReplies)
        {
            if (pr.delayMs > diff) { pr.delayMs -= diff; continue; }
            pr.delayMs = 0;
            Player* bot = PickTopicBot(pr.teamId, {});
            if (!bot) continue;
            static char const* const kReplies[4][3] = {
                {"", "", ""},
                {"组队算我一个，什么本？", "我来，刚打完手头这个", "组我组我，装备还行"},
                {"来来来，我带你", "跟上我，包过", "我小号正好要刷，一起"},
                {"奶妈在此，组我", "治疗来了，稳的", "我切治疗天赋等我一下"}};
            std::string line = kReplies[pr.kind][urand(0, 2)];
            if (SayWorld(bot, line))
                LOG_INFO("playerbots", "TopicChat: humanReply bot={} to={} line={}", bot->GetName(), pr.playerName, line);
        }
        g_topicPendingReplies.erase(std::remove_if(g_topicPendingReplies.begin(), g_topicPendingReplies.end(),
            [](TopicPendingReply const& pr) { return pr.delayMs == 0; }), g_topicPendingReplies.end());

        if (!_convActive)
        {
            _nextConvTimer += diff;
            uint32 gapMs = sConfigMgr->GetOption<uint32>("Playerbots.TopicChat.GapSec", 180) * 1000;
            if (_nextConvTimer >= gapMs)
            {
                _nextConvTimer = 0;
                StartConversation();
            }
            return;
        }

        _convTimer += diff;
        if (_convTimer < _convIntervalMs)
            return;
        _convTimer = 0;
        uint32 minSec = sConfigMgr->GetOption<uint32>("Playerbots.TopicChat.MinIntervalSec", 8);
        uint32 maxSec = std::max(minSec, sConfigMgr->GetOption<uint32>("Playerbots.TopicChat.MaxIntervalSec", 25));
        if (_convDeep) maxSec = std::min(maxSec, sConfigMgr->GetOption<uint32>("Playerbots.TopicChat.DeepMaxIntervalSec", 18));
        _convIntervalMs = urand(minSec, maxSec) * 1000;

        Topic const& topic = _topics[_lastTopicIdx];
        // Rotate speakers, avoid same bot twice in a row.
        uint32 guid = _convBots[urand(0, static_cast<uint32>(_convBots.size()) - 1)];
        if (guid == _convLastGuid && _convBots.size() > 1)
            guid = _convBots[(std::find(_convBots.begin(), _convBots.end(), guid) - _convBots.begin() + 1) % _convBots.size()];
        Player* bot = ObjectAccessor::FindPlayer(ObjectGuid::Create<HighGuid::Player>(guid));
        if (!bot || !bot->IsInWorld() || !bot->IsAlive())
        {
            Player* repl = PickTopicBot(_convTeam, _convBots);
            if (!repl) { _convActive = false; return; }
            std::replace(_convBots.begin(), _convBots.end(), guid, repl->GetGUID().GetCounter());
            bot = repl;
            guid = bot->GetGUID().GetCounter();
        }

        std::string line;
        if (_convSaid == 0)
        {
            for (auto const& tl : topic.lines)
                if (tl.role == "opener") { line = tl.line; break; }
        }
        else if (_convSaid + 1 >= _convTotal && !_closerLines.empty())
        {
            line = _closerLines[urand(0, static_cast<uint32>(_closerLines.size()) - 1)];
        }
        else
        {
            // No-repeat pools: each reply/digress line used at most once
            // per conversation; when both run out, close the topic.
            std::vector<std::string> replies;
            for (auto const& tl : topic.lines)
                if (tl.role == "reply" || tl.role == "clash") replies.push_back(tl.line);
            if (_convReplyOrder.size() != replies.size())
            {
                _convReplyOrder.resize(replies.size());
                for (size_t i = 0; i < replies.size(); ++i) _convReplyOrder[i] = static_cast<uint32>(i);
                for (size_t i = replies.size(); i > 1; --i)
                    std::swap(_convReplyOrder[i - 1], _convReplyOrder[urand(0, static_cast<uint32>(i) - 1)]);
            }
            if (_convDigressOrder.size() != _digressLines.size())
            {
                _convDigressOrder.resize(_digressLines.size());
                for (size_t i = 0; i < _digressLines.size(); ++i) _convDigressOrder[i] = static_cast<uint32>(i);
                for (size_t i = _digressLines.size(); i > 1; --i)
                    std::swap(_convDigressOrder[i - 1], _convDigressOrder[urand(0, static_cast<uint32>(i) - 1)]);
            }
            bool wantDigress = (_convSaid % 4 == 3);
            bool hasReply = _convReplyIdx < _convReplyOrder.size();
            bool hasDigress = _convDigressIdx < _convDigressOrder.size();
            if (wantDigress && hasDigress)
                line = _digressLines[_convDigressOrder[_convDigressIdx++]];
            else if (hasReply)
            {
                line = replies[_convReplyOrder[_convReplyIdx++]];
                _convLastReply = line;
            }
            else if (hasDigress)
                line = _digressLines[_convDigressOrder[_convDigressIdx++]];
            else if (!_closerLines.empty())
            {
                line = _closerLines[urand(0, static_cast<uint32>(_closerLines.size()) - 1)];
                _convTotal = _convSaid + 1;
            }
        }
        if (line.empty()) { _convActive = false; return; }
        line = ReplaceAll(line, "{topic}", topic.title);
        line = ReplaceAll(line, "{prev}", _convPrevSpeaker.empty() ? std::string("楼上") : _convPrevSpeaker);
        line = ReplaceAll(line, "{bot}", bot->GetName());
        // Skip lines where the bot says its own name or mixes in English
        // words; move on quickly.
        if (line.find(bot->GetName()) != std::string::npos || HasEnglishWord(line))
        {
            LOG_INFO("playerbots", "TopicChat: skip self-name/english line bot={} line={}", bot->GetName(), line);
            ++_convSaid;
            _convIntervalMs = 1000;
            if (_convSaid >= _convTotal)
            {
                _convActive = false;
                _nextConvTimer = 0;
                LOG_INFO("playerbots", "TopicChat: end topic='{}'", topic.title);
            }
            return;
        }

        if (SayWorld(bot, line))
        {
            ++_convSaid;
            _convLastGuid = guid;
            _convPrevSpeaker = bot->GetName();
            LOG_INFO("playerbots", "TopicChat: topic='{}' bot={} n={}/{} line={}", topic.title, bot->GetName(), _convSaid, _convTotal, line);
        }
        if (_convSaid >= _convTotal)
        {
            _convActive = false;
            _nextConvTimer = 0;
            LOG_INFO("playerbots", "TopicChat: end topic='{}'", topic.title);
        }
    }

    std::vector<Topic> _topics;
    std::vector<std::string> _digressLines;
    std::vector<std::string> _closerLines;
    uint32 _topicReloadTimer = 600000;
    uint32 _lastTopicIdx = UINT32_MAX;
    bool _convActive = false;
    bool _convDeep = false;
    std::vector<uint32> _convReplyOrder;
    std::string _convLastReply;
    uint8 _convTeam = 0;
    std::vector<uint32> _convBots;
    uint32 _convSaid = 0;
    uint32 _convTotal = 0;
    uint32 _convReplyIdx = 0;
    std::vector<uint32> _convDigressOrder;
    uint32 _convDigressIdx = 0;
    uint32 _convTimer = 0;
    uint32 _convIntervalMs = 1000;
    uint32 _convLastGuid = 0;
    std::string _convPrevSpeaker;
    uint32 _nextConvTimer = 840000;  // first conversation ~1 min after start

    uint32 _chatterTimer = 0;
    uint32 _chatterIntervalMs = 60000;

    // Runs before the sessions are kicked on server shutdown
    void OnShutdown() override
    {
        LOG_INFO("playerbots", "Logging out all bots...");
        sRandomPlayerbotMgr.LogoutAllBots();
        PlayerbotHolder::ClearPendingLogins();
    }
};

class PlayerBotsBGScript : public BGScript
{
public:
    PlayerBotsBGScript() : BGScript("PlayerBotsBGScript") {}

    void OnBattlegroundStart(Battleground* bg) override
    {
        BGStrategyData data;
        BattlegroundTypeId bgType = bg->GetBgTypeID();
        if (bgType == BATTLEGROUND_RB)  // a random-queue game: the rolled map
            bgType = bg->GetBgTypeID(true);

        switch (bgType)
        {
            case BATTLEGROUND_WS:
                data.allianceStrategy = urand(0, WS_STRATEGY_MAX - 1);
                data.hordeStrategy = urand(0, WS_STRATEGY_MAX - 1);
                break;
            case BATTLEGROUND_AB:
                data.allianceStrategy = urand(0, AB_STRATEGY_MAX - 1);
                data.hordeStrategy = urand(0, AB_STRATEGY_MAX - 1);
                break;
            case BATTLEGROUND_AV:
                data.allianceStrategy = urand(0, AV_STRATEGY_MAX - 1);
                data.hordeStrategy = urand(0, AV_STRATEGY_MAX - 1);
                break;
            case BATTLEGROUND_EY:
                data.allianceStrategy = urand(0, EY_STRATEGY_MAX - 1);
                data.hordeStrategy = urand(0, EY_STRATEGY_MAX - 1);
                break;
            default:
                break;
        }

        BGTactics::SetBotStrategies(bg->GetInstanceID(), data);
    }

    void OnBattlegroundEnd(Battleground* bg, TeamId /*winnerTeam*/) override
    {
        BGTactics::ClearBotStrategies(bg->GetInstanceID());
    }
};

// Workaround for missing InitEnabledHooksIfNeeded for new BattlefieldScript in ScriptMgr
class PlayerbotsBattlefieldScript : public BattlefieldScript
{
public:
    PlayerbotsBattlefieldScript() : BattlefieldScript("PlayerbotsBattlefieldScript") { }
};

void AddPlayerbotsSecureLoginScripts();
void AddPlayerbotsSelfBotAfkScripts();
void AddSC_Aq40BotScripts();
void AddSC_BlackTempleBotScripts();
void AddSC_HyjalBotScripts();
void AddSC_IcecrownBotScripts();
void AddSC_MagtheridonBotScripts();
void AddSC_RubySanctumBotScripts();
void AddSC_SerpentshrineCavernBotScripts();
void AddSC_TempestKeepBotScripts();
void AddSC_SunwellBotScripts();
void AddSC_randombot_level_mgr();

class PlayerbotsAffinityGroupScript : public GroupScript
{
public:
    PlayerbotsAffinityGroupScript() : GroupScript("PlayerbotsAffinityGroupScript") {}

    void OnAddMember(Group* /*group*/, ObjectGuid guid) override
    {
        if (!sPlayerbotAIConfig.AffinityEnable)
            return;

        Player* member = ObjectAccessor::FindPlayer(guid);
        if (!member)
            return;
        PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(member);
        if (!botAI)
            return;

        uint32 botGuid = member->GetGUID().GetCounter();
        uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
        if (!sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
            return;

        if (Player* master = botAI->GetMaster())
        {
            uint8 tier =
                BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(master->GetGUID().GetCounter(), botGuid));
            uint8 faction = member->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
            std::map<std::string, std::string> vars = {
                {"player", master->GetName()},
                {"bot", member->GetName()},
            };
            std::string line = sBotAffinityMgr.RenderLine("group_join", tier, member->getClass(), faction, vars);
            if (!line.empty())
            {
                botAI->TellMaster(line);
                sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
            }
        }
    }

    void OnRemoveMember(Group* /*group*/, ObjectGuid guid, RemoveMethod /*method*/, ObjectGuid /*kicker*/,
                        char const* /*reason*/) override
    {
        if (!sPlayerbotAIConfig.AffinityEnable)
            return;

        Player* member = ObjectAccessor::FindPlayer(guid);
        if (!member)
            return;
        PlayerbotAI* botAI = PlayerbotsMgr::instance().GetPlayerbotAI(member);
        if (!botAI)
            return;

        uint32 botGuid = member->GetGUID().GetCounter();
        uint32 nowSec = static_cast<uint32>(GameTime::GetGameTime().count());
        if (!sBotAffinityMgr.CanBotSpeak(botGuid, nowSec))
            return;

        if (Player* master = botAI->GetMaster())
        {
            uint8 tier =
                BotAffinityMgr::GetTier(sBotAffinityMgr.GetAffinity(master->GetGUID().GetCounter(), botGuid));
            uint8 faction = member->GetTeamId() == TEAM_ALLIANCE ? 1 : 2;
            std::map<std::string, std::string> vars = {
                {"player", master->GetName()},
                {"bot", member->GetName()},
            };
            std::string line = sBotAffinityMgr.RenderLine("group_leave", tier, member->getClass(), faction, vars);
            if (!line.empty())
            {
                botAI->TellMaster(line);
                sBotAffinityMgr.MarkBotSpoke(botGuid, nowSec);
            }
        }
    }
};

void AddPlayerbotsScripts()
{
    new PlayerbotsBattlefieldScript();
    new PlayerbotsDatabaseScript();
    new PlayerbotsPlayerScript();
    new PlayerbotsAutoAttackUnitScript();
    new PlayerbotsMiscScript();
    new PlayerbotsServerScript();
    new PlayerbotsSessionScript();
    new PlayerbotsAllMapScript();
    new PlayerbotsGlobalScript();
    new PlayerbotsWorldScript();
    new PlayerBotsBGScript();
    new PlayerbotsAffinityGroupScript();
    AddPlayerbotsSecureLoginScripts();
    AddPlayerbotsSelfBotAfkScripts();
    AddPlayerbotsCommandscripts();
    PlayerBotsGuildValidationScript();
    AddSC_Aq40BotScripts();
    AddSC_BlackTempleBotScripts();
    AddSC_HyjalBotScripts();
    AddSC_IcecrownBotScripts();
    AddSC_MagtheridonBotScripts();
    AddSC_RubySanctumBotScripts();
    AddSC_SerpentshrineCavernBotScripts();
    AddSC_TempestKeepBotScripts();
    AddSC_SunwellBotScripts();
    AddSC_randombot_level_mgr();
}
