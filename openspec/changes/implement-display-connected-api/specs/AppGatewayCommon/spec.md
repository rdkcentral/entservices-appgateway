# Spec Delta

## ADDED Requirements

### Requirement: Display.connected API
SystemDelegate SHALL implement `Display.connected` to retrieve display connection status from Thunder's DisplayInfo plugin via COM-RPC interface `Exchange::IConnectionProperties::Connected()`.

#### Scenario: Display connected on STB
- **WHEN** Firebolt application calls `Display.connected` on a Set-Top Box with HDMI cable connected
- **THEN** SystemDelegate SHALL return `true`

#### Scenario: Display disconnected on STB
- **WHEN** Firebolt application calls `Display.connected` on a Set-Top Box with no HDMI cable connected
- **THEN** SystemDelegate SHALL return `false`

#### Scenario: Display connected on TV
- **WHEN** Firebolt application calls `Display.connected` on a TV device (Built-in TV)
- **THEN** SystemDelegate SHALL return `true` always

#### Scenario: DisplayInfo plugin unavailable
- **WHEN** Firebolt application calls `Display.connected` and DisplayInfo plugin is unavailable
- **THEN** SystemDelegate SHALL return `false` gracefully

#### Scenario: DisplayInfo call fails with error
- **WHEN** Firebolt application calls `Display.connected` and DisplayInfo returns `Core::ERROR_GENERAL`
- **THEN** SystemDelegate SHALL return `false` gracefully

### Requirement: Display.onConnectedChanged notification
SystemDelegate SHALL subscribe to Thunder's `displayconnectionchanged` notification from DisplayInfo plugin and emit corresponding Firebolt `Display.onConnectedChanged` events to subscribed clients.

#### Scenario: Display connects via HDMI hot-plug
- **WHEN** Thunder DisplayInfo emits `displayconnectionchanged` with `connected: true`
- **THEN** SystemDelegate SHALL emit `Display.onConnectedChanged` with `value: true` to subscribed clients

#### Scenario: Display disconnects via HDMI hot-plug
- **WHEN** Thunder DisplayInfo emits `displayconnectionchanged` with `connected: false`
- **THEN** SystemDelegate SHALL emit `Display.onConnectedChanged` with `value: false` to subscribed clients

#### Scenario: Notification arrives with error status
- **WHEN** Thunder DisplayInfo emits `displayconnectionchanged` with `success: false`
- **THEN** SystemDelegate SHALL not emit a notification to clients

#### Scenario: Notification handler posts to worker pool
- **WHEN** Thunder DisplayInfo callback fires on notification thread
- **THEN** SystemDelegate SHALL post work to WorkerPool before re-querying and dispatching the event

## MODIFIED Requirements

### Requirement: Supported request families

The handler map SHALL implement the source-defined families below while `AppGateway/resolutions/resolution.base.json` remains the source-tree routing catalog.

#### Scenario: Supported family is invoked

- **WHEN** a mapped device, localization, accessibility, output, lifecycle, action, storage, TTS, or metrics method arrives
- **THEN** AppGatewayCommon SHALL invoke the corresponding delegate or source-defined stub behavior

### Requirement: Handler inventory

The handler map SHALL implement the source-defined families below while `AppGateway/resolutions/resolution.base.json` remains the source-tree routing catalog.

| Family | Implemented labels and behavior |
|---|---|
| Device/system/display | make, name, SKU, network, firmware/version, chipset, class, uptime, active time, screen/video resolution, HDCP, HDR, audio, EDID, size, max resolution, colorimetry, video resolutions, connected, onconnectedchanged |
| Branding/mutation | set name, OS name/version get/set, country, timezone, locale, preferred languages; handlers validate and delegate as implemented |
| Accessibility | voice guidance, audio descriptions, captions, high contrast, parental control, preferred captions, settings aggregates |
| Video/AV output | resolution, HDCP, CEC state, port, refresh rate, color depth/format/colorimetry, dynamic/quantization range, Dolby Atmos availability |
| Lifecycle/presentation/actions | lifecycle v1/v2 close/state, ready, finished, presentation focus, `actions.start`, `actions.intent`, internal intent dispatch/get/set |
| Storage/statistics | advertising ID, device UID via AppDelegate/shared storage; memory usage |
| Speech | `TextToSpeech.speak`; SpeechSynthesis voices, speak, cancel, pause, resume |
| Stub/no-op | `Localization.addAdditionalInfo` returns null; `discovery.watched` and every `metrics.*` prefix returns success |

### Requirement: Handler map routing

SystemDelegate SHALL add handler map entries for `display.connected` and `display.onconnectedchanged` methods to route incoming Firebolt requests to the corresponding implementation methods.

#### Scenario: Display.connected request arrives
- **WHEN** Firebolt application calls `display.connected` through the handler map
- **THEN** SystemDelegate SHALL invoke GetDisplayConnected() and return the boolean result

#### Scenario: Display.onConnectedChanged registration arrives
- **WHEN** Firebolt application registers for `display.onconnectedchanged` event through the handler map
- **THEN** SystemDelegate SHALL subscribe to Thunder's displayconnectionchanged notification and route events to registered clients

### Requirement: Event sources and emitted families

| Delegate | Producer callbacks and event families |
|---|---|
| Lifecycle | `OnAppLifecycleStateChanged`, `OnFocus`, `OnBlur`; Lifecycle v1/v2, Presentation, Actions, Discovery |
| Network | `onActiveInterfaceChange`, `onInternetStatusChange`; Network and Device connectivity |
| UserSettings | localization, accessibility, captions, audio description, high contrast, preferred languages, versioned RDK8 events |
| TTS | voice/state/speech lifecycle and playback/network error callbacks; TextToSpeech and SpeechSynthesis |
| AvOutput | `OnDolbyAtmosExperienceChanged` |
| System | SystemServices plus deferred display resolution, HDCP/HDR, audio-format, and displayconnectionchanged events |
| VideoOutput | deferred resolution, HDCP, CEC active source, and port events |
