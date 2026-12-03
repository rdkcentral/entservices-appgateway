# Tasks

## 1. Implement Display.connected getter

- [x] 1.1 Add GetDisplayConnected() method to SystemDelegate.h that queries DisplayInfo via COM-RPC and verify the method compiles
- [x] 1.2 Add handler map entry for "display.connected" in SystemDelegate and verify the method is callable through HandleAppGatewayRequest
- [x] 1.3 Register display.connected in resolution.base.json with alias "org.rdk.AppGatewayCommon" and verify the registration is valid JSON
- [x] 1.4 Implement error handling to return false when DisplayInfo is unavailable and verify L0 test passes

## 2. Implement Display.onConnectedChanged notification

- [x] 2.1 Add EVENT_ON_DISPLAY_CONNECTED_CHANGED constant to SystemDelegate.h and verify the constant is defined
- [x] 2.2 Add DisplayInfo notification handler class inheriting from IConnectionProperties::INotification and verify it compiles
- [x] 2.3 Implement notification callback to post to WorkerPool and dispatch Display.onConnectedChanged event for Thunder's displayconnectionchanged notification and verify the callback compiles
- [x] 2.4 Add subscription to displayconnectionchanged in SystemDelegate constructor with timeout handling and verify subscription succeeds
- [x] 2.5 Add cleanup in SystemDelegate destructor to unsubscribe from displayconnectionchanged and verify no resource leaks
- [x] 2.6 Register display.onConnectedChanged in resolution.base.json with event "Display.onConnectedChanged" and verify the registration is valid JSON

## 3. Add L0 test coverage

- [x] 3.1 Add L0 test for Display.connected when DisplayInfo is unavailable and verify test returns false gracefully
- [x] 3.2 Add L0 test for Display.connected case-insensitivity and verify both "display.connected" and "Display.Connected" work
- [x] 3.3 Add L0 test for Display.onConnectedChanged registration and verify registration succeeds
- [x] 3.4 Run L0 test suite and verify all new tests pass

## 4. Add L1 test coverage with mocked DisplayInfo

- [x] 4.1 Add L1 test for Display.connected returning true when DisplayInfo.Connected() returns true and verify test passes
- [x] 4.2 Add L1 test for Display.connected returning false when DisplayInfo.Connected() returns false and verify test passes
- [x] 4.3 Add L1 test for Display.connected returning true on TV device (Built-in TV) regardless of power state and verify test passes
- [x] 4.4 Add L1 test for Display.connected returning false when DisplayInfo call fails with ERROR_GENERAL and verify test passes
- [x] 4.5 Add L1 test for Display.onConnectedChanged emitting event with value true on connect and verify event is emitted correctly
- [x] 4.6 Add L1 test for Display.onConnectedChanged emitting event with value false on disconnect and verify event is emitted correctly
- [x] 4.7 Add L1 test for Display.onConnectedChanged not emitting event when notification has success: false and verify no event is emitted
- [x] 4.7 Run L1 test suite and verify all new tests pass

## 5. Integration verification

- [x] 5.1 Build the project and verify no compilation errors or warnings
- [x] 5.2 Run full test suite (L0 and L1) and verify all existing tests still pass
- [x] 5.3 Verify Display.connected returns valid JSON boolean (true or false) and not error
- [x] 5.4 Verify Display.onConnectedChanged event payload matches expected format {"value": true|false}
