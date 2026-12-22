# AppNotifications L2 Tests - Quick Reference

This document defines live-Thunder integration coverage for the `AppNotifications` plugin. Tests run through `Controller.1` and real JSON-RPC/COM-RPC boundaries, use real activated Thunder peers where available, and use only the shared L2 platform mocks for unavailable hardware or platform daemons. The target is at least 75% line and branch coverage of `AppNotifications.cpp` and `AppNotificationsImplementation.cpp`, with 100% coverage of the public plugin and interface methods.

## Source and Runtime Scope

| Item | Value |
|---|---|
| Plugin source | `AppNotifications/AppNotifications.cpp`, `AppNotifications/AppNotifications.h` |
| Implementation source | `AppNotifications/AppNotificationsImplementation.cpp`, `AppNotifications/AppNotificationsImplementation.h` |
| Public interfaces | `Exchange::IAppNotifications`, `Exchange::IConfiguration`, `Exchange::IAppNotificationHandler::IEmitter` |
| Plugin callsign | `org.rdk.AppNotifications` |
| Implementation service | `AppNotificationsImplementation` |
| Configuration | `AppNotifications/AppNotifications.config` and `AppNotifications/AppNotifications.conf.in` |
| Existing smoke commands | `AppNotifications/tests/CurlCmds.md` |
| Lower-level coverage | `Tests/L0Tests/AppNotifications`, `Tests/L1Tests/tests/test_AppNotifications.cpp` |

## Dependency Classification

| Dependency / peer | Classification | L2 setup and expected behavior |
|---|---|---|
| Thunder `Platform` precondition | Required | Must be available before activating `org.rdk.AppNotifications`; activation is asserted through `Controller.1.activate`. |
| Upstream module implementing `IAppNotificationHandler` | Optional per event | Activate the named producer when available. If absent, `Subscribe` still returns `Core::ERROR_NONE`, while the asynchronous upstream registration logs failure and no producer callback is expected. |
| `org.rdk.AppGateway` responder | Optional for gateway-origin delivery | Activate when available. If absent, event processing must remain safe and produce no crash; no gateway notification can be asserted. |
| Internal gateway / launch-delegate responder | Optional for non-gateway-origin delivery | Activate when available. If absent, event processing must remain safe and produce no crash. |
| Hardware, IARM/RBus, and platform daemons | Mocked only where required | No L2 test depends on real hardware. |

## Plugin Activation & Lifecycle

These tests validate the real Thunder lifecycle, implementation rooting, configuration handoff, and teardown.

| Test ID | Description | Files Under Test | Methods Being Tested | Test Type (Positive / Negative / Boundary / Lifecycle / Integration-L2 / Event-Delivery / Error-Handling) | Input Params | Expected Results |
|---|---|---|---|---|---|---|
| AN-L2-001 | Activate the required `Platform` precondition and then AppNotifications. | `AppNotifications/AppNotifications.conf.in`, `AppNotifications/AppNotifications.cpp`, `AppNotifications/AppNotificationsImplementation.cpp` | `Controller.1.activate` (JSON-RPC); `AppNotifications::Initialize` (plugin lifecycle); `AppNotificationsImplementation::Configure` (COM-RPC/internal) | Positive / Lifecycle / Integration-L2 | Callsign `org.rdk.AppNotifications` | Activation returns `Core::ERROR_NONE`; `Initialize` roots `IAppNotifications`; configuration is applied; no initialization error text is returned. |
| AN-L2-002 | Verify the plugin exposes its aggregated `IAppNotifications` interface after activation. | `AppNotifications/AppNotifications.h`, `AppNotifications/AppNotifications.cpp` | Interface map and `IAppNotifications` aggregation (COM-RPC) | Positive / Integration-L2 | Open plugin shell and query `IAppNotifications` | Query succeeds through the live Thunder boundary. |
| AN-L2-003 | Deactivate and reactivate the plugin. | `AppNotifications/AppNotifications.cpp`, `AppNotifications/AppNotificationsImplementation.cpp` | `Deinitialize`, `ThunderSubscriptionManager::Cleanup` (lifecycle/internal) | Lifecycle / Integration-L2 | `Controller.1.deactivate` then `activate` (JSON-RPC) | Telemetry and remote connection cleanup complete; reactivation succeeds without stale usable registrations or crash. |
| AN-L2-004 | Exercise activation when the implementation root cannot be acquired. | `AppNotifications/AppNotifications.cpp` | `AppNotifications::Initialize` (plugin lifecycle) | Negative / Error-Handling | Test lane with implementation unavailable | Initialization returns the documented non-empty error; the process remains alive. This lane is environment-controlled and must not accept arbitrary alternate success codes. |
| AN-L2-005 | Exercise the matching remote deactivation callback path when supported by the Thunder runtime. | `AppNotifications/AppNotifications.cpp` | `AppNotifications::Deactivated` (COM-RPC/lifecycle callback) | Lifecycle / Boundary | Matching `IRemoteConnection::Id()` | A worker-pool deactivated/failure job is submitted. If the runtime does not register this callback for this component, mark the case not applicable and retain L0 coverage. |

