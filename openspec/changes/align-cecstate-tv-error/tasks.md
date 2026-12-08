# Tasks

## 1. Serialize the AC3 error

- [x] 1.1 Add a focused `ErrorUtils` helper in `helpers/UtilsFirebolt.h` for serializing custom Firebolt error code/message pairs and verify it produces code `-50120` with message `"Wrong device class"`
- [x] 1.2 Update only the TV-panel branch of `VideoOutputDelegate::GetVideoOutputCecActiveState` to use the custom error helper while preserving its existing non-success status and verify the HDMI/streambox branches remain unchanged

## 2. Add focused regression coverage

- [x] 2.1 Update the TV-panel L1 test to assert the serialized error payload contains code `-50120` and message `"Wrong device class"` instead of a result string
- [x] 2.2 Preserve or add an L1 regression assertion that a supported HDMI/streambox CEC request still returns `"active"` and verify unavailable CEC service behavior remains `"unsupported"`

## 3. Verify the scoped change

- [ ] 3.1 Build and run the focused VideoOutput/AppGatewayCommon L1 tests, verifying the AC3 error response and existing CEC behavior
- [x] 3.2 Run OpenSpec validation and confirm the change contains no modifications to resolver metadata, global response routing, SpeechSynthesis, or unrelated APIs
