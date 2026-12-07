# Proposal

## Why

Audio output volume and mute state are already available from the Thunder `AudioOutput` interface, but Firebolt currently exposes only Dolby Atmos availability through `AvOutputDelegate`. This leaves `Audio.volume`, `Audio.muted`, `Audio.onVolumeChanged`, and `Audio.onMuteChanged` unresolved in AppGateway and prevents parity with expected Firebolt Audio behavior.

## What Changes

- Add Firebolt getter support for `Audio.volume` (GET-only) by delegating to Thunder `AudioOutput.1.getVolumeLevel`.
- Add Firebolt getter support for `Audio.muted` (GET-only) by delegating to Thunder `AudioOutput.1.getMuted`.
- Extend `AvOutputDelegate` event handling to translate Thunder notifications:
  - `onVolumeLevelChanged` -> `Audio.onVolumeChanged`
  - `onMuteStatusChanged` -> `Audio.onMuteChanged`
- Add corresponding resolution mappings in `AppGateway/resolutions/resolution.base.json` for:
  - `audio.volume`
  - `audio.muted`
  - `audio.onvolumechanged`
  - `audio.onmutechanged`
- Add/extend L0/L1 tests for routing and event-registration paths for the new audio methods/events.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `AppGatewayCommon`: Expand supported request/event behavior to include Firebolt Audio volume/muted getters and audio output change notifications backed by the `AudioOutput` Thunder plugin.

## Impact

- Affected code:
  - `AppGatewayCommon/delegate/AvOutputDelegate.h`
  - `AppGatewayCommon/AppGatewayCommon.h`
  - `AppGatewayCommon/AppGatewayCommon.cpp`
  - `AppGateway/resolutions/resolution.base.json`
  - `Tests/L0Tests/AppGatewayCommon/*` (routing/events/main registration)
  - `Tests/L1Tests/AppGatewayCommon/*` (delegate behavior validation as needed)
- APIs/systems:
  - Firebolt Audio API surface (`Audio.volume`, `Audio.muted`, `Audio.onVolumeChanged`, `Audio.onMuteChanged`)
  - Thunder `org.rdk.AudioOutput` COM-RPC interface (`getVolumeLevel`, `getMuted`, volume/mute notifications)
- Dependencies:
  - No new external dependencies; uses existing `IAudioOutput` interface and existing AppGatewayCommon delegate architecture.
