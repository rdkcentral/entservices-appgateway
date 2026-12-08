# Proposal

## Why

Firebolt applications need to detect display connection status and receive notifications when a display connects or disconnects. This is required for HDMI hot-plug detection on Set-Top Boxes and power state detection on TVs. The current implementation lacks these APIs, preventing applications from responding to display state changes.

## What Changes

- Add `Display.connected` GET method to retrieve display connection status via Thunder's DisplayInfo plugin
- Add `Display.onConnectedChanged` notification to subscribe to display connection state changes
- Map Thunder's `DisplayInfo.connected` property to Firebolt's `Display.connected` API
- Subscribe to Thunder's `displayConnectionChanged` notification and translate to Firebolt events
- Implement in SystemDelegate following the existing pattern for Display APIs (e.g., videoResolutions)
- Register in `resolution.base.json` with alias "org.rdk.AppGatewayCommon"

## Capabilities

### New Capabilities
None

### Modified Capabilities
- `AppGatewayCommon`: Add Display.connected and Display.onConnectedChanged API requirements to the Display API family

## Impact

**Affected Code:**
- `AppGatewayCommon/delegate/SystemDelegate.h`: Add `GetDisplayConnected()` method and notification handler
- `AppGateway/resolutions/resolution.base.json`: Register `display.connected` and `display.onConnectedChanged` APIs
- `Tests/L0Tests/AppGatewayCommon/AppGatewayCommon_display_test.cpp`: Add L0 tests
- `Tests/L1Tests/AppGatewayCommon/AppGatewayCommon_display_test.cpp`: Add L1 tests

**External Dependencies:**
- Thunder DisplayInfo plugin (COM-RPC interface `Exchange::IConnectionProperties`)
- Thunder DisplayInfo notification `displayConnectionChanged`

**API Changes:**
- New Firebolt API: `Display.connected` (returns boolean)
- New Firebolt event: `Display.onConnectedChanged` (emits boolean value)
