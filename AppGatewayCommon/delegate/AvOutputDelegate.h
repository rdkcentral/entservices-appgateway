/**
 * If not stated otherwise in this file or this component's LICENSE
 * file the following copyright and licenses apply:
 *
 * Copyright 2026 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 **/

#pragma once

#include <string>

#include <interfaces/IAudioOutput.h>
#include <plugins/plugins.h>

#include "BaseEventDelegate.h"
#include "UtilsController.h"
#include "UtilsJsonrpcDirectLink.h"
#include "UtilsLogging.h"

using namespace WPEFramework;

#ifndef AVOUTPUT_CALLSIGN
#define AVOUTPUT_CALLSIGN "org.rdk.AudioOutput"
#endif

class AvOutputDelegate : public BaseEventDelegate
{
public:
    static constexpr const char* EVENT_ON_DOLBY_ATMOS_EXPERIENCE_AVAILABLE_CHANGED = "Device.onDolbyAtmosExperienceAvailableChanged";
    static constexpr const char* EVENT_ON_AUDIO_VOLUME_CHANGED = "Audio.onVolumeChanged";
    static constexpr const char* EVENT_ON_AUDIO_MUTE_CHANGED = "Audio.onMuteChanged";
    static constexpr const char* AUDIOOUTPUT_CLIENT_CALLSIGN = "org.rdk.AppGatewayCommon.AvOutputDelegate";
    static constexpr uint32_t AUDIOOUTPUT_SUBSCRIBE_TIMEOUT_MS = 2000;

    explicit AvOutputDelegate(PluginHost::IShell* shell)
        : BaseEventDelegate(shell)
        , _shell(shell)
        , _audioOutput(nullptr)
        , _audioOutputSubscribed(false)
        , _audioOutputNotificationHandler(*this)
    {
    }

    ~AvOutputDelegate()
    {
        try {
            if (_audioOutput && isAudioOutputSubscribed()) {
                _audioOutput->Unregister(&_audioOutputNotificationHandler);
            }
            if ((_audioOutputRpc != nullptr) && _audioOutputJsonRpcSubscribed) {
                _audioOutputRpc->Unsubscribe(AUDIOOUTPUT_SUBSCRIBE_TIMEOUT_MS, _T("onVolumeLevelChanged"));
                _audioOutputRpc->Unsubscribe(AUDIOOUTPUT_SUBSCRIBE_TIMEOUT_MS, _T("onMuteStatusChanged"));
            }
        } catch (...) {
        }

        if (_audioOutput) {
            _audioOutput->Release();
            _audioOutput = nullptr;
        }
        _audioOutputRpc.reset();
        _shell = nullptr;
    }

    Core::hresult GetDolbyAtmosExperience(std::string& result)
    {
        bool available = false;
        auto* audioOutput = AcquireAudioOutputInterface();
        if (audioOutput == nullptr) {
            LOGERR("AvOutputDelegate: AudioOutput COM-RPC interface unavailable, returning false");
            result = "false";
            return Core::ERROR_UNAVAILABLE;
        }

        const uint32_t rc = audioOutput->DolbyAtmosExperience(available);
        audioOutput->Release();
        if (rc != Core::ERROR_NONE) {
            LOGERR("AvOutputDelegate: AudioOutput::DolbyAtmosExperience failed rc=%u", rc);
            result = "false";
            return Core::ERROR_GENERAL;
        }

        result = available ? "true" : "false";
        return Core::ERROR_NONE;
    }

    Core::hresult GetVolume(const std::string& audioPort, std::string& result)
    {
        auto link = AcquireAudioOutputDirectLink();
        if (link == nullptr) {
            LOGERR("AvOutputDelegate: AudioOutput JSON-RPC interface unavailable for GetVolume");
            result = "0";
            return Core::ERROR_UNAVAILABLE;
        }

        Core::JSON::VariantContainer params;
        Core::JSON::VariantContainer response;
        if (!audioPort.empty()) {
            params[_T("audioPort")] = audioPort;
        }

        const uint32_t rc = link->Invoke("getVolumeLevel", params, response);
        if (rc != Core::ERROR_NONE) {
            LOGERR("AvOutputDelegate: AudioOutput.getVolumeLevel failed rc=%u", rc);
            result = "0";
            return Core::ERROR_GENERAL;
        }

        if (!response.HasLabel(_T("success")) || !response.Get(_T("success")).Boolean()) {
            LOGERR("AvOutputDelegate: AudioOutput.getVolumeLevel reported failure");
            result = "0";
            return Core::ERROR_GENERAL;
        }

        if (response.HasLabel(_T("volumeLevel"))) {
            result = std::to_string(static_cast<int>(response.Get(_T("volumeLevel")).Number()));
        } else if (response.HasLabel(_T("volumelevel"))) {
            result = std::to_string(static_cast<int>(response.Get(_T("volumelevel")).Number()));
        } else {
            LOGERR("AvOutputDelegate: AudioOutput.getVolumeLevel response missing volumeLevel");
            result = "0";
            return Core::ERROR_GENERAL;
        }

        return Core::ERROR_NONE;
    }

