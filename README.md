# DynamicHavokVR

DynamicHavokVR is an SKSEVR plugin for Skyrim VR 1.4.15.

It reads the headset's **configured display frequency** from Skyrim's already-active VR runtime and updates:

- `fMaxTime:HAVOK`
- `fMaxTimeComplex:HAVOK`
- optionally `uMaxNumPhysicsStepsPerUpdate:HAVOK`

It does **not** measure instantaneous application FPS.

## Runtime Compatibility

Skyrim VR uses the OpenVR ABI.

- With SteamVR, the loaded `openvr_api.dll` talks to SteamVR.
- With OpenComposite, the replacement `openvr_api.dll` translates the same Skyrim/OpenVR calls to the selected OpenXR runtime.

The plugin attaches to Skyrim's already-loaded `openvr_api.dll` and requests the legacy `IVRSystem_019` interface used by Skyrim VR. It never calls:

- `VR_Init`
- `VR_Shutdown`
- `LoadLibrary` for a VR runtime

Do not package another `openvr_api.dll` with this mod.

## Monitoring Behaviour

The first attempt occurs after SKSE sends `DataLoaded`.

If the existing VR interface is not ready, the plugin retries at the minute-scale interval configured by `InitialRetryMinutes`. After a successful read, it checks at `PollIntervalMinutes`.

A Havok update is queued onto SKSE's game task queue only:

- after the first successful display-frequency read; or
- when the configured display frequency changes by at least the configured tolerance.

## Logging

The log is overwritten each session at the standard SKSE location:

```text
Documents\My Games\Skyrim VR\SKSE\DynamicHavokVR.log
```

## Configuration

Place `DynamicHavokVR.ini` beside the DLL in:

```text
Data\SKSE\Plugins\
```

The default physics-step policy is `Preserve`.

To force a value:

```ini
[Havok]
PhysicsStepsMode=Fixed
uMaxNumPhysicsStepsPerUpdate=3
```

The plugin deliberately does not choose this value from display frequency alone. Display frequency does not reveal whether the game is running at full rate, half-rate reprojection, or another sustained application cadence.

## Build Prerequisites

- Windows
- Visual Studio 2022 or newer with Desktop development with C++
- CMake 3.24 or newer
- SKSEVR 2.0.12 source tree
- OpenVR headers

No OpenVR import library is required. DynamicHavokVR queries Skyrim's already-loaded `openvr_api.dll` at runtime.

## CMake Build

From a Visual Studio Developer PowerShell or a shell where CMake/MSBuild are available:

```powershell
cmake -S . -B build -A x64 `
  -DSKSEVR_ROOT="K:/Mark/VS/extern/sksevr_2_00_12/src/sksevr" `
  -DOPENVR_ROOT="K:/Mark/VS/extern/openvr"

cmake --build build --config Release
```

The packaged files are written to:

```text
build\Data\SKSE\Plugins\
```

Expected output:

```text
DynamicHavokVR.dll
DynamicHavokVR.ini
```

Install those files through Mod Organizer 2 or copy them into Skyrim VR's `Data\SKSE\Plugins` directory.

## Visual Studio Project

The repository also includes the original Visual Studio project files used during initial development. They are retained as a convenience, but the CMake build is the preferred public build path.

## Version-Specific Implementation

The active Skyrim INI collections are located using the Skyrim VR 1.4.15 offsets from SKSEVR 2.0.12 `GameSettings.cpp`.

The plugin rejects other Skyrim runtime versions in `SKSEPlugin_Query`.

## License

DynamicHavokVR is licensed under the GNU General Public License version 3. See [LICENSE](LICENSE).

