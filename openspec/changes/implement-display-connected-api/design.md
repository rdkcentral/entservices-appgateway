# Design

## Context

SystemDelegate currently implements Display APIs (edid, size, maxResolution, colorimetry, videoResolutions) through Thunder's DisplayInfo and DisplaySettings plugins. Display.videoResolutions uses JSON-RPC to DisplaySettings, while other Display methods use COM-RPC to DisplayInfo interfaces like `IConnectionProperties` and `IDisplayProperties`. The proposal adds Display.connected and Display.onConnectedChanged to this family following the same pattern.

Thunder's DisplayInfo plugin provides `Exchange::IConnectionProperties` with `Connected(bool&)` and an `INotification::DisplayConnectionChanged(bool connected)` callback. The callback carries only the connection state: `false` is a valid disconnect event, not a failure status. SystemDelegate uses WorkerPool-based event dispatch for downstream Firebolt emitters.

## Goals / Non-Goals

**Goals:**
- Implement Display.connected using COM-RPC to DisplayInfo's IConnectionProperties.Connected()
- Implement Display.onConnectedChanged notification by subscribing to Thunder's displayConnectionChanged
- Follow existing SystemDelegate patterns for COM-RPC calls and WorkerPool-based event dispatch
- Maintain consistency with existing Display API implementations
- Add L0 and L1 test coverage following the display.videoResolutions pattern

**Non-Goals:**
- Changing the existing Display API implementations
- Modifying Thunder DisplayInfo plugin behavior
- Adding new Thunder plugin dependencies
- Implementing device-specific logic (STB vs TV distinction is handled by Thunder)

## Decisions

### Decision 1: Use SystemDelegate for implementation

**Choice:** Add Display.connected and onConnectedChanged to SystemDelegate rather than VideoOutputDelegate.

**Rationale:**
- All existing Display.* methods (edid, size, maxResolution, colorimetry, videoResolutions) are in SystemDelegate
- The handler inventory lists Display APIs under "Device/system/display" family in SystemDelegate
- User explicitly requested SystemDelegate to avoid separating Display methods
- SystemDelegate already has DisplayInfo COM-RPC infrastructure and subscription patterns

**Alternatives considered:**
- VideoOutputDelegate: Already uses DisplayInfo for refreshRate, colorDepth, etc., but those are VideoOutput APIs, not Display APIs

### Decision 2: Use COM-RPC for Display.connected

**Choice:** Query DisplayInfo via COM-RPC using `Exchange::IConnectionProperties::Connected()`.

**Rationale:**
- Existing Display methods (edid, size, maxResolution) use COM-RPC to IConnectionProperties
- The interface is already available and pattern is established
- COM-RPC provides type-safe interface access

**Alternatives considered:**
- JSON-RPC to DisplaySettings: Display.videoResolutions uses this pattern, but Connected is not a DisplaySettings method

### Decision 3: WorkerPool-based event dispatch for onConnectedChanged

**Choice:** Subscribe to the COM-RPC notification, post the callback's boolean to the WorkerPool, then dispatch the Firebolt event without re-querying DisplayInfo.

**Rationale:**
- Avoids invoking downstream event dispatch on the Thunder notification-delivery thread
- Uses the authoritative state supplied by `DisplayConnectionChanged(bool)`
- Prevents circular-wait/timeout risks from making a synchronous call back into the notifying plugin
- `BaseEventDelegate::Dispatch` provides the subsequent asynchronous emitter fan-out

**Alternatives considered:**
- Direct dispatch on callback thread: Risks blocking Thunder and circular waits

### Decision 4: Follow SystemDelegate subscription lifetime

**Choice:** Use the existing SystemDelegate subscription-flag and destructor-cleanup pattern. Register lazily when the application subscribes; do not observe DisplayInfo lifecycle independently.

**Rationale:**
- Matches the established patterns used by DisplaySettings, HdcpProfile, and SystemServices subscriptions in SystemDelegate.
- The subscription state is owned by the SystemDelegate instance and is cleaned up when AppGatewayCommon deinitializes.
- A new SystemDelegate instance registers with the active DisplayInfo instance when a client subscribes after AppGatewayCommon is reinitialized.

### Decision 5: Graceful getter error handling

**Choice:** Return `false` when DisplayInfo is unavailable or calls fail, rather than propagating errors.

**Rationale:**
- Matches the pattern of Display.videoResolutions which returns `[]` when DisplaySettings is unavailable
- Provides a safe fallback for applications
- Acceptance criteria specify graceful handling of errors

**Alternatives considered:**
- Propagate Thunder errors as Firebolt errors: Would require more complex error mapping and might break existing application expectations

## Risks / Trade-offs

### Risk 1: Thunder DisplayInfo plugin may not be available on all devices

**Mitigation:** Return `false` gracefully when plugin is unavailable, following Display.videoResolutions pattern. L0 tests verify this behavior.

### Risk 2: DisplayInfo.Connected() may not distinguish between STB and TV behavior

**Mitigation:** The Thunder plugin handles device-specific logic: OTT/STB returns true if HDMI connected, false otherwise; TV (Built-in TV) returns true always. AppGateway just forwards the boolean value.

### Risk 3: Notification subscription may fail at startup

**Mitigation:** Subscribe lazily on the first event listener. If AppGatewayCommon is deinitialized, SystemDelegate cleanup unregisters the current callback; a new delegate registers again when a client subscribes after reinitialization. The COM-RPC callback carries only the connection boolean.

### Risk 4: WorkerPool may be busy during shutdown

**Mitigation:** Follow the existing SystemDelegate pattern and unsubscribe before closing WorkerPool. Event fan-out work may be dropped during shutdown.

## Migration Plan

No migration required. This is a new API addition with no breaking changes to existing functionality.

## Open Questions

None
