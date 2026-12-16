# AppGatewayCommon

## 1. High-Level Purpose & Architecture

`AppGatewayCommon` is the device/service adapter layer behind the gateway. It translates Firebolt method names into operations on system, user settings, network, lifecycle, display, video, audio, TTS, and application services.

It owns handler routing, authentication hooks, event registration, and delegate coordination. It does not provide WebSocket transport, resolution loading, or the global event subscriber map.

## 2. Architectural Overview

```mermaid
flowchart LR
  G[AppGateway] --> C[AppGatewayCommon]
  C --> H[Handler map]
  C --> S[SettingsDelegate]
  S --> SYS[System]
  S --> U[User settings]
  S --> N[Network]
  S --> V[Display and video]
  S --> L[Lifecycle and actions]
  S --> T[TTS]
```

## 3. Code Organization (Folder & File-Level)

- [AppGatewayCommon.h](../AppGatewayCommon/AppGatewayCommon.h): public interfaces, handler declarations, lifecycle state, and event jobs.
- [AppGatewayCommon.cpp](../AppGatewayCommon/AppGatewayCommon.cpp): initialization, handler map, request dispatch, authentication, and event registration.
- [SettingsDelegate.h](../AppGatewayCommon/delegate/SettingsDelegate.h): owns and exposes subsystem delegates.
- [SystemDelegate.h](../AppGatewayCommon/delegate/SystemDelegate.h): system, display, branding, localization, and worker event handling.
- [UserSettingsDelegate.h](../AppGatewayCommon/delegate/UserSettingsDelegate.h): accessibility, language, captions, and user settings.
- [NetworkDelegate.h](../AppGatewayCommon/delegate/NetworkDelegate.h): network status and notifications.
- [LifecycleDelegate.h](../AppGatewayCommon/delegate/LifecycleDelegate.h): lifecycle state, intent, focus, and session operations.
- [VideoOutputDelegate.h](../AppGatewayCommon/delegate/VideoOutputDelegate.h) and [AvOutputDelegate.h](../AppGatewayCommon/delegate/AvOutputDelegate.h): output capabilities and events.
- [AppDelegate.h](../AppGatewayCommon/delegate/AppDelegate.h): app-scoped IDs and shared storage.
- [TTSDelegate.h](../AppGatewayCommon/delegate/TTSDelegate.h): speech APIs and events.
- [CMakeLists.txt](../AppGatewayCommon/CMakeLists.txt) and [AppGatewayCommon.conf.in](../AppGatewayCommon/AppGatewayCommon.conf.in): build/runtime integration.

## 4. Class & Interface Documentation

### `AppGatewayCommon`

Implements gateway request handling, notification handling, and authentication interfaces. It owns `SettingsDelegate`, shell state, handler routing, and active event-registration jobs.

### `EventRegistrationJob`

A worker-pool job that calls delegate event registration without blocking the request path and participates in active-job drain accounting.

### `SettingsDelegate`

Creates the subsystem delegates and provides typed accessors. Its lifetime controls the lifetime of the platform adapters.

### Subsystem delegates

Each delegate encapsulates one platform concern and uses Thunder COM-RPC or JSON-RPC links where the interface requires them. Interface details and method names are defined directly in the delegate headers.

Actual declaration excerpt: [AppGatewayCommon.h](../AppGatewayCommon/AppGatewayCommon.h#L118-L127).

```cpp
virtual Core::hresult HandleAppGatewayRequest(
    const Exchange::GatewayContext &context,
    const string& method,
    const string &payload,
    string& result) override;
```

## 5. Configuration & Build Integration

`AppGatewayCommon.conf.in` defines the `org.rdk.AppGatewayCommon` callsign and platform precondition. CMake uses C++11, Thunder plugin/definition libraries, `uuid`, and `MODULE_NAME=Plugin_AppGatewayCommon`. `ENABLE_FIREBOLT_TEXTTRACK` enables optional caption styling. Root options include `RDKAPPMANAGERS_PATH`, `DISABLE_SECURITY_TOKEN`, and `USE_THUNDER_R4`.

## 6. Internal Workflows & Execution Flow

Initialization stores the shell, starts telemetry, creates `SettingsDelegate`, and injects the shell into it. Requests are looked up in the handler map, validated, and forwarded to a delegate. Reads serialize values into `result`; writes return framework status. Authentication maps session and application identifiers. Event registration uses `EventRegistrationJob`. Shutdown drains active jobs, cleans delegates, releases the shell, and stops telemetry.

## 7. Diagrams & Visual Aids

### Class

```mermaid
classDiagram
  class AppGatewayCommon
  class SettingsDelegate
  class EventRegistrationJob
  class SystemDelegate
  class UserSettingsDelegate
  AppGatewayCommon --> SettingsDelegate
  AppGatewayCommon --> EventRegistrationJob
  SettingsDelegate --> SystemDelegate
  SettingsDelegate --> UserSettingsDelegate
```

### Request sequence

```mermaid
sequenceDiagram
  participant G as AppGateway
  participant C as AppGatewayCommon
  participant D as Delegate
  participant P as Platform plugin
  G->>C: HandleAppGatewayRequest(context, method, payload)
  C->>C: Find handler
  C->>D: Invoke subsystem method
  D->>P: COM-RPC/JSON-RPC call
  P-->>D: Value or error
  D-->>C: hresult and result
  C-->>G: Response
```

### Lifecycle activity

```mermaid
flowchart TD
  A([Activate]) --> B[Acquire shell]
  B --> C[Create SettingsDelegate]
  C --> D[Route requests and events]
  D --> E[Drain event jobs]
  E --> F[Cleanup delegates and release shell]
  F --> G([Deactivate])
```

## 8. Testing & Quality Analysis

The `Tests/` tree contains L0 and L1 tests for routing, system, network, user settings, lifecycle, display, branding, events, and app delegates. Recommended additions include handler-map completeness tests, authorization-negative tests, concurrent shutdown/event-registration tests, and platform-call failure propagation tests.

**Missing information:** external Thunder service implementations and generated interface definitions are not present, so hardware-specific effects cannot be validated here.

## 9. Beginner-to-Expert Teaching Mode

**Must know first:** this is an adapter and dispatcher, not a socket server. A method string selects a handler, and the handler calls a platform delegate.

**Advanced path:** trace `GatewayContext`, payload validation, authentication, COM-RPC ownership, delegate event registration, and worker shutdown accounting.
