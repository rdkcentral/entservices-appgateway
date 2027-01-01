# AppNotifications

## 1. High-Level Purpose & Architecture

`AppNotifications` provides shared event subscription and fan-out for applications. It bridges upstream Thunder notifications to registered application contexts and routes them to gateway or launch-delegate responders.

It owns subscriber state, upstream registration bookkeeping, event filtering, and cleanup. It does not own WebSocket transport or produce platform events.

## 2. Architectural Overview

```mermaid
flowchart LR
  P[Thunder producer] --> M[ThunderSubscriptionManager]
  M --> E[Emitter]
  E --> S[SubscriberMap]
  A[Application] --> API[IAppNotifications]
  API --> S
  S --> G[AppGateway responder]
  S --> D[Launch delegate responder]
```

## 3. Code Organization (Folder & File-Level)

- [AppNotifications.h](../AppNotifications/AppNotifications.h): public plugin wrapper and aggregated interface.
- [AppNotifications.cpp](../AppNotifications/AppNotifications.cpp): lifecycle, root acquisition, JSON-RPC registration, and teardown.
- [AppNotificationsImplementation.h](../AppNotifications/AppNotificationsImplementation.h): `SubscriberMap`, `ThunderSubscriptionManager`, `Emitter`, `SubscriberJob`, and `EmitJob` declarations.
- [AppNotificationsImplementation.cpp](../AppNotifications/AppNotificationsImplementation.cpp): subscription, emission, cleanup, dispatch, and configuration logic.
- [Module.h](../AppNotifications/Module.h) and [Module.cpp](../AppNotifications/Module.cpp): module metadata.
- [CMakeLists.txt](../AppNotifications/CMakeLists.txt) and [AppNotifications.conf.in](../AppNotifications/AppNotifications.conf.in): build/runtime configuration.

## 4. Class & Interface Documentation

### `Plugin::AppNotifications`

Implements Thunder plugin and JSON-RPC interfaces and aggregates `Exchange::IAppNotifications`. It owns the shell, implementation pointer, and remote connection ID.

### `AppNotificationsImplementation`

Implements `IAppNotifications` and `IConfiguration`. It coordinates the subscriber map and upstream subscription manager.

### `SubscriberMap`

Stores normalized event keys and application notification contexts under a mutex. It supports add, remove, lookup, cleanup, and event update operations.

### `ThunderSubscriptionManager`

Maintains shared upstream `(module,event)` registrations and invokes `HandleAppEventNotifier` when the first or last local subscriber changes state.

### `Emitter`, `SubscriberJob`, and `EmitJob`

`Emitter` receives producer callbacks. `SubscriberJob` changes upstream registration asynchronously; `EmitJob` performs event fan-out asynchronously.

Actual declaration excerpt: [AppNotificationsImplementation.h](../AppNotifications/AppNotificationsImplementation.h#L157-L212).

```cpp
class SubscriberJob;
class EmitJob;
class Emitter;
```

## 5. Configuration & Build Integration

`AppNotifications.conf.in` defines the `org.rdk.AppNotifications` callsign and platform precondition. CMake builds the plugin with C++11, Thunder plugin/definition libraries, `MODULE_NAME=Plugin_AppNotifications`, warning flags, and linker checks. The root option is `PLUGIN_APPNOTIFICATIONS`.

## 6. Internal Workflows & Execution Flow

A subscription normalizes the event and stores the context; the first local listener causes an upstream registration. A producer callback reaches `Emitter`, which submits `EmitJob`. `SubscriberMap` matches event and optional app ID, then dispatches to the gateway or launch delegate responder. Cleanup removes contexts by connection and origin. Shutdown unsubscribes tracked upstream notifications and releases interfaces.

## 7. Diagrams & Visual Aids

### Class

```mermaid
classDiagram
  class AppNotificationsImplementation
  class SubscriberMap
  class ThunderSubscriptionManager
  class Emitter
  class SubscriberJob
  class EmitJob
  AppNotificationsImplementation --> SubscriberMap
  AppNotificationsImplementation --> ThunderSubscriptionManager
  AppNotificationsImplementation --> Emitter
  Emitter --> EmitJob
  ThunderSubscriptionManager --> SubscriberJob
```

### Subscription/event sequence

```mermaid
sequenceDiagram
  participant A as Application
  participant N as AppNotifications
  participant M as Subscription manager
  participant P as Producer
  participant R as Responder
  A->>N: Subscribe(context, module, event)
  N->>M: Register if first listener
  M->>P: HandleAppEventNotifier
  P-->>N: Event callback
  N->>N: Match subscriber contexts
  N->>R: Emit(context, payload)
  R-->>A: Notification
```

### Lifecycle activity

```mermaid
flowchart TD
  A([Start]) --> B[Configure shell]
  B --> C[Accept subscriptions]
  C --> D[Receive producer events]
  D --> E[Fan out matching contexts]
  E --> F[Cleanup disconnected contexts]
  F --> G[Unsubscribe upstream events]
  G --> H([Stop])
```

## 8. Testing & Quality Analysis

The repository contains component smoke commands under [AppNotifications/tests](../AppNotifications/tests), and broader L0/L1 coverage under `Tests/`. Recommended tests include concurrent subscribe/emit/cleanup, duplicate subscription behavior, producer deactivation, responder unavailability, stale-event suppression, and shutdown with queued jobs.

**Missing information:** producer implementations and generated external interface headers are outside the repository.

## 9. Beginner-to-Expert Teaching Mode

**Must know first:** local subscribers are many-to-one registrations; the producer subscription is shared per module/event, then events are fanned out locally.

**Advanced path:** study normalized keys, app-ID filtering, context conversion, worker-pool job ownership, mutex boundaries around external callbacks, and teardown ordering.
