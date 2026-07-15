#include "pch.h"
#include "HavokSettings.h"

#include "Logger.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace
{
    // Skyrim VR 1.4.15 offsets from SKSEVR 2.0.12 GameSettings.cpp.
    constexpr std::uintptr_t kIniSettingCollectionOffset =
        0x03175FE0;
    constexpr std::uintptr_t kIniPrefSettingCollectionOffset =
        0x030C3B18;

    union RawSettingData
    {
        std::uint32_t u32;
        std::int32_t s32;
        float f32;
        std::uint8_t u8;
        char* text;
    };

    struct RawSetting
    {
        void* vtable;
        RawSettingData data;
        char* name;
    };

    static_assert(offsetof(RawSetting, data) == 0x08);
    static_assert(offsetof(RawSetting, name) == 0x10);

    struct RawSettingEntry
    {
        RawSetting* setting;
        RawSettingEntry* next;
    };

    struct RawSettingCollection
    {
        void* vtable;
        std::byte padding[0x110];
        RawSettingEntry items;
    };

    static_assert(
        offsetof(RawSettingCollection, items) == 0x118);

    bool IsReadable(
        const void* address,
        const std::size_t length)
    {
        if (address == nullptr || length == 0)
        {
            return false;
        }

        MEMORY_BASIC_INFORMATION information{};
        if (VirtualQuery(
                address,
                &information,
                sizeof(information)) != sizeof(information))
        {
            return false;
        }

        if (information.State != MEM_COMMIT)
        {
            return false;
        }

        if ((information.Protect & PAGE_GUARD) != 0 ||
            (information.Protect & PAGE_NOACCESS) != 0)
        {
            return false;
        }

        const auto begin =
            reinterpret_cast<std::uintptr_t>(address);
        const auto regionEnd =
            reinterpret_cast<std::uintptr_t>(
                information.BaseAddress) +
            information.RegionSize;

        return begin + length <= regionEnd;
    }

    RawSettingCollection* CollectionAt(
        const std::uintptr_t offset)
    {
        const auto module = reinterpret_cast<std::uintptr_t>(
            GetModuleHandleW(nullptr));

        auto** slot =
            reinterpret_cast<RawSettingCollection**>(
                module + offset);

        if (!IsReadable(slot, sizeof(*slot)))
        {
            return nullptr;
        }

        RawSettingCollection* collection = *slot;

        if (!IsReadable(
                collection,
                sizeof(RawSettingCollection)))
        {
            return nullptr;
        }

        return collection;
    }

    RawSetting* FindInCollection(
        RawSettingCollection* collection,
        const std::string_view name)
    {
        if (collection == nullptr)
        {
            return nullptr;
        }

        RawSettingEntry* entry = &collection->items;

        for (std::size_t index = 0;
             entry != nullptr && index < 100000;
             ++index)
        {
            if (!IsReadable(entry, sizeof(RawSettingEntry)))
            {
                return nullptr;
            }

            RawSetting* setting = entry->setting;

            if (setting != nullptr &&
                IsReadable(setting, sizeof(RawSetting)) &&
                setting->name != nullptr &&
                IsReadable(setting->name, 1) &&
                _stricmp(setting->name, name.data()) == 0)
            {
                return setting;
            }

            RawSettingEntry* next = entry->next;
            if (next == entry)
            {
                break;
            }

            entry = next;
        }

        return nullptr;
    }

    RawSetting* FindSetting(
        const std::string_view fullName,
        const std::string_view shortName)
    {
        RawSettingCollection* collections[] = {
            CollectionAt(kIniSettingCollectionOffset),
            CollectionAt(kIniPrefSettingCollectionOffset)
        };

        for (RawSettingCollection* collection : collections)
        {
            if (RawSetting* setting =
                    FindInCollection(collection, fullName))
            {
                return setting;
            }

            if (RawSetting* setting =
                    FindInCollection(collection, shortName))
            {
                return setting;
            }
        }

        return nullptr;
    }

    std::string FormatFloat(const float value)
    {
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(8) << value;
        return stream.str();
    }
}

bool HavokSettings::Apply(
    const float displayFrequencyHz,
    const Configuration& configuration)
{
    if (displayFrequencyHz <= 0.0F)
    {
        Logger::Error(
            "Refused to apply Havok settings for an invalid "
            "display frequency.");
        return false;
    }

    RawSetting* maxTime =
        FindSetting("fMaxTime:HAVOK", "fMaxTime");

    RawSetting* maxTimeComplex =
        FindSetting(
            "fMaxTimeComplex:HAVOK",
            "fMaxTimeComplex");

    RawSetting* physicsSteps = nullptr;

    if (configuration.physicsStepsMode ==
        PhysicsStepsMode::Fixed)
    {
        physicsSteps =
            FindSetting(
                "uMaxNumPhysicsStepsPerUpdate:HAVOK",
                "uMaxNumPhysicsStepsPerUpdate");
    }

    if (maxTime == nullptr || maxTimeComplex == nullptr)
    {
        Logger::Error(
            "Could not find fMaxTime and/or "
            "fMaxTimeComplex in Skyrim VR's active INI "
            "setting collections.");
        return false;
    }

    if (configuration.physicsStepsMode ==
            PhysicsStepsMode::Fixed &&
        physicsSteps == nullptr)
    {
        Logger::Error(
            "PhysicsStepsMode=Fixed, but "
            "uMaxNumPhysicsStepsPerUpdate could not be found.");
        return false;
    }

    const float newMaxTime =
        configuration.maxTimeMultiplier /
        displayFrequencyHz;

    const float newMaxTimeComplex =
        configuration.complexTimeMultiplier /
        displayFrequencyHz;

    const float oldMaxTime = maxTime->data.f32;
    const float oldMaxTimeComplex =
        maxTimeComplex->data.f32;

    maxTime->data.f32 = newMaxTime;
    maxTimeComplex->data.f32 = newMaxTimeComplex;

    std::ostringstream stream;
    stream
        << "Applied Havok timing for configured HMD frequency "
        << displayFrequencyHz
        << " Hz: fMaxTime "
        << FormatFloat(oldMaxTime)
        << " -> "
        << FormatFloat(newMaxTime)
        << ", fMaxTimeComplex "
        << FormatFloat(oldMaxTimeComplex)
        << " -> "
        << FormatFloat(newMaxTimeComplex);

    if (configuration.physicsStepsMode ==
        PhysicsStepsMode::Fixed)
    {
        const std::uint32_t oldSteps =
            physicsSteps->data.u32;

        physicsSteps->data.u32 =
            configuration.fixedPhysicsSteps;

        stream
            << ", uMaxNumPhysicsStepsPerUpdate "
            << oldSteps
            << " -> "
            << configuration.fixedPhysicsSteps;
    }
    else
    {
        stream
            << ", uMaxNumPhysicsStepsPerUpdate preserved";
    }

    stream << '.';
    Logger::Info(stream.str());

    return true;
}
