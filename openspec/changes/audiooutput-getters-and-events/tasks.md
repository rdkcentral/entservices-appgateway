# Tasks

## 1. AppGatewayCommon audio getter wiring

- [ ] 1.1 Add `audio.volume` and `audio.muted` handler-map entries in `AppGatewayCommon` and verify targeted routing tests for both methods pass.
- [ ] 1.2 Add `GetAudioVolume`/`GetAudioMuted` delegation paths in `AppGatewayCommon.h/.cpp` and verify requests return `Core::ERROR_NONE` with valid payloads when AudioOutput is available.
- [ ] 1.3 Extend `AvOutputDelegate` getter support using `IAudioOutput::GetVolumeLevel` and `IAudioOutput::GetMuted`, and verify fallback/error behavior is covered by delegate-focused tests.

## 2. Audio output event translation and routing catalog

- [ ] 2.1 Extend `AvOutputDelegate::HandleEvent` and notification handler callbacks to support `Audio.onVolumeChanged` and `Audio.onMuteChanged`, and verify event registration succeeds for both names.
- [ ] 2.2 Update [resolution.base.json](/Users/venkatgoli/Downloads/AppInfra/AppGW/Audio_28019/entservices-appgateway/AppGateway/resolutions/resolution.base.json) with `audio.volume`, `audio.muted`, `audio.onvolumechanged`, and `audio.onmutechanged`, and verify resolver lookups route to `org.rdk.AppGatewayCommon`.
- [ ] 2.3 Validate notification translation (`onVolumeLevelChanged` -> `Audio.onVolumeChanged`, `onMuteStatusChanged` -> `Audio.onMuteChanged`) with L1 delegate/event tests.

## 3. Regression and integration verification

- [ ] 3.1 Add/update L0 tests in AppGatewayCommon routing/events/main registration suites for new audio methods and events, and verify those suites pass.
- [ ] 3.2 Run targeted L1 AppGatewayCommon tests covering new getter and event paths and verify no regressions in existing Dolby Atmos AvOutput behavior.
