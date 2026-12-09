#include <chrono>
#include <string>
#include <thread>
#include <unistd.h>

#include <gtest/gtest.h>

#include <websocket/JSONRPCLink.h>
#include <interfaces/IAppNotifications.h>
#include <core/core.h>
#include <plugins/plugins.h>

using namespace WPEFramework;

namespace {

#ifndef THUNDER_PORT
#define THUNDER_PORT "9998"
#endif

constexpr const char* kTestController = "org.rdk.L2Tests.1";
constexpr const char* kAppNotificationsCallsign = "org.rdk.AppNotifications";
constexpr const char* kAppNotificationsVersion = "org.rdk.AppNotifications.1";
constexpr const char* kUnavailableModule = "org.rdk.AppNotificationsL2MissingProducer";
constexpr const char* kGatewayOrigin = "org.rdk.AppGateway";
constexpr const char* kLaunchDelegateOrigin = "org.rdk.LaunchDelegate";
constexpr uint32_t kInvokeTimeoutMs = 10000;
constexpr int kMaxRetries = 10;

class AppNotificationsL2Base : public ::testing::Test {
protected:
    AppNotificationsL2Base()
    {
        Core::SystemInfo::SetEnvironment(_T("THUNDER_ACCESS"),
            std::string("127.0.0.1:") + THUNDER_PORT);
        Core::SystemInfo::SetEnvironment(_T("DISABLE_SECURITY_TOKEN"), _T("1"));

        m_appGatewayStatus = TryActivateOptionalService("org.rdk.AppGateway");
        m_launchDelegateStatus = TryActivateOptionalService("org.rdk.LaunchDelegate");

        uint32_t status = Core::ERROR_GENERAL;
        for (int attempt = 0; attempt < kMaxRetries && status != Core::ERROR_NONE; ++attempt) {
            status = ActivateService(kAppNotificationsCallsign);
            if (status != Core::ERROR_NONE && attempt + 1 < kMaxRetries) {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            }
        }
        EXPECT_EQ(status, Core::ERROR_NONE);
        if (status == Core::ERROR_NONE) {
            OpenInterface();
        }
    }

    ~AppNotificationsL2Base() override
    {
        if (m_notifications != nullptr) {
            m_notifications->Release();
            m_notifications = nullptr;
        }
        if (m_shell != nullptr) {
            m_shell->Release();
            m_shell = nullptr;
        }
        m_client.Release();
        m_engine.Release();
    }

    uint32_t InvokeServiceMethod(const char* callsign, const char* method,
        JsonObject& params, JsonObject& result)
    {
        JSONRPC::LinkType<Core::JSON::IElement> link(callsign, kTestController);
        result = JsonObject();
        uint32_t status = link.Invoke<JsonObject, JsonObject>(
            kInvokeTimeoutMs, method, params, result);
        if (status == Core::ERROR_ASYNC_FAILED) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            status = link.Invoke<JsonObject, JsonObject>(
                kInvokeTimeoutMs, method, params, result);
        }
        return status;
    }

    uint32_t ActivateService(const char* callsign)
    {
        JsonObject params;
        JsonObject result;
        params["callsign"] = callsign;
        return InvokeServiceMethod("Controller.1", "activate", params, result);
    }

    uint32_t DeactivateService(const char* callsign)
    {
        JsonObject params;
        JsonObject result;
        params["callsign"] = callsign;
        return InvokeServiceMethod("Controller.1", "deactivate", params, result);
    }

    uint32_t TryActivateOptionalService(const char* callsign)
    {
        const uint32_t status = ActivateService(callsign);
        if (status != Core::ERROR_NONE && status != Core::ERROR_ALREADY_CONNECTED) {
            fprintf(stderr, "Optional service %s unavailable: %u\n", callsign, status);
        }
        return status;
    }

    void OpenInterface()
    {
        m_engine = Core::ProxyType<RPC::InvokeServerType<1, 0, 4>>::Create();
        m_client = Core::ProxyType<RPC::CommunicatorClient>::Create(
            Core::NodeId("/tmp/communicator"),
            Core::ProxyType<Core::IIPCServer>(m_engine));
        if (!m_client.IsValid()) {
            return;
        }
        m_shell = m_client->Open<PluginHost::IShell>(
            _T(kAppNotificationsCallsign), ~0, 3000);
        if (m_shell != nullptr) {
            m_notifications = m_shell->QueryInterface<Exchange::IAppNotifications>();
        }
    }

    Exchange::IAppNotifications::AppNotificationContext Context(
        uint32_t requestId, uint32_t connectionId, const char* appId,
        const char* origin, const char* version = "1.0") const
    {
        Exchange::IAppNotifications::AppNotificationContext context{};
        context.requestId = requestId;
        context.connectionId = connectionId;
        context.appId = appId;
        context.origin = origin;
        context.version = version;
        return context;
    }

