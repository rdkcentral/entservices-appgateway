# Design

## Context

`VideoOutputDelegate::GetVideoOutputCecActiveState` already identifies an internal TV panel before acquiring `HdmiCecSource`. The TV branch currently places `"Wrong device class"` in the result payload and returns `Core::ERROR_UNAVAILABLE`, which causes the client-visible response to look like a result rather than a Firebolt error.

The existing `ErrorUtils` in `helpers/UtilsFirebolt.h` serializes JSON-RPC error information and already centralizes Firebolt/framework error construction. The change should extend that boundary with one custom-code helper rather than introduce a second error serializer or alter the gateway transport.

## Goals / Non-Goals

**Goals:**

- Serialize the AC3 error as code `-50120` with message `"Wrong device class"`.
- Use the existing delegate-to-result-payload flow so the non-empty error payload is preserved by AppGateway.
- Keep the existing framework return status for the TV branch unless implementation verification shows that the transport requires a different status.
- Add focused regression coverage for the TV error and supported HDMI CEC behavior.

**Non-Goals:**

- Implementing the broader Jira AC1, AC2, or AC4 error matrix.
- Changing error behavior for other VideoOutput APIs or other device classes.
- Changing resolver metadata, WebSocket framing, request IDs, or global response handling.
- Changing `HdmiCecSource` behavior.

## Decisions

### Decision 1: Add a custom error serializer to `UtilsFirebolt`

Add a small `ErrorUtils` helper that accepts a Firebolt error code and message and serializes them using the existing `Core::JSONRPC::Message::Info` path.

**Rationale:** This reuses the project’s existing error boundary and avoids hardcoding JSON structure inside `VideoOutputDelegate`.

**Alternative rejected:** Constructing the JSON string directly in `VideoOutputDelegate` would duplicate serialization behavior and make future custom Firebolt errors inconsistent.

### Decision 2: Change only the TV-panel branch

When `isTVPanel()` is true, `GetVideoOutputCecActiveState` will assign the custom error payload and return the existing non-success framework status. HDMI/streambox and unavailable-service branches remain unchanged.

**Rationale:** AC3 targets one externally visible condition, and preserving the current status avoids broad changes to AppGateway error propagation.

### Decision 3: Verify at the delegate boundary and through the existing request path

Update the TV-panel L1 test to assert the error code/message payload and retain the HDMI active-state test as a regression check. If the existing request-path test fixture can inspect the serialized response without changing transport code, add that assertion; otherwise keep verification at the delegate boundary and document the preserved response path.

**Rationale:** The targeted behavior is produced by the delegate and passed through unchanged by the current AppGateway implementation.

## Risks / Trade-offs

- **Risk:** `Core::JSONRPC::Message::Info::ToString` may produce an error fragment rather than the complete JSON-RPC envelope. **Mitigation:** Assert the project’s established serialized shape in the focused test and do not alter the transport envelope in this scoped change.
- **Risk:** A custom error helper could accidentally affect existing predefined errors. **Mitigation:** Add a new helper without changing `GetFireboltError` or framework-error helpers; run existing error utility and VideoOutput tests.
- **Risk:** Returning a non-success framework status may trigger fallback replacement if the payload is empty. **Mitigation:** Ensure the TV branch always sets the non-empty custom error payload before returning.

## Migration Plan

No migration is required. Deploying the change changes only the TV-device `VideoOutput.cecState` response from a result string to the specified error object. Rollback is a source revert.