## Configuration

The implementation does not parse application configuration; configuration establishes the shell reference used for runtime peer lookup. These tests therefore focus on real plugin configuration and valid/invalid lifecycle configuration.

| Test ID | Description | Files Under Test | Methods Being Tested | Test Type (Positive / Negative / Boundary / Lifecycle / Integration-L2 / Event-Delivery / Error-Handling) | Input Params | Expected Results |
|---|---|---|---|---|---|---|
| AN-L2-006 | Configure with a valid live Thunder shell. | `AppNotifications/AppNotificationsImplementation.cpp`, `AppNotifications/AppNotificationsImplementation.h` | `AppNotificationsImplementation::Configure` (COM-RPC/internal) | Positive / Integration-L2 | Valid `IShell*` supplied by plugin activation | Returns `Core::ERROR_NONE`; shell is retained and later `QueryInterfaceByCallsign` calls are possible. |
| AN-L2-007 | Confirm configuration is applied during normal plugin initialization. | `AppNotifications/AppNotifications.cpp`, `AppNotifications/AppNotificationsImplementation.cpp` | `Initialize`, `IConfiguration::Configure` (lifecycle/internal) | Positive / Lifecycle | Normal activation | Missing optional configuration interface does not independently fail initialization; rooted `IAppNotifications` determines success. |
| AN-L2-008 | Activate using the checked-in generated configuration. | `AppNotifications/AppNotifications.conf.in`, `AppNotifications/AppNotifications.config` | Controller activation and `Initialize` (JSON-RPC) | Integration-L2 / Configuration | Generated callsign, `precondition=["Platform"]`, startup order | The generated callsign is `org.rdk.AppNotifications`; activation honors the Platform precondition. |
| AN-L2-009 | Attempt activation with an invalid or unavailable generated configuration. | `AppNotifications/AppNotifications.conf.in`, `AppNotifications/AppNotifications.cpp` | `Controller.1.activate`, `Initialize` (JSON-RPC) | Negative / Configuration / Error-Handling | Missing implementation library or invalid plugin configuration | Controller reports the documented activation failure; no test loosens assertions to accept unrelated status codes. |

## AppNotifications Interface (COM-RPC)

These tests exercise all three public `IAppNotifications` methods through a real interface proxy.