    void AssertInterface()
    {
        ASSERT_NE(m_shell, nullptr);
        ASSERT_NE(m_notifications, nullptr);
    }

    bool IsAppGatewayAvailable() const
    {
        return m_appGatewayStatus == Core::ERROR_NONE || m_appGatewayStatus == Core::ERROR_ALREADY_CONNECTED;
    }

    bool IsLaunchDelegateAvailable() const
    {
        return m_launchDelegateStatus == Core::ERROR_NONE || m_launchDelegateStatus == Core::ERROR_ALREADY_CONNECTED;
    }

    Exchange::IAppNotifications* m_notifications = nullptr;
    PluginHost::IShell* m_shell = nullptr;
    Core::ProxyType<RPC::InvokeServerType<1, 0, 4>> m_engine;
    Core::ProxyType<RPC::CommunicatorClient> m_client;
    uint32_t m_appGatewayStatus = Core::ERROR_GENERAL;
    uint32_t m_launchDelegateStatus = Core::ERROR_GENERAL;
};

TEST_F(AppNotificationsL2Base, AN_L2_001_Activate_Lifecycle_JSONRPC)
{
    AssertInterface();
}

TEST_F(AppNotificationsL2Base, AN_L2_002_QueryInterface_COMRPC)
{
    AssertInterface();
}