    Core::hresult GetMuted(const std::string& audioPort, std::string& result)
    {
        auto link = AcquireAudioOutputDirectLink();
        if (link == nullptr) {
            LOGERR("AvOutputDelegate: AudioOutput JSON-RPC interface unavailable for GetMuted");
            result = "false";
            return Core::ERROR_UNAVAILABLE;
        }

        Core::JSON::VariantContainer params;
        Core::JSON::VariantContainer response;
        if (!audioPort.empty()) {
            params[_T("audioPort")] = audioPort;
        }

        const uint32_t rc = link->Invoke("getMuted", params, response);
        if (rc != Core::ERROR_NONE) {
            LOGERR("AvOutputDelegate: AudioOutput.getMuted failed rc=%u", rc);
            result = "false";
            return Core::ERROR_GENERAL;
        }

        if (!response.HasLabel(_T("success")) || !response.Get(_T("success")).Boolean()) {
            LOGERR("AvOutputDelegate: AudioOutput.getMuted reported failure");
            result = "false";
            return Core::ERROR_GENERAL;
        }

        bool muted = false;
        if (response.HasLabel(_T("muted"))) {
            muted = response.Get(_T("muted")).Boolean();
        } else if (response.HasLabel(_T("mute"))) {
            muted = response.Get(_T("mute")).Boolean();
        } else {
            LOGERR("AvOutputDelegate: AudioOutput.getMuted response missing muted");
            result = "false";
            return Core::ERROR_GENERAL;
        }

        result = muted ? "true" : "false";
        return Core::ERROR_NONE;
    }

    bool EmitOnDolbyAtmosExperienceAvailableChanged()
    {
        std::string payload;
        if (GetDolbyAtmosExperience(payload) != Core::ERROR_NONE) {
            LOGERR("[AppGatewayCommon|DolbyAtmosExperienceChanged] handler=GetDolbyAtmosExperience failed to compute payload");
            return false;
        }
        if (payload.empty()) {
            LOGERR("[AppGatewayCommon|DolbyAtmosExperienceChanged] handler=GetDolbyAtmosExperience returned empty payload");
            return false;
        }

        Dispatch(EVENT_ON_DOLBY_ATMOS_EXPERIENCE_AVAILABLE_CHANGED, payload);
        return true;
    }

    bool HandleEvent(Exchange::IAppNotificationHandler::IEmitter* cb, const std::string& event, const bool listen, bool& registrationError) override
    {
        registrationError = false;
        const std::string evLower = StringUtils::toLower(event);

        if (evLower == "device.ondolbyatmosexperienceavailablechanged") {
            SetupAudioOutputSubscription();
        } else if (evLower == "audio.onvolumechanged" || evLower == "audio.onmutechanged") {
            SetupAudioOutputJsonRpcSubscriptions();
        } else {
            registrationError = true;
            return false;
        }

        if (!registrationError) {
            LOGINFO("[AppGatewayCommon|EventRegistration] event=%s listen=%s", event.c_str(), listen ? "true" : "false");
            if (listen) {
                AddNotification(event, cb);
            } else {
                RemoveNotification(event, cb);
            }
        }

        return true;
    }

private:
    void SetupAudioOutputSubscription()
    {
        if (isAudioOutputSubscribed()) {
            return;
        }

        try {
            if (!_audioOutput) {
                _audioOutput = AcquireAudioOutputInterface();
            }

            if (_audioOutput) {
                const uint32_t status = _audioOutput->Register(&_audioOutputNotificationHandler);
                if (status == Core::ERROR_NONE) {
                    markAudioOutputSubscribed();
                    LOGINFO("AvOutputDelegate: Registered for %s COM-RPC notifications", AVOUTPUT_CALLSIGN);
                } else {
                    LOGERR("AvOutputDelegate: Failed to register %s COM-RPC notifications rc=%u", AVOUTPUT_CALLSIGN, status);
                }
            } else {
                LOGERR("AvOutputDelegate: Failed to acquire %s COM-RPC interface", AVOUTPUT_CALLSIGN);
            }
        } catch (...) {
            LOGERR("AvOutputDelegate: exception during AudioOutput COM-RPC registration");
        }
    }