| Test ID | Description | Files Under Test | Methods Being Tested | Test Type (Positive / Negative / Boundary / Lifecycle / Integration-L2 / Event-Delivery / Error-Handling) | Input Params | Expected Results |
|---|---|---|---|---|---|---|
| AN-L2-010 | Subscribe a first listener for an event. | `AppNotifications/AppNotificationsImplementation.cpp`, `AppNotifications/AppNotificationsImplementation.h`, `interfaces/IAppNotifications.h` | `IAppNotifications::Subscribe` (COM-RPC) | Positive / Integration-L2 | Context `{requestId, connectionId, appId, origin, version}`, `listen=true`, module callsign, event | Returns `Core::ERROR_NONE`; event context is stored; one asynchronous upstream registration is attempted. |
| AN-L2-011 | Subscribe a second listener for the same event. | Same as AN-L2-010 | `Subscribe` (COM-RPC); `SubscriberMap::Exists/Add` (internal) | Boundary / Integration-L2 | Same event, different context | Returns `Core::ERROR_NONE`; both contexts are retained and no additional upstream registration is required for the normal sequential path. |
| AN-L2-012 | Unsubscribe one of multiple listeners. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe(listen=false)` (COM-RPC) | Positive / Integration-L2 | Exact previously registered context | Returns `Core::ERROR_NONE`; only the matching context is removed; remaining listener remains eligible for delivery. |
| AN-L2-013 | Unsubscribe the last listener. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe(listen=false)` (COM-RPC) | Positive / Lifecycle | Exact final context | Returns `Core::ERROR_NONE`; event bucket is removed and asynchronous upstream unregistration is attempted. |
| AN-L2-014 | Unsubscribe an unknown context/event. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe(listen=false)` (COM-RPC) | Negative / Boundary | Unknown context and event | Returns `Core::ERROR_NONE` as implemented; no crash. The test records whether the implementation schedules an upstream unsubscribe for the absent event. |
| AN-L2-015 | Verify event-key case normalization. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe`, `SubscriberMap::Add/Remove/Get/Exists` (COM-RPC/internal) | Boundary / Integration-L2 | Subscribe with mixed-case event, query/emit using another case | Subscriber lookup treats event keys case-insensitively. |
| AN-L2-016 | Verify duplicate context behavior. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe`, `SubscriberMap::Add/Remove` (COM-RPC/internal) | Boundary | Same context submitted twice | Both entries are stored because `Add` has no duplicate guard; exact removal removes equal entries according to implementation behavior. |
| AN-L2-017 | Record and remove contexts by connection and origin. | `AppNotifications/AppNotificationsImplementation.cpp` | `IAppNotifications::Cleanup` (COM-RPC); `SubscriberMap::CleanupNotifications` (internal) | Positive / Integration-L2 | `connectionId`, exact origin | Returns `Core::ERROR_NONE`; matching contexts across event buckets are removed; unrelated connection/origin contexts remain. |
| AN-L2-018 | Cleanup an unknown connection or origin. | `AppNotifications/AppNotificationsImplementation.cpp` | `Cleanup` (COM-RPC) | Boundary / Error-Handling | Unknown ID/origin | Returns `Core::ERROR_NONE`; no existing unrelated context is removed and no crash occurs. |

## Event Subscription & Delivery

These tests prove producer registration, asynchronous callback delivery, app filtering, versioned-event handling, routing, and unsubscribe silence using a condition-variable notification handler.

| Test ID | Description | Files Under Test | Methods Being Tested | Test Type (Positive / Negative / Boundary / Lifecycle / Integration-L2 / Event-Delivery / Error-Handling) | Input Params | Expected Results |
|---|---|---|---|---|---|---|
| AN-L2-019 | Subscribe through a real upstream `IAppNotificationHandler`. | `AppNotifications/AppNotificationsImplementation.cpp`, `interfaces/IAppNotifications.h` | `Subscribe` and `ThunderSubscriptionManager::HandleNotifier` (COM-RPC) | Event-Delivery / Integration-L2 | Activated producer callsign and event | Producer receives `HandleAppEventNotifier(&Emitter,event,true,status)` and reports successful status. |
| AN-L2-020 | Deliver a producer event to a gateway-origin context. | `AppNotifications/AppNotificationsImplementation.cpp`, `AppNotifications/AppNotificationsImplementation.h` | `IEmitter::Emit`, `SubscriberMap::EventUpdate`, `DispatchToGateway` (COM-RPC) | Event-Delivery / Integration-L2 | Event, opaque payload, matching app ID, origin `org.rdk.AppGateway` | Within bounded `wait_for`, AppGateway responder receives the converted context, base event name, and unchanged payload. |
| AN-L2-021 | Deliver a producer event to a non-gateway origin. | Same as AN-L2-020 | `IEmitter::Emit`, `DispatchToLaunchDelegate` (COM-RPC) | Event-Delivery / Integration-L2 | Event, payload, non-gateway origin | Internal gateway responder receives the event; gateway responder is not used. |
| AN-L2-022 | Broadcast an event when producer app ID is empty. | `AppNotifications/AppNotificationsImplementation.cpp` | `Emit`, `Emitter::Emit`, `EventUpdate` (COM-RPC) | Event-Delivery / Boundary | Empty `appId`, matching event | All contexts subscribed to the event receive one delivery each. |
| AN-L2-023 | Filter an event by producer app ID. | `AppNotifications/AppNotificationsImplementation.cpp` | `Emit`, `EventUpdate` (COM-RPC) | Event-Delivery / Positive | Non-empty producer app ID | Only contexts with equal `context.appId` receive the event. |
| AN-L2-024 | Verify versioned event delivery. | `AppNotifications/AppNotificationsImplementation.cpp`, `ContextUtils` | `Emitter::Emit`, `EventUpdate`, `ContextUtils::GetBaseEventNameFromVersionedEvent` (COM-RPC) | Event-Delivery / Boundary | Subscription/event with supported version suffix such as `.v8` | Lookup uses the subscribed key; delivered event name removes the supported version suffix as implemented. |
| AN-L2-025 | Verify unsubscribe prevents later delivery. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe(false)`, `Emit`, `IEmitter::Emit` (COM-RPC) | Event-Delivery / Negative | Subscribe, unsubscribe, then emit | Bounded wait confirms no handler/responder callback after unsubscribe. |
| AN-L2-026 | Emit an event with no active listeners. | `AppNotifications/AppNotificationsImplementation.cpp` | `Emit`, `EventUpdate` (COM-RPC) | Negative / Event-Delivery | Unknown event, payload, app ID | Returns `Core::ERROR_NONE`; asynchronous processing logs/handles no listener safely and does not crash. |
| AN-L2-027 | Emit empty payload and empty event boundary values. | `AppNotifications/AppNotificationsImplementation.cpp` | `Emit` (COM-RPC) | Boundary / Error-Handling | Empty event or payload | Returns `Core::ERROR_NONE` as implemented; no crash. Delivery is asserted only when a valid matching subscription exists. |

