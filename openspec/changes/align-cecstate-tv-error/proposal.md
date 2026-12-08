# Proposal

## Why

`VideoOutput.cecState` currently returns `"Wrong device class"` as a successful-looking result when called on a TV device. Firebolt 9 requires this device-class failure to be represented as a JSON-RPC error with code `-50120`.

## What Changes

- Change only the TV-device response for `VideoOutput.cecState` to return the Firebolt error code `-50120` and message `"Wrong device class"`.
- Add the smallest reusable `UtilsFirebolt` helper needed to serialize this custom Firebolt error payload.
- Preserve existing behavior for supported HDMI/streambox CEC requests, unavailable CEC services, and all unrelated APIs.
- Add focused L1 coverage for the TV-device error payload and regression coverage for the existing supported CEC path.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `AppGatewayCommon`: Change the externally visible error response for `VideoOutput.cecState` when invoked on a TV device.

## Impact

- `AppGatewayCommon/delegate/VideoOutputDelegate.h`: produce the custom Firebolt error payload for the TV-device branch.
- `helpers/UtilsFirebolt.h`: provide custom Firebolt error serialization through the existing error utility boundary.
- `Tests/L1Tests/AppGatewayCommon/AppGatewayCommon_display_test.cpp`: verify the TV error and preserve the supported CEC behavior.
- No changes to `AppGateway.resolutions`, other VideoOutput APIs, SpeechSynthesis APIs, or global framework error handling.