    void OnDolbyAtmosExperienceChanged(const bool available)
    {
        const std::string payload = available ? "true" : "false";
        Dispatch(EVENT_ON_DOLBY_ATMOS_EXPERIENCE_AVAILABLE_CHANGED, payload);
        LOGINFO("[AppGatewayCommon|AudioOutput.onDolbyAtmosExperienceChanged] Dispatched payload=%s",
            payload.c_str());
    }

    void OnVolumeLevelChanged(const std::string& audioPort, const uint32_t volumeLevel)
    {
        std::string payload;
        if (audioPort.empty()) {
            payload = std::string("{\"volume\":") + std::to_string(volumeLevel) + "}";
        } else {
            payload = std::string("{\"audioPort\":\"") + audioPort + "\",\"volume\":" + std::to_string(volumeLevel) + "}";
        }
        Dispatch(EVENT_ON_AUDIO_VOLUME_CHANGED, payload);
        LOGINFO("[AppGatewayCommon|AudioOutput.onVolumeLevelChanged] Dispatched payload=%s",
            payload.c_str());
    }

    void OnMuteStatusChanged(const std::string& audioPort, const bool muted)
    {
        std::string payload;
        if (audioPort.empty()) {
            payload = std::string("{\"muted\":") + (muted ? "true" : "false") + "}";
        } else {
            payload = std::string("{\"audioPort\":\"") + audioPort + "\",\"muted\":" + (muted ? "true" : "false") + "}";
        }
        Dispatch(EVENT_ON_AUDIO_MUTE_CHANGED, payload);
        LOGINFO("[AppGatewayCommon|AudioOutput.onMuteStatusChanged] Dispatched payload=%s",
            payload.c_str());
    }

    void OnAudioOutputVolumeLevelChanged(const WPEFramework::Core::JSON::VariantContainer& parameters)
    {
        std::string audioPort;
        uint32_t volumeLevel = 0;
        if (parameters.HasLabel(_T("audioPort"))) {
            audioPort = parameters.Get(_T("audioPort")).String();
        }
        if (parameters.HasLabel(_T("volumeLevel"))) {
            volumeLevel = static_cast<uint32_t>(parameters.Get(_T("volumeLevel")).Number());
        } else if (parameters.HasLabel(_T("volumelevel"))) {
            volumeLevel = static_cast<uint32_t>(parameters.Get(_T("volumelevel")).Number());
        }

        OnVolumeLevelChanged(audioPort, volumeLevel);
    }

    void OnAudioOutputMuteStatusChanged(const WPEFramework::Core::JSON::VariantContainer& parameters)
    {
        std::string audioPort;
        bool muted = false;
        if (parameters.HasLabel(_T("audioPort"))) {
            audioPort = parameters.Get(_T("audioPort")).String();
        }
        if (parameters.HasLabel(_T("muted"))) {
            muted = parameters.Get(_T("muted")).Boolean();
        } else if (parameters.HasLabel(_T("mute"))) {
            muted = parameters.Get(_T("mute")).Boolean();
        }

        OnMuteStatusChanged(audioPort, muted);
    }

    class AudioOutputNotificationHandler : public Exchange::IAudioOutput::INotification {
    public:
        explicit AudioOutputNotificationHandler(AvOutputDelegate& parent)
            : _parent(parent)
        {
        }

        void OnDolbyAtmosExperienceChanged(const bool dolbyAtmosExperience) override
        {
            _parent.OnDolbyAtmosExperienceChanged(dolbyAtmosExperience);
        }

