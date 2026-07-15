#include "pch.h"

#include "Configuration.h"
#include "Logger.h"
#include "RefreshMonitor.h"
#include "SKSECompat.h"

#include "skse64_common/skse_version.h"

#include <iomanip>
#include <sstream>

namespace
{
    constexpr const char* kPluginName = "DynamicHavokVR";
    constexpr UInt32 kPluginVersion = 1;

    PluginHandle g_pluginHandle =
        static_cast<PluginHandle>(kPluginHandle_Invalid);
    SKSEMessagingInterface* g_messagingInterface = nullptr;
    SKSETaskInterface* g_taskInterface = nullptr;

    void OnSKSEMessage(SKSEMessagingInterface::Message* message)
    {
        if (message == nullptr)
        {
            return;
        }

        if (message->type !=
            SKSEMessagingInterface::kMessage_DataLoaded)
        {
            return;
        }

        Logger::Info(
            "SKSE DataLoaded received. Loading configuration.");

        const Configuration configuration =
            Configuration::Load();

        Logger::Info(
            "INI path: " +
            configuration.iniPath.string());

        Logger::Info(configuration.Describe());

        if (!configuration.enabled)
        {
            Logger::Info(
                "DynamicHavokVR is disabled by the INI file.");
            return;
        }

        RefreshMonitor::Start(
            configuration,
            g_taskInterface);
    }
}

extern "C"
{
    __declspec(dllexport)
    bool SKSEPlugin_Query(
        const SKSEInterface* skse,
        PluginInfo* info)
    {
        info->infoVersion = PluginInfo::kInfoVersion;
        info->name = kPluginName;
        info->version = kPluginVersion;

        if (skse == nullptr || skse->isEditor != 0)
        {
            return false;
        }

        if (skse->runtimeVersion !=
            RUNTIME_VR_VERSION_1_4_15)
        {
            return false;
        }

        return skse->GetReleaseIndex != nullptr &&
               skse->GetReleaseIndex() >=
                   SKSE_VERSION_RELEASEIDX;
    }

    __declspec(dllexport)
    bool SKSEPlugin_Load(const SKSEInterface* skse)
    {
        Logger::Initialize();
        Logger::Info("SKSEPlugin_Load called.");

        if (skse == nullptr)
        {
            Logger::Error("SKSE interface is null.");
            return false;
        }

        g_pluginHandle = skse->GetPluginHandle();

        g_messagingInterface =
            static_cast<SKSEMessagingInterface*>(
                skse->QueryInterface(
                    kInterface_Messaging));

        g_taskInterface =
            static_cast<SKSETaskInterface*>(
                skse->QueryInterface(
                    kInterface_Task));

        if (g_messagingInterface == nullptr)
        {
            Logger::Error(
                "SKSE messaging interface is unavailable.");
            return false;
        }

        if (g_taskInterface == nullptr)
        {
            Logger::Error(
                "SKSE task interface is unavailable.");
            return false;
        }

        if (!g_messagingInterface->RegisterListener(
                g_pluginHandle,
                "SKSE",
                OnSKSEMessage))
        {
            Logger::Error(
                "Could not register the SKSE message listener.");
            return false;
        }

        std::ostringstream stream;
        stream
            << "DynamicHavokVR loaded. Runtime version=0x"
            << std::hex
            << std::uppercase
            << skse->runtimeVersion
            << ", SKSE release index="
            << std::dec
            << skse->GetReleaseIndex()
            << ". The plugin will not call VR_Init or "
            << "VR_Shutdown.";

        Logger::Info(stream.str());
        return true;
    }
}
