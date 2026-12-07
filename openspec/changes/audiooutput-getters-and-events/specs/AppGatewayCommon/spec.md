# Spec Delta

## ADDED Requirements

### Requirement: Audio volume and mute getters
AppGatewayCommon SHALL provide Firebolt getter behavior for `audio.volume` and `audio.muted` through the `AvOutputDelegate` using the AudioOutput Thunder plugin. `audio.volume` SHALL return the current numeric level from `getVolumeLevel`, and `audio.muted` SHALL return the current boolean mute status from `getMuted`.

#### Scenario: Audio volume getter succeeds
- **WHEN** a request resolves to `audio.volume` and AudioOutput returns a valid volume level
- **THEN** AppGatewayCommon returns `Core::ERROR_NONE` with a Firebolt-compatible numeric volume payload

#### Scenario: Audio mute getter succeeds
- **WHEN** a request resolves to `audio.muted` and AudioOutput returns a valid mute status
- **THEN** AppGatewayCommon returns `Core::ERROR_NONE` with a Firebolt-compatible boolean mute payload

### Requirement: Audio output change event translation
AppGatewayCommon SHALL register for AudioOutput notifications and translate `onVolumeLevelChanged` to `Audio.onVolumeChanged` and `onMuteStatusChanged` to `Audio.onMuteChanged` for subscribed applications.

#### Scenario: Volume level notification is emitted
- **WHEN** AudioOutput emits `onVolumeLevelChanged` and clients subscribed to `Audio.onVolumeChanged`
- **THEN** AppGatewayCommon dispatches `Audio.onVolumeChanged` with the updated volume payload

#### Scenario: Mute status notification is emitted
- **WHEN** AudioOutput emits `onMuteStatusChanged` and clients subscribed to `Audio.onMuteChanged`
- **THEN** AppGatewayCommon dispatches `Audio.onMuteChanged` with the updated mute payload
