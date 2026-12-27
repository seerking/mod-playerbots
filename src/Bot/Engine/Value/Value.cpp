/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Value.h"
#include "ObjectAccessor.h"
#include "PerfMonitor.h"
#include "Playerbots.h"
#include "Timer.h"

UnitCalculatedValue::UnitCalculatedValue(PlayerbotAI* botAI, std::string const name, int32 checkInterval)
    : CalculatedValue<Unit*>(botAI, name, checkInterval)
{
}

std::string const UnitCalculatedValue::Format()
{
    Unit* unit = Calculate();
    return unit ? unit->GetName() : "<none>";
}

std::string const UnitManualSetValue::Format()
{
    Unit* unit = Get();
    return unit ? unit->GetName() : "<none>";
}

std::string const Uint8CalculatedValue::Format()
{
    std::ostringstream out;
    out << Calculate();
    return out.str();
}

std::string const Uint32CalculatedValue::Format()
{
    std::ostringstream out;
    out << Calculate();
    return out.str();
}

std::string const FloatCalculatedValue::Format()
{
    std::ostringstream out;
    out << Calculate();
    return out.str();
}

CDPairCalculatedValue::CDPairCalculatedValue(PlayerbotAI* botAI, std::string const name, int32 checkInterval)
    : CalculatedValue<CreatureData const*>(botAI, name, checkInterval)
{
    // lastCheckTime = getMSTime() - checkInterval / 2;
}

std::string const CDPairCalculatedValue::Format()
{
    CreatureData const* creatureData = Calculate();
    if (creatureData)
    {
        CreatureTemplate const* bmTemplate = sObjectMgr->GetCreatureTemplate(creatureData->id);
        return bmTemplate ? bmTemplate->Name : "<none>";
    }

    return "<none>";
}

CDPairListCalculatedValue::CDPairListCalculatedValue(PlayerbotAI* botAI, std::string const name, int32 checkInterval)
    : CalculatedValue<std::vector<CreatureData const*>>(botAI, name, checkInterval)
{
    // lastCheckTime = time(nullptr) - checkInterval / 2;
}

std::string const CDPairListCalculatedValue::Format()
{
    std::ostringstream out;
    out << "{";
    std::vector<CreatureData const*> cdPairs = Calculate();
    for (CreatureData const* cdPair : cdPairs)
    {
        out << cdPair->id << ",";
    }

    out << "}";
    return out.str();
}

ObjectGuidCalculatedValue::ObjectGuidCalculatedValue(PlayerbotAI* botAI, std::string const name, int32 checkInterval)
    : CalculatedValue<ObjectGuid>(botAI, name, checkInterval)
{
    // lastCheckTime = time(nullptr) - checkInterval / 2;
}

std::string const ObjectGuidCalculatedValue::Format()
{
    ObjectGuid guid = Calculate();
    return guid ? std::to_string(guid.GetRawValue()) : "<none>";
}

ObjectGuidListCalculatedValue::ObjectGuidListCalculatedValue(PlayerbotAI* botAI, std::string const name,
                                                             int32 checkInterval)
    : CalculatedValue<GuidVector>(botAI, name, checkInterval)
{
}

std::string const ObjectGuidListCalculatedValue::Format()
{
    std::ostringstream out;
    out << "{";

    GuidVector guids = Calculate();
    for (GuidVector::iterator i = guids.begin(); i != guids.end(); ++i)
    {
        ObjectGuid guid = *i;
        out << guid.GetRawValue() << ",";
    }
    out << "}";

    return out.str();
}

void UnitCalculatedValue::Set(Unit* val)
{
    value = val;
    lastGuid = val ? val->GetGUID() : ObjectGuid::Empty;
}

void UnitCalculatedValue::Reset()
{
    CalculatedValue<Unit*>::Reset();
    value = nullptr;
    lastGuid = ObjectGuid::Empty;
}

Unit* UnitCalculatedValue::Get()
{
    bool recalculated = false;
    if (checkInterval < 2)
    {
        PerfMonitorOperation* pmo = sPerfMonitor.start(
            PERF_MON_VALUE, this->getName(), this->context ? &this->context->performanceStack : nullptr);
        value = Calculate();
        if (pmo)
            pmo->finish();
        recalculated = true;
    }
    else
    {
        // getMSTime() wraps every ~49.7 days: keep uint32 so the compare wraps with it.
        uint32 now = getMSTime();
        if (!lastCheckTime || now - lastCheckTime >= checkInterval)
        {
            lastCheckTime = now;
            PerfMonitorOperation* pmo = sPerfMonitor.start(
                PERF_MON_VALUE, this->getName(), this->context ? &this->context->performanceStack : nullptr);
            value = Calculate();
            if (pmo)
                pmo->finish();
            recalculated = true;
        }
    }

    if (recalculated)
    {
        // Pointer is fresh here, recording its GUID is safe.
        lastGuid = value ? value->GetGUID() : ObjectGuid::Empty;
        return (value && value->IsInWorld()) ? value : nullptr;
    }

    // Cached path: the cached pointer may be freed, re-resolve by GUID (#2851).
    if (lastGuid.IsEmpty())
        return nullptr;

    Unit* fresh = ObjectAccessor::GetUnit(*bot, lastGuid);
    if (!fresh || !fresh->IsInWorld())
    {
        value = nullptr;
        return nullptr;
    }

    value = fresh;
    return value;
}

void UnitManualSetValue::Set(Unit* val)
{
    value = val;
    lastGuid = val ? val->GetGUID() : ObjectGuid::Empty;
}

void UnitManualSetValue::Reset()
{
    ManualSetValue<Unit*>::Reset();
    lastGuid = value ? value->GetGUID() : ObjectGuid::Empty;
}

Unit* UnitManualSetValue::Get()
{
    // Never dereference the stored pointer; re-resolve by GUID (#2851).
    if (lastGuid.IsEmpty())
        return nullptr;

    Unit* fresh = ObjectAccessor::GetUnit(*bot, lastGuid);
    if (!fresh || !fresh->IsInWorld())
        return nullptr;

    value = fresh;
    return value;
}

std::string const DisperseDistanceValue::Save() { return std::to_string(value); }

bool DisperseDistanceValue::Load(std::string const text)
{
    value = atof(text.c_str());
    return true;
}