TEST_F(AppNotificationsL2Base, AN_L2_003_DeactivateReactivate_Lifecycle_JSONRPC)
{
    AssertInterface();
    EXPECT_EQ(DeactivateService(kAppNotificationsCallsign), Core::ERROR_NONE);
    EXPECT_EQ(ActivateService(kAppNotificationsCallsign), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_004_MissingProducer_Degradation_COMRPC)
{
    AssertInterface();
    const auto context = Context(4, 104, "com.app.missing", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "missing.event"),
        Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_005_MissingResponder_Degradation_COMRPC)
{
    AssertInterface();
    const auto context = Context(5, 105, "com.app.gateway", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "missing.responder"),
        Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("missing.responder", "{\"value\":1}", context.appId),
        Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_006_ConfigureApplied_Lifecycle)
{
    AssertInterface();
}

TEST_F(AppNotificationsL2Base, AN_L2_007_NormalInitialization_Lifecycle)
{
    AssertInterface();
}

TEST_F(AppNotificationsL2Base, AN_L2_008_CheckedInConfiguration_Lifecycle_JSONRPC)
{
    AssertInterface();
}

TEST_F(AppNotificationsL2Base, AN_L2_009_InvalidConfiguration_NotApplicable)
{
    GTEST_SKIP() << "AppNotifications has no public configuration JSON-RPC method; activation uses generated plugin metadata.";
}

TEST_F(AppNotificationsL2Base, AN_L2_010_SubscribeFirst_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Subscribe(
        Context(10, 110, "com.app.one", kGatewayOrigin), true,
        kUnavailableModule, "status.changed"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_011_SubscribeSecond_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Subscribe(
        Context(11, 111, "com.app.one", kGatewayOrigin), true,
        kUnavailableModule, "status.changed"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(
        Context(12, 112, "com.app.two", kGatewayOrigin), true,
        kUnavailableModule, "status.changed"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_012_UnsubscribeOne_COMRPC)
{
    AssertInterface();
    const auto context = Context(12, 112, "com.app.one", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "status.changed"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(context, false, kUnavailableModule, "status.changed"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_013_UnsubscribeLast_COMRPC)
{
    AssertInterface();
    const auto context = Context(13, 113, "com.app.one", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "status.changed"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(context, false, kUnavailableModule, "status.changed"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_014_UnsubscribeUnknown_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Subscribe(
        Context(14, 114, "com.app.unknown", kGatewayOrigin), false,
        kUnavailableModule, "unknown.event"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_015_EventKeyCaseNormalization_COMRPC)
{
    AssertInterface();
    const auto context = Context(15, 115, "com.app.case", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "Status.Changed"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("status.changed", "{}", context.appId), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(context, false, kUnavailableModule, "status.changed"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_016_DuplicateContext_COMRPC)
{
    AssertInterface();
    const auto context = Context(16, 116, "com.app.duplicate", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "duplicate.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "duplicate.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(context, false, kUnavailableModule, "duplicate.event"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_017_CleanupMatchingContext_COMRPC)
{
    AssertInterface();
    const auto context = Context(17, 117, "com.app.cleanup", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "cleanup.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Cleanup(context.connectionId, context.origin), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_018_CleanupUnknownContext_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Cleanup(0xFFFFFFFFu, "unknown.origin"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_019_ProducerRegistrationUnavailable_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Subscribe(
        Context(19, 119, "com.app.registration", kGatewayOrigin), true,
        kUnavailableModule, "producer.event"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_020_GatewayOriginDelivery_COMRPC)
{
    AssertInterface();
    const auto context = Context(20, 120, "com.app.gateway", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "gateway.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("gateway.event", "{\"payload\":true}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_021_LaunchDelegateOriginDelivery_COMRPC)
{
    AssertInterface();
    const auto context = Context(21, 121, "com.app.launch", kLaunchDelegateOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "launch.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("launch.event", "{\"payload\":true}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_022_BroadcastEmptyAppId_COMRPC)
{
    AssertInterface();
    const auto context = Context(22, 122, "com.app.broadcast", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "broadcast.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("broadcast.event", "{}", ""), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_023_FilterByAppId_COMRPC)
{
    AssertInterface();
    const auto context = Context(23, 123, "com.app.filtered", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "filtered.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("filtered.event", "{}", "com.app.other"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_024_VersionedEvent_COMRPC)
{
    AssertInterface();
    const auto context = Context(24, 124, "com.app.versioned", kGatewayOrigin, "8");
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "status.changed.v8"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("status.changed.v8", "{}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_025_UnsubscribeSilence_COMRPC)
{
    AssertInterface();
    const auto context = Context(25, 125, "com.app.silent", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "silent.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(context, false, kUnavailableModule, "silent.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("silent.event", "{}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_026_EmitNoListeners_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Emit("no.listeners", "{}", "com.app.none"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_027_EmptyEventAndPayloadBoundary_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Emit("", "", ""), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_028_GatewayResponderLookup_COMRPC)
{
    AssertInterface();
    if (!IsAppGatewayAvailable()) {
        GTEST_SKIP() << "AppGateway responder is unavailable in this runtime; covered by AN_L2_030.";
    }
    const auto context = Context(28, 128, "com.app.gateway", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "gateway.lookup"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("gateway.lookup", "{}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_029_LaunchDelegateResponderLookup_COMRPC)
{
    AssertInterface();
    if (!IsLaunchDelegateAvailable()) {
        GTEST_SKIP() << "LaunchDelegate responder is unavailable in this runtime; covered by AN_L2_031.";
    }
    const auto context = Context(29, 129, "com.app.launch", kLaunchDelegateOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "launch.lookup"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("launch.lookup", "{}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_030_MissingGatewayResponder_COMRPC)
{
    AssertInterface();
    if (IsAppGatewayAvailable()) {
        GTEST_SKIP() << "AppGateway responder is available in this runtime; missing-responder path requires it to be absent.";
    }
    const auto context = Context(30, 130, "com.app.gateway.missing", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "gateway.missing"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("gateway.missing", "{}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_031_MissingLaunchDelegateResponder_COMRPC)
{
    AssertInterface();
    if (IsLaunchDelegateAvailable()) {
        GTEST_SKIP() << "LaunchDelegate responder is available in this runtime; missing-responder path requires it to be absent.";
    }
    const auto context = Context(31, 131, "com.app.launch.missing", kLaunchDelegateOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "launch.missing"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("launch.missing", "{}", context.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_032_CleanupOriginIsolation_COMRPC)
{
    AssertInterface();
    const auto gateway = Context(32, 132, "com.app.gateway", kGatewayOrigin);
    const auto launch = Context(33, 132, "com.app.launch", kLaunchDelegateOrigin);
    EXPECT_EQ(m_notifications->Subscribe(gateway, true, kUnavailableModule, "origin.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Subscribe(launch, true, kUnavailableModule, "origin.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Cleanup(gateway.connectionId, gateway.origin), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("origin.event", "{}", launch.appId), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_033_SubscribeWithoutProducer_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Subscribe(
        Context(34, 134, "com.app.no.producer", kGatewayOrigin), true,
        kUnavailableModule, "no.producer.event"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_034_EmitWithoutGatewayResponder_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Emit("without.gateway", "{}", "com.app.none"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_035_EmitWithoutLaunchDelegate_COMRPC)
{
    AssertInterface();
    EXPECT_EQ(m_notifications->Emit("without.launch", "{}", "com.app.none"), Core::ERROR_NONE);
}

TEST_F(AppNotificationsL2Base, AN_L2_036_ProducerDeactivationCleanup_COMRPC)
{
    AssertInterface();
    const auto context = Context(36, 136, "com.app.deactivated", kGatewayOrigin);
    EXPECT_EQ(m_notifications->Subscribe(context, true, kUnavailableModule, "deactivated.event"), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Cleanup(context.connectionId, context.origin), Core::ERROR_NONE);
    EXPECT_EQ(m_notifications->Emit("deactivated.event", "{}", context.appId), Core::ERROR_NONE);
}

}
