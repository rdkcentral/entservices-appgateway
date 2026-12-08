# Spec Delta

## ADDED Requirements

### Requirement: VideoOutput.cecState reports the TV device-class error
`VideoOutput.cecState` SHALL return a JSON-RPC error instead of a result when invoked on a TV device.

#### Scenario: cecState is invoked on a TV device
- **WHEN** an application invokes `VideoOutput.cecState` and the active display is an internal TV panel
- **THEN** AppGateway SHALL return an error object with code `-50120` and message `"Wrong device class"`, and SHALL NOT return `"Wrong device class"` in the `result` field

#### Scenario: cecState is invoked on a supported HDMI device
- **WHEN** an application invokes `VideoOutput.cecState` and the active display is a supported HDMI/streambox device
- **THEN** AppGateway SHALL preserve the existing CEC state behavior

#### Scenario: cecState cannot reach the CEC service
- **WHEN** an application invokes `VideoOutput.cecState` on a non-TV device and the CEC service is unavailable or does not provide a usable state
- **THEN** AppGateway SHALL preserve the existing unsupported-state behavior
