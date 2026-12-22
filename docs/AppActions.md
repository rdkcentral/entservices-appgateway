# AppActions

## 1. High-Level Purpose & Architecture

`AppActions` is the Thunder plugin that accepts app-to-app action requests and broadcasts them to registered action consumers. It belongs to the RDK/ENT application-services layer and uses COM-RPC, generated JSON-RPC bindings, and the Thunder worker pool.

It owns action notification registration, asynchronous delivery, telemetry setup, and plugin lifecycle. It does not launch applications or implement WebSocket transport; those concerns belong to consumers and `AppGateway`.

## 2. Architectural Overview

`Plugin::AppActions` is the public wrapper. `AppActionsImplementation` implements `Exchange::IAppActions`; `NotifyJob` moves callbacks off the request thread.

```mermaid
flowchart LR
  C[Application client] --> W[Plugin::AppActions]
  W --> I[AppActionsImplementation]
  I --> J[NotifyJob]
  J --> N[Registered INotification clients]
  I --> T[Telemetry]
```

## 3. Code Organization (Folder & File-Level)

- [AppActions.h](../AppActions/AppActions.h): public plugin class and remote notification bridge.
- [AppActions.cpp](../AppActions/AppActions.cpp): lifecycle, service registration, roots, JSON-RPC registration, and deactivation handling.
- [AppActionsImplementation.h](../AppActions/AppActionsImplementation.h): implementation class, callback list, mutex, and `NotifyJob`.
- [AppActionsImplementation.cpp](../AppActions/AppActionsImplementation.cpp): `ActionStart`, registration, dispatch, configuration, and teardown.
- [Module.h](../AppActions/Module.h) and [Module.cpp](../AppActions/Module.cpp): module metadata.
- [CMakeLists.txt](../AppActions/CMakeLists.txt): build target and install integration.
- [AppActions.conf.in](../AppActions/AppActions.conf.in): generated Thunder configuration.

## 4. Class & Interface Documentation

### `Plugin::AppActions`

Implements Thunder plugin and dispatcher interfaces and aggregates `Exchange::IAppActions`. It owns the shell, connection ID, implementation, configuration interface, and `Notification` sink.

### `AppActionsImplementation`

Implements `Exchange::IAppActions` and `Exchange::IConfiguration`. `ActionStart()` submits a `NotifyJob`; `Register()` and `Unregister()` maintain callback ownership under `mAdminLock`; dispatch snapshots callbacks and invokes them outside the lock.

### `NotifyJob`

A `Core::IDispatch` job carrying initiator, intent, and handler app ID. It retains the parent implementation while queued and calls `DispatchActionStartRequest()` when executed.

Actual interface-map excerpt: [AppActions.h](../AppActions/AppActions.h#L54-L59).

```cpp
INTERFACE_ENTRY(PluginHost::IPlugin)
INTERFACE_ENTRY(PluginHost::IDispatcher)
INTERFACE_AGGREGATE(Exchange::IAppActions, mAppActions)
```

## 5. Configuration & Build Integration

`AppActions.conf.in` defines the `org.rdk.AppActions` callsign and platform precondition. The component CMake file builds the wrapper and implementation targets with Thunder plugin definitions, C++11, warning flags, and `uuid`. The root option is `PLUGIN_APPACTIONS`; telemetry behavior is controlled by `BUILD_ENABLE_TELEMETRY_LOGGING`.

## 6. Internal Workflows & Execution Flow

Startup stores the shell, roots the implementation, obtains configuration, configures the implementation, registers the remote notification sink, and registers generated JSON-RPC methods. A request calls `ActionStart()`, which submits `NotifyJob`; each registered callback receives the action. Shutdown unregisters listeners and JSON-RPC, terminates the remote connection, releases interfaces, and clears the shell.

## 7. Diagrams & Visual Aids

### Class

```mermaid
classDiagram
  class AppActions
  class AppActionsImplementation
  class Notification
  class NotifyJob
  AppActions --> Notification
  AppActions --> AppActionsImplementation
  AppActionsImplementation --> NotifyJob
  Notification --> AppActions
```

### Action sequence

```mermaid
sequenceDiagram
  participant C as Client
  participant W as AppActions
  participant I as Implementation
  participant J as NotifyJob
  participant N as Notification
  C->>W: ActionStart(...)
  W->>I: ActionStart(...)
  I->>J: Submit
  J->>N: OnActionStartRequest
  N-->>C: JSON-RPC event
```

### Lifecycle activity

```mermaid
flowchart TD
  A([Activate]) --> B[Root and configure implementation]
  B --> C[Register JSON-RPC and listeners]
  C --> D[Serve action requests]
  D --> E[Unregister and release]
  E --> F([Deactivate])
```

## 8. Testing & Quality Analysis

The repository contains component test notes under [AppActions/tests](../AppActions/tests). The broader `Tests/` tree contains L0/L1 coverage. Important tests should cover duplicate registration, unregister during dispatch, worker submission failure, remote deactivation, and shutdown with queued jobs. Launch-policy behavior is external and cannot be verified here.

## 9. Beginner-to-Expert Teaching Mode

**Must know first:** the wrapper exposes Thunder APIs; the implementation is a callback broker; `NotifyJob` makes delivery asynchronous.

**Advanced path:** study interface maps, AddRef/Release ownership, callback snapshotting, worker-pool lifecycle, and generated JSON-RPC events.

**Missing information:** generated Thunder interface definitions and the final platform launch consumer are outside this repository.