        BEGIN_INTERFACE_MAP(AudioOutputNotificationHandler)
        INTERFACE_ENTRY(Exchange::IAudioOutput::INotification)
        END_INTERFACE_MAP

    private:
        AvOutputDelegate& _parent;
    };

    bool isAudioOutputSubscribed() const
    {
        Core::SafeSyncType<Core::CriticalSection> lock(_audioOutputSubscriptionLock);
        return _audioOutputSubscribed;
    }

    void markAudioOutputSubscribed()
    {
        Core::SafeSyncType<Core::CriticalSection> lock(_audioOutputSubscriptionLock);
        _audioOutputSubscribed = true;
    }

    void SetupAudioOutputJsonRpcSubscriptions()
    {
        {
            Core::SafeSyncType<Core::CriticalSection> lock(_audioOutputSubscriptionLock);
            if (_audioOutputJsonRpcSubscribed) {
                return;
            }
        }

        try {
            if (!_audioOutputRpc) {
                _audioOutputRpc = ::Utils::getThunderControllerClient(AVOUTPUT_CALLSIGN, AUDIOOUTPUT_CLIENT_CALLSIGN);
            }

            if (_audioOutputRpc == nullptr) {
                LOGERR("AvOutputDelegate: Failed to create JSON-RPC link for %s", AVOUTPUT_CALLSIGN);
                return;
            }

            const uint32_t volumeStatus = _audioOutputRpc->Subscribe<WPEFramework::Core::JSON::VariantContainer>(
                AUDIOOUTPUT_SUBSCRIBE_TIMEOUT_MS, _T("onVolumeLevelChanged"), &AvOutputDelegate::OnAudioOutputVolumeLevelChanged, this);
            if (volumeStatus != Core::ERROR_NONE) {
                LOGERR("AvOutputDelegate: Failed to subscribe to %s.onVolumeLevelChanged rc=%u", AVOUTPUT_CALLSIGN, volumeStatus);
                return;
            }
            LOGINFO("AvOutputDelegate: Subscribed to %s.onVolumeLevelChanged", AVOUTPUT_CALLSIGN);

            const uint32_t muteStatus = _audioOutputRpc->Subscribe<WPEFramework::Core::JSON::VariantContainer>(
                AUDIOOUTPUT_SUBSCRIBE_TIMEOUT_MS, _T("onMuteStatusChanged"), &AvOutputDelegate::OnAudioOutputMuteStatusChanged, this);
            if (muteStatus != Core::ERROR_NONE) {
                LOGERR("AvOutputDelegate: Failed to subscribe to %s.onMuteStatusChanged rc=%u", AVOUTPUT_CALLSIGN, muteStatus);
                return;
            }
            LOGINFO("AvOutputDelegate: Subscribed to %s.onMuteStatusChanged", AVOUTPUT_CALLSIGN);

            Core::SafeSyncType<Core::CriticalSection> lock(_audioOutputSubscriptionLock);
            _audioOutputJsonRpcSubscribed = true;
        } catch (...) {
            LOGERR("AvOutputDelegate: exception during AudioOutput JSON-RPC subscriptions");
        }
    }

    Exchange::IAudioOutput* AcquireAudioOutputInterface() const
    {
        if (nullptr == _shell) {
            LOGERR("AvOutputDelegate: shell is null");
            return nullptr;
        }

        return _shell->QueryInterfaceByCallsign<Exchange::IAudioOutput>(AVOUTPUT_CALLSIGN);
    }

    std::shared_ptr<WPEFramework::Utils::JSONRPCDirectLink> AcquireAudioOutputDirectLink() const
    {
        if (nullptr == _shell) {
            LOGERR("AvOutputDelegate: shell is null");
            return nullptr;
        }

        return WPEFramework::Utils::GetThunderControllerClient(_shell, AVOUTPUT_CALLSIGN);
    }

private:
    PluginHost::IShell* _shell;
    Exchange::IAudioOutput* _audioOutput;
    bool _audioOutputSubscribed;
    std::shared_ptr<WPEFramework::JSONRPC::LinkType<WPEFramework::Core::JSON::IElement>> _audioOutputRpc;
    bool _audioOutputJsonRpcSubscribed{false};
    Core::Sink<AudioOutputNotificationHandler> _audioOutputNotificationHandler;
    mutable Core::CriticalSection _audioOutputSubscriptionLock;
};
