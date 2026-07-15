#include "pch.h"
#include "OpenVRClient.h"

#include "openvr.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <string>

namespace
{
    // Skyrim VR was built against the OpenVR 1.0.12-era IVRSystem_019
    // interface.  This prefix reproduces the exact vtable layout through
    // GetFloatTrackedDeviceProperty.  It lets us query Skyrim's existing
    // OpenVR/OpenComposite session without calling VR_Init or VR_Shutdown.
    class IVRSystem019
    {
    public:
        virtual void GetRecommendedRenderTargetSize(
            std::uint32_t* width,
            std::uint32_t* height) = 0;

        virtual vr::HmdMatrix44_t GetProjectionMatrix(
            vr::EVREye eye,
            float nearZ,
            float farZ) = 0;

        virtual void GetProjectionRaw(
            vr::EVREye eye,
            float* left,
            float* right,
            float* top,
            float* bottom) = 0;

        virtual bool ComputeDistortion(
            vr::EVREye eye,
            float u,
            float v,
            vr::DistortionCoordinates_t* coordinates) = 0;

        virtual vr::HmdMatrix34_t GetEyeToHeadTransform(
            vr::EVREye eye) = 0;

        virtual bool GetTimeSinceLastVsync(
            float* secondsSinceLastVsync,
            std::uint64_t* frameCounter) = 0;

        virtual std::int32_t GetD3D9AdapterIndex() = 0;

        virtual void GetDXGIOutputInfo(
            std::int32_t* adapterIndex) = 0;

        virtual void GetOutputDevice(
            std::uint64_t* device,
            vr::ETextureType textureType,
            VkInstance_T* instance = nullptr) = 0;

        virtual bool IsDisplayOnDesktop() = 0;
        virtual bool SetDisplayVisibility(bool visibleOnDesktop) = 0;

        virtual void GetDeviceToAbsoluteTrackingPose(
            vr::ETrackingUniverseOrigin origin,
            float predictedSecondsToPhotons,
            vr::TrackedDevicePose_t* poses,
            std::uint32_t poseCount) = 0;

        virtual void ResetSeatedZeroPose() = 0;

        virtual vr::HmdMatrix34_t
            GetSeatedZeroPoseToStandingAbsoluteTrackingPose() = 0;

        virtual vr::HmdMatrix34_t
            GetRawZeroPoseToStandingAbsoluteTrackingPose() = 0;

        virtual std::uint32_t GetSortedTrackedDeviceIndicesOfClass(
            vr::ETrackedDeviceClass deviceClass,
            vr::TrackedDeviceIndex_t* deviceIndices,
            std::uint32_t deviceIndexCount,
            vr::TrackedDeviceIndex_t relativeToDevice =
                vr::k_unTrackedDeviceIndex_Hmd) = 0;

        virtual vr::EDeviceActivityLevel GetTrackedDeviceActivityLevel(
            vr::TrackedDeviceIndex_t deviceId) = 0;

        virtual void ApplyTransform(
            vr::TrackedDevicePose_t* outputPose,
            const vr::TrackedDevicePose_t* inputPose,
            const vr::HmdMatrix34_t* transform) = 0;

        virtual vr::TrackedDeviceIndex_t
            GetTrackedDeviceIndexForControllerRole(
                vr::ETrackedControllerRole role) = 0;

        virtual vr::ETrackedControllerRole
            GetControllerRoleForTrackedDeviceIndex(
                vr::TrackedDeviceIndex_t deviceIndex) = 0;

        virtual vr::ETrackedDeviceClass GetTrackedDeviceClass(
            vr::TrackedDeviceIndex_t deviceIndex) = 0;

        virtual bool IsTrackedDeviceConnected(
            vr::TrackedDeviceIndex_t deviceIndex) = 0;

        virtual bool GetBoolTrackedDeviceProperty(
            vr::TrackedDeviceIndex_t deviceIndex,
            vr::ETrackedDeviceProperty property,
            vr::ETrackedPropertyError* error = nullptr) = 0;

        virtual float GetFloatTrackedDeviceProperty(
            vr::TrackedDeviceIndex_t deviceIndex,
            vr::ETrackedDeviceProperty property,
            vr::ETrackedPropertyError* error = nullptr) = 0;
    };

    using GetGenericInterface =
        void* (__cdecl*)(
            const char* interfaceVersion,
            vr::EVRInitError* error);

    std::string ModulePath(const HMODULE module)
    {
        std::wstring buffer(32768, L'\0');
        const DWORD length = GetModuleFileNameW(
            module,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));

        if (length == 0 || length >= buffer.size())
        {
            return "openvr_api.dll";
        }

        buffer.resize(length);
        return std::filesystem::path(buffer).string();
    }
}

VRReadResult OpenVRClient::ReadDisplayFrequency() const
{
    VRReadResult result;

    const HMODULE module = GetModuleHandleW(L"openvr_api.dll");
    if (module == nullptr)
    {
        result.status = VRReadStatus::ModuleNotLoaded;
        result.detail = "openvr_api.dll is not loaded in SkyrimVR.exe.";
        return result;
    }

    const auto getGenericInterface =
        reinterpret_cast<GetGenericInterface>(
            GetProcAddress(module, "VR_GetGenericInterface"));

    if (getGenericInterface == nullptr)
    {
        result.status = VRReadStatus::ExportNotFound;
        result.detail =
            "The loaded openvr_api.dll does not export "
            "VR_GetGenericInterface.";
        return result;
    }

    vr::EVRInitError runtimeError = vr::VRInitError_None;

    auto* system = static_cast<IVRSystem019*>(
        getGenericInterface("IVRSystem_019", &runtimeError));

    result.runtimeError = static_cast<int>(runtimeError);

    if (system == nullptr)
    {
        result.status =
            runtimeError == vr::VRInitError_Init_NotInitialized
                ? VRReadStatus::RuntimeNotInitialized
                : VRReadStatus::InterfaceUnavailable;

        std::ostringstream stream;
        stream
            << "Could not attach to the existing IVRSystem_019 interface. "
            << "OpenVR error="
            << result.runtimeError
            << ". Loaded module: "
            << ModulePath(module);

        result.detail = stream.str();
        return result;
    }

    vr::ETrackedPropertyError propertyError =
        vr::TrackedProp_Success;

    const float frequency =
        system->GetFloatTrackedDeviceProperty(
            vr::k_unTrackedDeviceIndex_Hmd,
            vr::Prop_DisplayFrequency_Float,
            &propertyError);

    result.propertyError = static_cast<int>(propertyError);

    if (propertyError != vr::TrackedProp_Success)
    {
        result.status = VRReadStatus::PropertyUnavailable;

        std::ostringstream stream;
        stream
            << "Prop_DisplayFrequency_Float could not be read. "
            << "Property error="
            << result.propertyError
            << ".";

        result.detail = stream.str();
        return result;
    }

    if (!std::isfinite(frequency) || frequency <= 0.0F)
    {
        result.status = VRReadStatus::InvalidFrequency;
        result.detail =
            "The VR runtime returned a non-positive or non-finite "
            "display frequency.";
        return result;
    }

    result.status = VRReadStatus::Success;
    result.frequencyHz = frequency;
    result.detail =
        "Read configured HMD display frequency through the existing "
        "IVRSystem_019 interface in " +
        ModulePath(module) +
        ".";

    return result;
}