## Responder and Notification Lifecycle

Responder acquisition is lazy; these cases validate real routing and safe behavior when responder peers are available or absent.

| Test ID | Description | Files Under Test | Methods Being Tested | Test Type (Positive / Negative / Boundary / Lifecycle / Integration-L2 / Event-Delivery / Error-Handling) | Input Params | Expected Results |
|---|---|---|---|---|---|---|
| AN-L2-028 | Acquire and cache the AppGateway responder on first gateway delivery. | `AppNotifications/AppNotificationsImplementation.cpp` | `SubscriberMap::DispatchToGateway` and `IAppGatewayResponder::Emit` (COM-RPC) | Positive / Integration-L2 | Gateway-origin context and matching event | `QueryInterfaceByCallsign("org.rdk.AppGateway")` succeeds; responder `Emit` is called with converted context. |
| AN-L2-029 | Acquire and cache the internal responder on first non-gateway delivery. | `AppNotifications/AppNotificationsImplementation.cpp` | `DispatchToLaunchDelegate` and responder `Emit` (COM-RPC) | Positive / Integration-L2 | Non-gateway origin context | Internal responder lookup succeeds and receives the event. |
| AN-L2-030 | Handle missing AppGateway responder gracefully. | `AppNotifications/AppNotificationsImplementation.cpp` | `DispatchToGateway` (COM-RPC) | Negative / Dependency-Unavailable | Gateway peer not activated | Event processing logs unavailable responder and returns safely; no crash. |
| AN-L2-031 | Handle missing internal responder gracefully. | `AppNotifications/AppNotificationsImplementation.cpp` | `DispatchToLaunchDelegate` (COM-RPC) | Negative / Dependency-Unavailable | Internal peer not activated | Event processing logs unavailable responder and returns safely; no crash. |
| AN-L2-032 | Verify cleanup removes only matching origin contexts. | `AppNotifications/AppNotificationsImplementation.cpp` | `Cleanup`, `CleanupNotifications` (COM-RPC) | Event-Delivery / Lifecycle | Same connection ID with gateway and non-gateway origins | Only contexts matching both connection ID and origin are removed. |

## Dependency-Unavailable Degradation

Each optional runtime peer is tested absent explicitly; the test must record the activation result and assert the corresponding documented degraded behavior.

| Test ID | Description | Files Under Test | Methods Being Tested | Test Type (Positive / Negative / Boundary / Lifecycle / Integration-L2 / Event-Delivery / Error-Handling) | Input Params | Expected Results |
|---|---|---|---|---|---|---|
| AN-L2-033 | Subscribe when the upstream producer is absent. | `AppNotifications/AppNotificationsImplementation.cpp` | `Subscribe`, `ThunderSubscriptionManager::HandleNotifier` (COM-RPC) | Negative / Dependency-Unavailable | Producer callsign intentionally not activated | Public `Subscribe` returns `Core::ERROR_NONE`; async lookup returns unavailable and no event delivery occurs. |
| AN-L2-034 | Emit when AppGateway responder is absent. | `AppNotifications/AppNotificationsImplementation.cpp` | `Emit`, `EventUpdate`, `DispatchToGateway` (COM-RPC) | Negative / Dependency-Unavailable | Gateway-origin context, AppGateway not activated | No crash; event is dropped after responder lookup failure. |
| AN-L2-035 | Emit when internal responder is absent. | `AppNotifications/AppNotificationsImplementation.cpp` | `Emit`, `EventUpdate`, `DispatchToLaunchDelegate` (COM-RPC) | Negative / Dependency-Unavailable | Non-gateway context, internal responder not activated | No crash; event is dropped after responder lookup failure. |
| AN-L2-036 | Deactivate an upstream producer after registration. | `AppNotifications/AppNotificationsImplementation.cpp` | `ThunderSubscriptionManager::HandleNotifier`, `Emitter::Emit` (COM-RPC) | Negative / Lifecycle / Dependency-Unavailable | Registered producer deactivated before emission | Subsequent producer-side failure does not crash AppNotifications; cleanup remains safe. |

