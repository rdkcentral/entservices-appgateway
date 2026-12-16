# AppGateway

## 1. High-Level Purpose & Architecture

`AppGateway` is the Firebolt-facing request and WebSocket gateway in the RDK/ENT stack. It receives application traffic, resolves aliases and context, calls platform services, and returns responses or events.

It owns gateway lifecycle, resolver integration, responder/WebSocket integration, and telemetry. It does not implement every device API; `AppGatewayCommon`, `AppNotifications`, launch delegates, and platform Thunder plugins provide those services.

## 2. Architectural Overview

```mermaid
flowchart LR
  A[Application] --> W[WebSocket]
  W --> G[AppGateway]
  G --> R[Resolver]
  G --> S[Responder]
  R --> C[AppGatewayCommon]
  R --> P[Thunder plugins]
  S --> M[WebSocket manager]
  G --> T[Telemetry]
```

## 3. Code Organization (Folder & File-Level)

- [AppGateway.h](../AppGateway/AppGateway.h) and [AppGateway.cpp](../AppGateway/AppGateway.cpp): public plugin lifecycle and interface aggregation.
- [AppGatewayImplementation.h](../AppGateway/AppGatewayImplementation.h) and [AppGatewayImplementation.cpp](../AppGateway/AppGatewayImplementation.cpp): resolver-facing requests, context handling, event hooks, and response jobs.
- [AppGatewayResponderImplementation.h](../AppGateway/AppGatewayResponderImplementation.h) and [.cpp](../AppGateway/AppGatewayResponderImplementation.cpp): WebSocket connections, response/emit/request delivery, registries, and jobs.
- [Resolver.h](../AppGateway/Resolver.h) and [Resolver.cpp](../AppGateway/Resolver.cpp): resolution models, alias lookup, configuration loading, and Thunder calls.
- [AppGatewayTelemetry.h](../AppGateway/AppGatewayTelemetry.h) and [.cpp](../AppGateway/AppGatewayTelemetry.cpp): health, metrics, request state, and T2 flushing.
- [resolutions/resolution.base.json](../AppGateway/resolutions/resolution.base.json): base resolution data.
- [CMakeLists.txt](../AppGateway/CMakeLists.txt) and [AppGateway.conf.in](../AppGateway/AppGateway.conf.in): build and runtime configuration.

## 4. Class & Interface Documentation

### `Plugin::AppGateway`

Implements Thunder plugin and JSON-RPC interfaces and aggregates resolver, responder, and telemetry interfaces. `Initialize()` roots and configures implementation objects; `Deinitialize()` unregisters and releases them.

### `AppGatewayImplementation`

Implements resolver and configuration behavior. It handles context augmentation, permission/event decisions, Thunder method invocation, and asynchronous response/event jobs.

### `AppGatewayResponderImplementation`

Owns WebSocket connection state and sends responses, events, and application requests. Its registries track application IDs, paused applications, compliant JSON-RPC mode, and debug settings.

### `Resolver`

Loads JSON resolution records and maps aliases to methods, events, hooks, permissions, and version behavior. It is the policy/data lookup layer rather than the socket layer.

### `AppGatewayTelemetry`

A singleton telemetry implementation that records API, service, health, error, latency, and bootstrap metrics before periodic or threshold-based flushes.

Actual interface-map excerpt: [AppGateway.h](../AppGateway/AppGateway.h#L50-L57).

```cpp
INTERFACE_ENTRY(PluginHost::IPlugin)
INTERFACE_ENTRY(PluginHost::IDispatcher)
INTERFACE_AGGREGATE(Exchange::IAppGatewayResolver, mAppGateway)
INTERFACE_AGGREGATE(Exchange::IAppGatewayResponder, mResponder)
```

## 5. Configuration & Build Integration

`AppGateway.conf.in` declares `org.rdk.AppGateway` with a platform precondition. CMake builds the plugin with Thunder libraries and installs resolution data. Root flags include `PLUGIN_APPGATEWAY`, `BUILD_ENABLE_TELEMETRY_LOGGING`, `USE_THUNDER_R4`, `DISABLE_SECURITY_TOKEN`, and optional gateway automation/configuration definitions.

## 6. Internal Workflows & Execution Flow

Startup stores the shell, initializes telemetry, roots resolver/responder implementations, configures them, and registers JSON-RPC. A request enters through the gateway, is resolved against JSON metadata, invokes `AppGatewayCommon` or another Thunder service, and returns through the responder. Events use notification subscriptions and WebSocket emission. Telemetry aggregates records and flushes to T2. Shutdown unregisters callbacks, drains implementation work as designed, deinitializes telemetry, and releases interfaces.

## 7. Diagrams & Visual Aids

### Class

```mermaid
classDiagram
  class AppGateway
  class AppGatewayImplementation
  class AppGatewayResponderImplementation
  class Resolver
  class AppGatewayTelemetry
  AppGateway --> AppGatewayImplementation
  AppGateway --> AppGatewayResponderImplementation
  AppGateway --> AppGatewayTelemetry
  AppGatewayImplementation --> Resolver
```

### Request/response sequence

```mermaid
sequenceDiagram
  participant A as Application
  participant G as AppGateway
  participant R as Resolver
  participant C as AppGatewayCommon
  participant S as Responder
  A->>G: JSON-RPC/WebSocket request
  G->>R: Resolve(context, method, payload)
  R->>C: Platform request
  C-->>R: Result or error
  R->>S: Respond(context, result)
  S-->>A: WebSocket response
```

### Lifecycle activity

```mermaid
flowchart TD
  A([Start]) --> B[Store shell and initialize telemetry]
  B --> C[Root resolver and responder]
  C --> D{Configuration succeeds?}
  D -- No --> E[Return initialization error]
  D -- Yes --> F[Serve traffic]
  F --> G[Unregister, flush, and release]
  G --> H([Stopped])
```

## 8. Testing & Quality Analysis

Component smoke commands are under [AppGateway/tests](../AppGateway/tests). The `Tests/` tree contains L0/L1/L2 coverage for resolver, responder, context, telemetry, and lifecycle paths. Recommended additions are malformed resolution tests, concurrent connection teardown, bounded payload tests, downstream timeout tests, and telemetry flush failure tests.

**Missing information:** the generated external Thunder interface headers and production deployment topology are not fully contained in this repository.

## 9. Beginner-to-Expert Teaching Mode

**Must know first:** the resolver decides what a method means; the responder sends data; Common and Thunder plugins perform platform work.

**Advanced path:** trace `GatewayContext`, resolution metadata, worker jobs, connection registries, COM-RPC ownership, and telemetry snapshots.
