#include "pch.h"
#include "RefreshMonitor.h"

#include "HavokSettings.h"
#include "Logger.h"
#include "OpenVRClient.h"

#include <atomic>
#include <exception>
#include <chrono>
#include <cmath>
#include <new>
#include <sstream>
#include <thread>
#include <utility>

namespace
{
    std::atomic_bool g_started = false;
    std::atomic<float> g_appliedFrequencyHz = 0.0F;

    class ApplyHavokTask final : public TaskDelegate
    {
    public:
        ApplyHavokTask(
            const float frequencyHz,
            Configuration configuration) :
            frequencyHz_(frequencyHz),
            configuration_(std::move(configuration))
        {}

        void Run() override
        {
            if (HavokSettings::Apply(
                    frequencyHz_,
                    configuration_))
            {
                g_appliedFrequencyHz.store(
                    frequencyHz_,
                    std::memory_order_release);
            }
        }

        void Dispose() override
        {
            delete this;
        }

    private:
        float frequencyHz_;
        Configuration configuration_;
    };

    void QueueApplication(
        SKSETaskInterface* taskInterface,
        const float frequencyHz,
        const Configuration& configuration)
    {
        auto* task = new (std::nothrow)
            ApplyHavokTask(
                frequencyHz,
                configuration);

        if (task == nullptr)
        {
            Logger::Error(
                "Could not allocate the Havok application task.");
            return;
        }

        taskInterface->AddTask(task);
    }

    void Monitor(
        Configuration configuration,
        SKSETaskInterface* taskInterface)
    {
        OpenVRClient client;
        VRReadStatus lastFailureStatus =
            VRReadStatus::Success;

        while (true)
        {
            VRReadResult result;

            if (configuration.refreshRateOverrideHz > 0.0F)
            {
                result.status = VRReadStatus::Success;
                result.frequencyHz =
                    configuration.refreshRateOverrideHz;
                result.detail =
                    "Using RefreshRateOverrideHz from the INI file.";
            }
            else
            {
                result = client.ReadDisplayFrequency();
            }

            if (result.Succeeded())
            {
                lastFailureStatus = VRReadStatus::Success;

                const float frequency = result.frequencyHz;

                if (frequency <
                        configuration.minimumRefreshHz ||
                    frequency >
                        configuration.maximumRefreshHz)
                {
                    std::ostringstream stream;
                    stream
                        << "Ignored configured HMD frequency "
                        << frequency
                        << " Hz because it is outside the accepted "
                        << configuration.minimumRefreshHz
                        << '-'
                        << configuration.maximumRefreshHz
                        << " Hz range.";

                    Logger::Error(stream.str());
                }
                else
                {
                    const float applied =
                        g_appliedFrequencyHz.load(
                            std::memory_order_acquire);

                    if (applied == 0.0F ||
                        std::fabs(frequency - applied) >=
                            configuration
                                .refreshChangeToleranceHz)
                    {
                        std::ostringstream stream;
                        stream
                            << result.detail
                            << " Detected frequency="
                            << frequency
                            << " Hz";

                        if (applied > 0.0F)
                        {
                            stream
                                << "; previous applied frequency="
                                << applied
                                << " Hz";
                        }

                        stream << ". Queuing Havok update.";
                        Logger::Info(stream.str());

                        QueueApplication(
                            taskInterface,
                            frequency,
                            configuration);
                    }
                }

                std::this_thread::sleep_for(
                    std::chrono::minutes(
                        configuration.pollIntervalMinutes));
            }
            else
            {
                if (result.status != lastFailureStatus)
                {
                    Logger::Info(
                        result.detail +
                        " The plugin will retry without "
                        "initializing a VR runtime.");

                    lastFailureStatus = result.status;
                }

                std::this_thread::sleep_for(
                    std::chrono::minutes(
                        configuration.initialRetryMinutes));
            }
        }
    }
}

bool RefreshMonitor::Start(
    const Configuration& configuration,
    SKSETaskInterface* taskInterface)
{
    if (taskInterface == nullptr)
    {
        Logger::Error(
            "The SKSE task interface is unavailable.");
        return false;
    }

    bool expected = false;
    if (!g_started.compare_exchange_strong(
            expected,
            true,
            std::memory_order_acq_rel))
    {
        return true;
    }

    try
    {
        std::thread(
            Monitor,
            configuration,
            taskInterface).detach();
    }
    catch (const std::exception& exception)
    {
        g_started.store(false, std::memory_order_release);

        Logger::Error(
            std::string("Could not start refresh monitor: ") +
            exception.what());

        return false;
    }

    Logger::Info(
        "Refresh monitor started. VR attachment and configured "
        "display-frequency checks run at minute-scale intervals.");

    return true;
}
