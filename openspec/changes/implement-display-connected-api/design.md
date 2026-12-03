# Design

## Context

SystemDelegate currently implements Display APIs (edid, size, maxResolution, colorimetry, videoResolutions) through Thunder's DisplayInfo and DisplaySettings plugins. Display.videoResolutions uses JSON-RPC to DisplaySettings, while other Display methods use COM-RPC to DisplayInfo interfaces like `IConnectionProperties` and `IDisplayProperties`. The proposal adds Display.connected and Display.onConnectedChanged to this family following the same pattern.

Thunder's DisplayInfo plugin provides `Exchange::IConnectionProperties` interface with a `Connected(bool&)` method that returns display connection status. It also emits `displayconnectionchanged` notifications with a boolean `connected` field. SystemDelegate already has infrastructure for Thunder plugin subscriptions and WorkerPool-based event dispatch (used for display resolution, HDCP, and audio events).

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

**Choice:** Subscribe to Thunder notification, post to WorkerPool, then dispatch event.

**Rationale:**
- Follows the established pattern in SystemDelegate for display resolution, HDCP, and audio events
- Avoids blocking the Thunder notification-delivery thread with downstream calls
- Prevents circular-wait/timeout risks (same root cause as RDKEMW-24422)
- SystemDelegate already has WorkerPoolTask infrastructure

**Alternatives considered:**
- Direct dispatch on callback thread: Risks blocking Thunder and circular waits

**Alternatives considered:**
- Direct dispatch on callback thread: Risks blocking Thunder and circular waits

### Decision 4: Graceful error handling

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

**Mitigation:** Lazy subscription pattern (subscribe on first use) with timeout handling. If subscription fails, the getter still works and the notification simply won't fire.

### Risk 4: WorkerPool may be busy during shutdown

**Mitigation:** Follow existing SystemDelegate pattern - cleanup unsubscribes before closing WorkerPool to prevent race conditions. The spec already documents that fan-out and re-query jobs are not drained during shutdown.

## Migration Plan

No migration required. This is a new API addition with no breaking changes to existing functionality.

## Open Questions

None
