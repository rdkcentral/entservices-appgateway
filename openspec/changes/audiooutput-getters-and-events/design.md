# Design

## Context

See [proposal.md](/Users/venkatgoli/Downloads/AppInfra/AppGW/Audio_28019/entservices-appgateway/openspec/changes/audiooutput-getters-and-events/proposal.md) for motivation.  
Current code already has `IAudioOutput` getter and notification APIs in entservices-apis, but AppGatewayCommon only wires Dolby Atmos in `AvOutputDelegate`. Firebolt method routing is controlled by `resolution.base.json`, and there are existing patterns for adding getters/events via delegate + resolution entries + L0/L1 tests.

## Goals / Non-Goals

**Goals:**
- Add read-only Firebolt mappings for volume/mute using existing AudioOutput Thunder APIs.
- Translate AudioOutput volume/mute notifications into Firebolt notification names.
- Follow existing AppGatewayCommon patterns for payload shape, event registration, and routing.
- Add focused routing/event tests to prevent regressions.

**Non-Goals:**
- No setter support (`Audio.setVolume`/`Audio.setMuted`).
- No changes to `IAudioOutput` interface contracts.
- No changes to unrelated Device audio capabilities (`device.audio`, display/system audio format events).

## Decisions

1. **Keep all AudioOutput Firebolt handling in `AvOutputDelegate`**
   - **Why:** Existing ownership of AudioOutput COM-RPC link and notification registration already sits here.
   - **Alternative considered:** Add methods in `SystemDelegate`.
   - **Why not:** Would duplicate AudioOutput ownership and split responsibility across delegates.

2. **Expose getters through AppGatewayCommon handler map**
   - Add new handler-map entries (for normalized `audio.volume` and `audio.muted`) in `AppGatewayCommon.cpp`, with helper methods in `AppGatewayCommon.h/.cpp` that delegate to `AvOutputDelegate`.
   - **Why:** Matches current pattern used by video output and Dolby getters.
   - **Alternative considered:** Resolve directly in AppGateway JSON-RPC path.
   - **Why not:** Bypasses established COM-RPC request-handler pattern used for AppGatewayCommon-owned APIs.

3. **Map Firebolt methods/events in `resolution.base.json`**
   - Add `audio.volume` and `audio.muted` as COM-RPC methods.
   - Add `audio.onvolumechanged` and `audio.onmutechanged` event routes to `Audio.onVolumeChanged` and `Audio.onMuteChanged`.
   - **Why:** Resolution catalog is the canonical router for Firebolt methods/events.

4. **Notification translation strategy**
   - Subscribe once to AudioOutput notifications on first relevant event registration (same pattern as Dolby Atmos).
   - On Thunder callbacks:
     - `OnVolumeLevelChanged(audioPort, level)` -> dispatch Firebolt event payload for volume changed.
     - `OnMuteStatusChanged(audioPort, muted)` -> dispatch Firebolt event payload for mute changed.
   - **Alternative considered:** perform re-query getter call on event callback.
   - **Why not:** Notification already supplies authoritative changed value; re-query adds latency and extra failure paths.

5. **Testing scope**
   - L0 routing tests for `audio.volume` and `audio.muted` mapping.
   - L0 event registration tests for `audio.onvolumechanged` and `audio.onmutechanged`.
   - L1 tests for delegate getter behavior and notification-to-event translation with mocks.
   - **Why:** Mirrors existing Dolby/videooutput coverage split and catches both routing and behavior defects.

## Risks / Trade-offs

- **[Risk] Payload shape mismatch with Firebolt expectations** -> **Mitigation:** Reuse existing payload formatting conventions in AppGatewayCommon delegates and validate through L1 assertions.
- **[Risk] Event-name casing mismatch between resolver and delegate handler** -> **Mitigation:** Keep lowercased resolver keys and explicit Firebolt event names consistent with `HandleEvent` string checks.
- **[Risk] Notification registration side effects across multiple listeners** -> **Mitigation:** Reuse existing one-time subscription guard (`_audioOutputSubscribed`) behavior.

## Migration Plan

1. Add AppGatewayCommon method wiring and AvOutputDelegate getter/event translation.
2. Add `resolution.base.json` entries for new methods/events.
3. Add/adjust L0 and L1 tests.
4. Run targeted tests for routing/events and delegate behavior.
5. Rollback strategy: revert change set for delegate, routing entries, and tests; no schema/data migration required.