## Transport and Thunder Runtime Constraints

- `Subscribe`, `Emit`, and `Cleanup` are `@json:omit` interface methods and should be tested through COM-RPC. The outer plugin itself is reachable through Controller JSON-RPC for activation/deactivation.
- `IAppNotificationHandler::HandleAppEventNotifier` and `IEmitter::Emit` are COM-RPC interfaces. Event delivery must be observed through a real interface handler and a bounded `std::condition_variable::wait_for`.
- Do not assert on an interface pointer value or internal map directly in L2. Internal map/key normalization and exact duplicate semantics remain covered by L0/L1.
- `Subscribe` and `Emit` are asynchronous. Assert the immediate documented return code separately from eventual registration/delivery.
- If a test uses a non-opaque OUT parameter such as `status` through a Thunder version with known marshalling limitations, assert the COM-RPC return code and observable registration/delivery only; do not assert an unreliable OUT value. Confirm the runtime behavior before enabling that assertion.

## Approximate Coverage Analysis

The figures below are planning estimates, not measured coverage. Actual values require compiling the plugin with coverage instrumentation, running the L2 suite, and collecting `.gcda` data with `lcov`/`gcovr`.

| Test group | Main implementation paths exercised | Estimated line coverage contribution | Estimated cumulative coverage |
|---|---|---:|---:|
| Activation and configuration (AN-L2-001..009) | `Initialize`, `Configure`, `Deinitialize`, root/config success and failure | 15–20% | 15–20% |
| Subscribe/unsubscribe/cleanup (AN-L2-010..018) | `Subscribe`, `Cleanup`, `Add`, `Remove`, `Exists`, `CleanupNotifications` | 20–25% | 35–45% |
| Producer registration and event delivery (AN-L2-019..027) | `HandleNotifier`, manager registry, `Emitter`, `Emit`, `EventUpdate`, filtering, version stripping | 25–30% | 60–70% |
| Responder routing and missing peers (AN-L2-028..032) | gateway/internal responder lookup, cache, dispatch success and failure | 10–15% | 70–80% |
| Optional dependency degradation and lifecycle races (AN-L2-033..036) | unavailable handler/responder branches, shutdown/deactivation safety | 5–10% | 75–88% |

### Estimated Target Result

With all 36 cases implemented and both responder-availability branches executable, the expected result is approximately:

- **Line coverage:** 78–88% of the two AppNotifications implementation files.
- **Branch coverage:** 75–82%, subject to execution of the remote-root failure and teardown/deactivation branches.
- **Public function coverage:** 100% for `Initialize`, `Deinitialize`, `Deactivated` where runtime-applicable, `Configure`, `Subscribe`, `Emit`, `Cleanup`, `IEmitter::Emit`, and the exercised interface-dispatch methods.

The estimate excludes compiler-generated interface-map code and unreachable defensive branches. If `Deactivated` cannot be registered by the target Thunder runtime, document it as L2-not-applicable and retain its coverage at L0/L1.

## Methods Not Fully Covered at L2

| Method or behavior | L2 treatment | Justification |
|---|---|---|
| Private `SubscriberMap::Add/Remove/Get/Exists` internals | Indirectly exercised; exact map assertions remain L0/L1 | They are not public transport methods and direct state inspection would violate L2 boundaries. |
| Worker-pool race windows and duplicate first/last transitions | Recommended stress extension | Deterministic branch reproduction is lower-level coverage; L2 should retain bounded, non-flaky integration checks. |
| Null `IShell*` passed to `Configure` | Not sent through COM-RPC | The implementation asserts non-null; null interface serialization is unsafe across the Thunder boundary. Cover at L0/L1. |
| Hardware/IARM/RBus behavior | Not covered with real hardware | L2 uses shared platform mocks; hardware behavior belongs to device/system testing. |
| Direct JSON-RPC `Subscribe`, `Emit`, and `Cleanup` methods | Not applicable from the supplied header | They are annotated `@json:omit`; use COM-RPC and the plugin's Controller JSON-RPC lifecycle methods. |

## Execution and Reporting

The L2 test plugin should be added under `Tests/L2Tests/tests`, linked into `L2TestsIN`, and run by `RdkServicesL2Test` against Thunder on port `9998`. Activate `org.rdk.AppNotifications` through `Controller.1.activate`; use `TryActivateOptionalService` for producer and responder peers. Event assertions must use a bounded condition variable. Report actual line/branch/function coverage separately from the estimates above, and clean all temporary configuration files after each fixture.
